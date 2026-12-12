/*
 * test_editor_ai_changes.c - the map's revision, ed_changes, ed_expect and #N creation numbers (ed_changes.c, ed_ai.c,
 * docs/editor/ai-changes.md), through the live bridge's mailbox as tools/oww.py editor and the MCP tool send every
 * request. The AI places two doodads; the user, in the window, deletes the first, which moves the second one down
 * its list. ed_changes names the user's delete by the doodad's creation number; ed_expect at the revision before
 * the user's edit refuses the rest of its request, so the AI's move never lands; at the current revision it does, and
 * #N finds the second doodad wherever its index went. Before, the AI could not learn what the user changed, and an
 * index it had read named another record once the user deleted one before it. On the pathing maps in both editions.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_batch.h"
#include "games/warcraft-3/editor/ed_changes.h"

#define TCH_BUF 16384 // bytes; response.json read buffer, as test_editor_ai.c's
#define TCH_PATH 512  // bytes; bridge folder plus a file name (a PATHSTR would warn of truncation)

static struct { cstring_t expansion, map, doodad; } const tch_editions[] = {
    { "0", TE_PATHING, "XNon" },
    { "1", TE_PATHING_TFT, "XNon" },
};

static struct {
    uint32_t edition, sent, done, doodads; /* the running edition; requests sent; the history and doodads as opened */
    uint32_t a, b;                         /* the AI's two doodads' creation numbers */
    uint32_t placed, deleted;              /* the revision after the AI's placements, after the user's delete */
    bool waiting;
    char bridge[TCH_PATH], resp[TCH_BUF];
} tch;

/* A request into the mailbox as tools/oww_editor.py's batched() writes it: its commands between ed_begin and ed_end. */
static void TCH_Send(cstring_t cmds) {
    char tmp[TCH_PATH + 32], dst[TCH_PATH + 32];
    snprintf(tmp, sizeof(tmp), "%s/request.cmd.tmp", tch.bridge);
    snprintf(dst, sizeof(dst), "%s/request.cmd", tch.bridge);
    FILE *f = fopen(tmp, "wb");
    T_NOT_NULL(f);
    if (!f) return;
    fprintf(f, "// id:r%u\ned_begin\n%s\ned_end\n", ++tch.sent, cmds);
    fclose(f);
    remove(dst);
    T_EQ(rename(tmp, dst), 0);
    tch.waiting = true, te.stage++;
}

static bool TCH_Answered(void) {
    char path[TCH_PATH + 32], id[32];
    snprintf(path, sizeof(path), "%s/response.json", tch.bridge);
    snprintf(id, sizeof(id), "\"id\":\"r%u\"", tch.sent);
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    size_t const n = fread(tch.resp, 1, sizeof(tch.resp) - 1, f);
    fclose(f);
    tch.resp[n] = '\0';
    return strstr(tch.resp, id) != NULL;
}

static bool TCH_Has(cstring_t text) { return strstr(tch.resp, text) != NULL; }
static uint32_t TCH_Doodads(void) { return ARRAY_COUNT(Ed_List(LAYER_DOODADS)->recs); }

/* The index of the doodad with creation number n; -1 when none has it. */
static int32_t TCH_Find(uint32_t n) {
    dooDoodad_t const *recs = (dooDoodad_t const *)Ed_List(LAYER_DOODADS)->recs;
    FOR_LOOP(i, TCH_Doodads()) if (recs[i].editorId == n) return (int32_t)i;
    return -1;
}

/* The creation numbers of the first two "placed doodad ... ref=#N" lines of the response. */
static bool TCH_ParsePlaced(void) {
    cstring_t p = strstr(tch.resp, "placed doodad ");
    cstring_t const ra = p ? strstr(p, "ref=#") : NULL;
    p = ra ? strstr(ra, "placed doodad ") : NULL;
    cstring_t const rb = p ? strstr(p, "ref=#") : NULL;
    if (!ra || !rb) return false;
    tch.a = (uint32_t)strtoul(ra + 5, NULL, 10), tch.b = (uint32_t)strtoul(rb + 5, NULL, 10);
    return true;
}

