/*
 * ed_batch.c - ed_begin and ed_end: the edits between them one entry of the history (ed_batch.h,
 * docs/editor/ai-batch.md). Each edit is applied when it is made, with its pathing and shadows, exactly as alone;
 * only its place in the history waits for ed_end, which pushes them as a CMD_GROUP (ed_group.c runs it back last
 * edit first). The batch belongs to the document that was open at ed_begin, known by its war3map.w3e: a background
 * tab's document that ed_tabs.c swaps in to close it never takes the batch.
 */
#include "ed_batch.h"
#include "ed_agent.h"
#include "ed_ai.h"
#include "ed_changes.h"
#include "ed_group.h"
#include <stdlib.h>

#define ED_BATCH_GROW 64 // edits; first size of the batch's array, which doubles from there

/* The open batch: its edits in the order they were applied, how many ed_begin deep it is, the document's
 * war3map.w3e it was opened on, the AI request that opened it (edCmd_t.req, 0 the user) and the name ed_begin gave
 * it. Zero when no batch is open. */
static struct {
    ARRAY(edCmd_t, cmds);
    uint32_t cap, depth, req;
    void const *owner;
    char label[ED_GROUP_LABEL];
    edString_t name; /* Ed_BatchName's: the Edit menu's name of the group, S_COUNT for its first edit's */
} edb;

static void Ed_BatchPut(void);

bool Ed_BatchOpen(void) { return edb.depth && edb.owner == ed.doc.w3e; }
edCmd_t const *Ed_BatchLast(void) {
    return Ed_BatchOpen() && ARRAY_COUNT(edb.cmds) ? &edb.cmds[ARRAY_COUNT(edb.cmds) - 1] : NULL;
}

bool Ed_BatchTake(edCmd_t const *cmd) {
    if (!Ed_BatchOpen()) return false;
    /* An edit of someone else lands after the batch alone: a hand edit after an AI request that left its batch open
     * joined it, so Ctrl+Z or the Agent panel's Revert took the user's edit back with the AI's. While the batch's
     * request still runs (the user's edit came in its wait or ed_stroke, ed_agent_input.c), the batch splits: what it
     * holds goes into the history, and it stays open for the request's next edits, a second step under its label. */
    if (cmd->req != edb.req && edb.req && edb.req == Ed_AgentRunningReq()) return Ed_BatchPut(), false;
    if (cmd->req != edb.req) return Ed_BatchEnd(), false;
    if (ARRAY_COUNT(edb.cmds) == edb.cap) {
        uint32_t const cap = edb.cap ? edb.cap * 2 : ED_BATCH_GROW;
        edCmd_t *grown = realloc(edb.cmds, cap * sizeof(*grown));
        /* out of memory: the batch so far goes into the history, so this edit lands after it, in order */
        if (!grown) return fprintf(stderr, "editor: out of memory for a batch of %u edits; it ends here\n", cap), Ed_BatchEnd(), false;
        edb.cmds = grown, edb.cap = cap;
    }
    edb.cmds[ARRAY_COUNT(edb.cmds)++] = *cmd;
    return true;
}

void Ed_BatchEnd(void) {
    if (!Ed_BatchOpen()) return;
    Ed_BatchPut();
    edb.depth = edb.req = 0, edb.owner = NULL, edb.label[0] = '\0';
}

/* The open batch's edits so far into the history as one entry; the batch, its label and its maker stay (Ed_BatchEnd
 * closes it after). An empty batch puts nothing. */
static void Ed_BatchPut(void) {
    uint32_t const n = ARRAY_COUNT(edb.cmds), req = edb.req;
    edCmd_t *cmds = edb.cmds;
    edString_t const name = edb.name;
    bool const named = edb.label[0] || name != S_COUNT, group = n > 1 || (n && named); /* keeps its name */
    edCmdGroup_t *g = group ? calloc(1, sizeof(*g)) : NULL;
    if (g) memcpy(g->label, edb.label, sizeof(g->label));
    edb.cmds = NULL, ARRAY_COUNT(edb.cmds) = 0, edb.cap = 0; /* the history takes them now */
    /* Ed_History, not Ed_Push: each edit got its revision when it was made (ed_changes.c), joining adds none */
    if (g) {
        g->cmds = cmds, ARRAY_COUNT(g->cmds) = n, g->name = name; /* S_COUNT: named after its first edit */
        return Ed_History(&(edCmd_t){ .kind = CMD_GROUP, .layer = cmds[0].layer, .rec.group = g, .req = req });
    }
    /* HACK: no memory for the group: each edit goes into the history alone, in order, rather than being lost */
    if (group) fprintf(stderr, "editor: out of memory for a batch's group; its %u edits are pushed one by one\n", n);
    FOR_LOOP(i, n) Ed_History(&cmds[i]);
    free(cmds);
}

