/*
 * ed_changes.c - the map's revision, the last ED_CHANGES revisions' changes, and the bridge commands that read them
 * (ed_changes.h, docs/editor/ai-changes.md): ed_changes lists what changed since a revision, by whom, naming placed
 * records by creation number; ed_expect stops a request made for a revision the map has left.
 */
#include "ed_changes.h"
#include "ed_ai.h"
#include "ed_batch.h"
#include "ed_group.h"

#define ED_CHANGES 256      // revisions; how far back ed_changes reaches, an AI that was away longer re-reads ed_list
#define ED_CHANGE_REFS 16   // records; how many of one layer a change names, the rest counted as +N (a scatter's)
#define ED_CHANGES_MAX 200  // lines; one ed_changes answer, next= says where the following one starts

/* One revision: what moved the map there, whether a bridge request did it, the edit kinds it holds (a bit per
 * edCmdKind_t, a group's edits' kinds), the world rectangle of terrain it touched, and per layer how many placed
 * records it touched with the first ED_CHANGE_REFS of their creation numbers (cameras: indices). */
typedef struct {
    uint32_t rev, kinds;
    edChangeAct_t act;
    bool ai, area;
    float rect[4];
    struct { uint32_t count, refs[ED_CHANGE_REFS]; } layers[LAYER_COUNT];
} edChange_t;

static cstring_t const ed_change_acts[] = {
    [CHANGE_EDIT] = "edit",
    [CHANGE_UNDO] = "undo",
    [CHANGE_REDO] = "redo",
    [CHANGE_MAP] = "map",
};
_Static_assert(sizeof(ed_change_acts) / sizeof(*ed_change_acts) == CHANGE_COUNT, "a name for every act");

static cstring_t const ed_change_kinds[] = {
    [CMD_MOVE] = "move",
    [CMD_DELETE] = "delete",
    [CMD_PLACE] = "place",
    [CMD_MODIFY] = "modify",
    [CMD_PROPS] = "props",
    [CMD_OBJECTS] = "objects",
    [CMD_SCRIPT] = "script",
    [CMD_FILES] = "files",
    [CMD_GROUP] = "group",
    [CMD_RESIZE] = "resize",
    [CMD_MISC] = "misc",
    [CMD_TRIGGERS] = "triggers",
    [CMD_TERRAIN] = "terrain",
    [CMD_TILESET] = "tileset",
    [CMD_REPLACE_TILES] = "replace_tiles",
    [CMD_REPLACE_CLIFFS] = "replace_cliffs",
};
_Static_assert(sizeof(ed_change_kinds) / sizeof(*ed_change_kinds) == CMD_COUNT, "a name for every edit kind");

static cstring_t const ed_change_layers[] = {
    [LAYER_DOODADS] = "doodads",
    [LAYER_UNITS] = "units",
    [LAYER_PATHING] = NULL,
    [LAYER_REGIONS] = "regions",
    [LAYER_CAMERAS] = "cameras",
};
_Static_assert(sizeof(ed_change_layers) / sizeof(*ed_change_layers) == LAYER_COUNT, "a name for every layer");

static struct {
    edChange_t ring[ED_CHANGES];
    uint32_t rev;
} edc;

uint32_t Ed_Rev(void) { return edc.rev; }

uint32_t Ed_RecRef(edLayer_t layer, void const *rec) {
    if (layer == LAYER_UNITS) return ((dooUnit_t const *)rec)->editorId;
    if (layer == LAYER_DOODADS) return ((dooDoodad_t const *)rec)->editorId;
    return layer == LAYER_REGIONS ? ((w3rRegion_t const *)rec)->index : 0;
}

/* The record an edit touched, where it is once the edit ran forward or back: in the list for a move, a modify, a
 * placement made or a delete undone; in the command for a delete made or a placement undone. */
static uint32_t Ed_ChangeRef(edCmd_t const *cmd, bool forward) {
    edList_t const *list = Ed_List(cmd->layer);
    bool const out = cmd->kind == CMD_DELETE ? forward : cmd->kind == CMD_PLACE && !forward;
    if (cmd->layer == LAYER_CAMERAS) return cmd->index;
    if (out || !list || cmd->index >= ARRAY_COUNT(list->recs)) return Ed_RecRef(cmd->layer, &cmd->rec);
    return Ed_RecRef(cmd->layer, list->recs + cmd->index * ed_places[cmd->layer].size);
}

/* One edit, or each of a group's, into the revision's summary. */
static void Ed_ChangeAdd(edChange_t *c, edCmd_t const *cmd, bool forward) {
    if (cmd->kind == CMD_GROUP) {
        FOR_EACH_ARRAY(edCmd_t, sub, cmd->rec.group->cmds) Ed_ChangeAdd(c, sub, forward);
        return;
    }
    c->kinds |= 1u << cmd->kind;
    if (cmd->kind >= CMD_TERRAIN && cmd->rec.terrain.w && cmd->rec.terrain.h && ed.doc.w3e) {
        edTerrainCmd_t const *t = &cmd->rec.terrain;
        float const *o = ed.doc.w3e->center;
        float const r[4] = { o[0] + t->x * TILE_SIZE, o[1] + t->y * TILE_SIZE, o[0] + (t->x + t->w - 1) * TILE_SIZE,
                             o[1] + (t->y + t->h - 1) * TILE_SIZE };
        FOR_LOOP(i, 2) c->rect[i] = c->area ? MIN(c->rect[i], r[i]) : r[i];
        FOR_LOOP(i, 2) c->rect[i + 2] = c->area ? MAX(c->rect[i + 2], r[i + 2]) : r[i + 2];
        c->area = true;
    }
    if (cmd->kind > CMD_MODIFY || !ed_change_layers[cmd->layer]) return;
    uint32_t const n = c->layers[cmd->layer].count++;
    if (n < ED_CHANGE_REFS) c->layers[cmd->layer].refs[n] = Ed_ChangeRef(cmd, forward);
}