static void TCH_Step(void) {
    char cmds[256], want[160];
    cstring_t const id = tch_editions[tch.edition].doodad;
    if (!ed.doc.open || (tch.waiting && !TCH_Answered())) return;
    tch.waiting = false;
    switch (te.stage) {
    case 0: /* the AI places two doodads in one request */
        tch.done = ed.doc.done, tch.doodads = TCH_Doodads();
        snprintf(cmds, sizeof(cmds), "ed_doodad %s 128 128\ned_doodad %s 384 128", id, id);
        TCH_Send(cmds);
        break;
    case 1: { /* the user deletes the first in the window: the second moves down the list */
        T_ASSERT(TCH_Has("\"ok\":true") && TCH_ParsePlaced());
        T_ASSERT(tch.a != tch.b);
        tch.placed = Ed_Rev();
        snprintf(want, sizeof(want), "rev=%u", tch.placed);
        T_ASSERT(TCH_Has(want)); /* ed_end tells the AI the revision its request left */
        int32_t const ia = TCH_Find(tch.a), ib = TCH_Find(tch.b);
        T_ASSERT(ia >= 0 && ib == ia + 1);
        Ed_Delete(LAYER_DOODADS, (uint32_t)ia);
        T_EQ(TCH_Find(tch.b), ia);
        tch.deleted = Ed_Rev();
        T_EQ(tch.deleted, tch.placed + 1);
        snprintf(cmds, sizeof(cmds), "ed_changes %u", tch.placed);
        TCH_Send(cmds);
        break;
    }
    case 2: /* ed_changes names the user's delete by the doodad's creation number */
        snprintf(want, sizeof(want), "change rev=%u by=user act=edit kind=delete doodads=#%u", tch.deleted, tch.a);
        T_ASSERT(TCH_Has("\"ok\":true") && TCH_Has(want));
        snprintf(cmds, sizeof(cmds), "ed_expect %u\ned_move_obj doodads #%u 256 256", tch.placed, tch.b);
        TCH_Send(cmds);
        break;
    case 3: /* the map moved on: the rest of the request did not run, and no batch is left open */
        T_ASSERT(TCH_Has("\"ok\":false") && TCH_Has("ed_expect") && !TCH_Has("moved doodads"));
        T_ASSERT(Ed_Pos(LAYER_DOODADS, (uint32_t)TCH_Find(tch.b))[0] != 256.0f);
        T_ASSERT(!Ed_BatchOpen());
        T_EQ(Ed_Rev(), tch.deleted);
        snprintf(cmds, sizeof(cmds), "ed_expect %u\ned_move_obj doodads #%u 256 256", tch.deleted, tch.b);
        TCH_Send(cmds);
        break;
    case 4: /* at the current revision the move lands, on the doodad #N names wherever its index went */
        T_ASSERT(TCH_Has("\"ok\":true") && TCH_Has("moved doodads"));
        T_EQ(Ed_Pos(LAYER_DOODADS, (uint32_t)TCH_Find(tch.b))[0], 256.0f);
        TCH_Send("ed_move_obj doodads #999999 0 0");
        break;
    case 5:
        T_ASSERT(TCH_Has("\"ok\":false") && TCH_Has("no record is #999999"));
        snprintf(cmds, sizeof(cmds), "ed_changes %u", tch.deleted);
        TCH_Send(cmds);
        break;
    case 6: /* the AI's own move is in the feed as the AI's */
        snprintf(want, sizeof(want), "by=ai act=edit kind=move doodads=#%u", tch.b);
        T_ASSERT(TCH_Has("\"ok\":true") && TCH_Has(want));
        TCH_Send("ed_undo 3 force"); /* the user's delete is among them: without force ed_undo stops at it (ed_agent.c) */
        break;
    case 7: /* the AI's move, the user's delete and the AI's placements undone: the map as opened */
        T_EQ(TCH_Doodads(), tch.doodads);
        T_EQ(ed.doc.done, tch.done);
        T_ASSERT(!Ed_Dirty());
        T_EQ(Ed_Rev(), tch.deleted + 4); /* the move, then three undos */
        snprintf(cmds, sizeof(cmds), "ed_changes %u", tch.deleted + 1);
        TCH_Send(cmds);
        break;
    case 8: /* each undo is a revision of its own, the AI's, naming what it took back */
        snprintf(want, sizeof(want), "change rev=%u by=ai act=undo kind=delete doodads=#%u", tch.deleted + 3, tch.a);
        T_ASSERT(TCH_Has(want));
        snprintf(want, sizeof(want), "change rev=%u by=ai act=undo kind=place doodads=#%u,#%u", tch.deleted + 4, tch.a, tch.b);
        T_ASSERT(TCH_Has(want));
        TE_Close(), te.stage++;
        break;
    }
}

TEST(editor_ai_changes, the_ai_learns_the_users_edits_and_names_records_by_creation_number) {
    FOR_LOOP(e, sizeof(tch_editions) / sizeof(*tch_editions)) {
        memset(&tch, 0, sizeof(tch));
        tch.edition = e;
        Cvar_Set("fs_expansion", tch_editions[e].expansion);
        TE_Begin(TCH_Step);
        snprintf(tch.bridge, sizeof(tch.bridge), "%s/ai-changes-%u", te.home, e);
        Cvar_Set("ed_bridge", tch.bridge);
        TE_Run(tch_editions[e].map);
        T_EQ(te.stage, 9u);
        Cvar_Set("ed_bridge", "");
    }
    Cvar_Set("fs_expansion", "0");
}