void Ed_BatchEndReq(uint32_t req) {
    if (Ed_BatchOpen() && edb.req == req) Ed_BatchEnd();
}

void Ed_BatchBegin(void) {
    if (edb.depth && !Ed_BatchOpen()) Ed_BatchEnd(); /* never: ed_tabs.c ends a batch before its document leaves */
    if (!edb.depth) edb.req = Ed_AgentReq(), edb.name = S_COUNT; /* whose batch it is (a request, the user), unnamed */
    edb.owner = ed.doc.w3e, edb.depth++;
}

/* The name of an edit of the history as the Edit menu shows it (ed_ui.c hands its own name for the edit): an AI
 * request's edit says so, and a named or AI batch says its name and how many edits it holds, "AI: Shop area (3
 * edits)". The user's edits keep their name. */
cstring_t Ed_BatchText(edCmd_t const *cmd, cstring_t name) {
    static char text[ED_GROUP_LABEL + 2 * ED_MAX_STRING]; /* the label or the name, the prefix and the count */
    edCmdGroup_t const *g = cmd->kind == CMD_GROUP ? cmd->rec.group : NULL;
    cstring_t const own = g && g->label[0] ? g->label : name, ai = cmd->req ? ED_BATCH_AI : "";
    uint32_t const n = g ? ARRAY_COUNT(g->cmds) : 1;
    if (!cmd->req && own == name) return name;
    if (!g) snprintf(text, sizeof(text), "%s%s", ai, own);
    else snprintf(text, sizeof(text), "%s%s (%u edit%s)", ai, own, n, n == 1 ? "" : "s");
    return text;
}

void Ed_BatchName(edString_t name) {
    if (Ed_BatchOpen() && edb.depth == 1) edb.name = name; /* inside another batch the outer one keeps its name */
}

void Ed_BatchClose(void) {
    if (!Ed_BatchOpen()) return;
    if (--edb.depth) return;
    edb.depth = 1, Ed_BatchEnd();
}

/* ed_begin ["label"]: a batch opens on the open map, or goes one level deeper. Without a map there is nothing to
 * batch, and no error: a request that starts with ed_open or ed_newmap is wrapped too (tools/oww_editor.py), its
 * ed_end then finds no batch. The label (its words joined, the outermost level's) names the batch in the Edit menu
 * and the AI request in the Agent panel. */
static void Ed_Begin_f(void) {
    if (!ed.doc.open) return Ed_Reply("batch none (no map is open)");
    Ed_BatchBegin();
    for (int i = 1, n = 0; i < ed.ei.Argc() && edb.depth == 1 && n < (int)sizeof(edb.label); i++)
        n += snprintf(edb.label + n, sizeof(edb.label) - (size_t)n, "%s%s", i > 1 ? " " : "", ed.ei.Argv(i));
    if (!edb.label[0]) return Ed_Reply("batch begin depth=%u", edb.depth);
    Ed_AgentLabel(edb.label);
    Ed_Reply("batch begin depth=%u label=\"%s\"", edb.depth, edb.label);
}

/* ed_end: one level of ed_begin closed; the last one puts the batch into the history. No batch: nothing to do. */
static void Ed_End_f(void) {
    /* rev: the revision the request left the map at, what the AI's next ed_expect names (ed_changes.c) */
    if (!Ed_BatchOpen()) return Ed_Reply("batch none history=%u/%u rev=%u", ed.doc.done, ed.doc.count, Ed_Rev());
    uint32_t const n = ARRAY_COUNT(edb.cmds);
    Ed_BatchClose();
    if (Ed_BatchOpen()) return Ed_Reply("batch end depth=%u edits=%u", edb.depth, n);
    Ed_Reply("batch end edits=%u history=%u/%u rev=%u", n, ed.doc.done, ed.doc.count, Ed_Rev());
}

void Ed_BatchInit(void) {
    ed.ei.AddCommand("ed_begin", Ed_Begin_f);
    ed.ei.AddCommand("ed_end", Ed_End_f);
}

void Ed_BatchShutdown(void) {
    Ed_BatchEnd();
    ed.ei.RemoveCommand("ed_begin");
    ed.ei.RemoveCommand("ed_end");
}