void Ed_Changed(edCmd_t const *cmd, edChangeAct_t act) {
    edChange_t *c = &edc.ring[++edc.rev % ED_CHANGES];
    *c = (edChange_t){ .rev = edc.rev, .act = act, .ai = ed.ei.BridgeBusy() };
    if (cmd) Ed_ChangeAdd(c, cmd, act != CHANGE_UNDO);
}

/* One revision as a line: change rev=R by=ai|user act=A [kind=K,...] [units=#N,...,+M] ... [area=x0,y0,x1,y1]. */
static void Ed_ChangeLine(edChange_t const *c) {
    char line[ED_AI_LINE];
    size_t n = (size_t)snprintf(line, sizeof(line), "change rev=%u by=%s act=%s", c->rev, c->ai ? "ai" : "user", ed_change_acts[c->act]);
    for (uint32_t k = 0, first = 1; k < CMD_COUNT && n < sizeof(line); k++)
        if (c->kinds & (1u << k)) n += (size_t)snprintf(line + n, sizeof(line) - n, "%s%s", first ? " kind=" : ",", ed_change_kinds[k]), first = 0;
    FOR_LOOP(l, LAYER_COUNT) {
        uint32_t const count = c->layers[l].count;
        if (count && n < sizeof(line)) n += (size_t)snprintf(line + n, sizeof(line) - n, " %s=", ed_change_layers[l]);
        FOR_LOOP(i, MIN(count, ED_CHANGE_REFS)) if (n < sizeof(line))
            n += (size_t)snprintf(line + n, sizeof(line) - n, "%s%s%u", i ? "," : "", l == LAYER_CAMERAS ? "" : "#", c->layers[l].refs[i]);
        if (count > ED_CHANGE_REFS && n < sizeof(line)) n += (size_t)snprintf(line + n, sizeof(line) - n, ",+%u", count - ED_CHANGE_REFS);
    }
    if (c->area && n < sizeof(line))
        snprintf(line + n, sizeof(line) - n, " area=%g,%g,%g,%g", c->rect[0], c->rect[1], c->rect[2], c->rect[3]);
    Ed_Reply("%s", line);
}

/* ed_changes [since]: every change after revision since (0: all it remembers), oldest first. lost=1 when the ring no
 * longer reaches back to since, so the AI reads the map again (ed_list); next=R when the answer stopped at R. */
static void Ed_Changes_f(void) {
    int32_t since = 0;
    if (ed.ei.Argc() > 2 || (ed.ei.Argc() == 2 && (!Ed_AIInt(ed.ei.Argv(1), &since) || since < 0)))
        return Ed_ReplyError("usage: ed_changes [since]");
    uint32_t const oldest = edc.rev >= ED_CHANGES ? edc.rev - ED_CHANGES + 1 : 1;
    uint32_t const from = MAX((uint32_t)since + 1, oldest), to = MIN(edc.rev, from + ED_CHANGES_MAX - 1);
    uint32_t const count = from <= to ? to - from + 1 : 0;
    Ed_Reply("changes rev=%u since=%d count=%u%s", edc.rev, since, count, (uint32_t)since + 1 < oldest ? " lost=1" : "");
    for (uint32_t r = from; r <= to; r++) Ed_ChangeLine(&edc.ring[r % ED_CHANGES]);
    if (to < edc.rev) Ed_Reply("next=%u", to);
}

/* ed_expect <rev>: the request goes on only while the map is at rev. Otherwise the rest of the command buffer (the
 * request's lines after this one) is dropped and ed_begin's batch closed, so what the AI planned on a map the user has
 * changed since never lands; the error names the ed_changes that says what changed. */
static void Ed_Expect_f(void) {
    int32_t rev = 0;
    if (ed.ei.Argc() != 2 || !Ed_AIInt(ed.ei.Argv(1), &rev) || rev < 0) return Ed_ReplyError("usage: ed_expect <rev>");
    if ((uint32_t)rev == edc.rev) return Ed_Reply("expect rev=%u", edc.rev);
    Ed_ReplyError("ed_expect: the map is at rev %u, not %d; ed_changes %d lists what changed; the rest of the request did not run", edc.rev, rev, rev);
    ed.ei.ClearText();
    Ed_BatchEnd(); /* the lines before this one stay one edit; nothing waits on an ed_end that will not come */
}

void Ed_ChangesInit(void) {
    memset(&edc, 0, sizeof(edc));
    ed.ei.AddCommand("ed_changes", Ed_Changes_f);
    ed.ei.AddCommand("ed_expect", Ed_Expect_f);
}

void Ed_ChangesShutdown(void) {
    ed.ei.RemoveCommand("ed_changes");
    ed.ei.RemoveCommand("ed_expect");
}
