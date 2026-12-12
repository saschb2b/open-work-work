/*
 * ed_batch.c - ed_begin and ed_end: the edits between them one entry of the history (ed_batch.h,
 * docs/editor/ai-batch.md). Each edit is applied when it is made, with its pathing and shadows, exactly as alone;
 * only its place in the history waits for ed_end, which pushes them as a CMD_GROUP (ed_group.c runs it back last
 * edit first). The batch belongs to the document that was open at ed_begin, known by its war3map.w3e: a background
 * tab's document that ed_tabs.c swaps in to close it never takes the batch.
 */
#include "ed_batch.h"
#include "ed_ai.h"
#include "ed_changes.h"
#include "ed_group.h"
#include <stdlib.h>

#define ED_BATCH_GROW 64 // edits; first size of the batch's array, which doubles from there

/* The open batch: its edits in the order they were applied, how many ed_begin deep it is, and the document's
 * war3map.w3e it was opened on. Zero when no batch is open. */
static struct {
    ARRAY(edCmd_t, cmds);
    uint32_t cap, depth;
    void const *owner;
} edb;

bool Ed_BatchOpen(void) { return edb.depth && edb.owner == ed.doc.w3e; }
edCmd_t const *Ed_BatchLast(void) {
    return Ed_BatchOpen() && ARRAY_COUNT(edb.cmds) ? &edb.cmds[ARRAY_COUNT(edb.cmds) - 1] : NULL;
}

bool Ed_BatchTake(edCmd_t const *cmd) {
    if (!Ed_BatchOpen()) return false;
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
    uint32_t const n = ARRAY_COUNT(edb.cmds);
    edCmd_t *cmds = edb.cmds;
    edCmdGroup_t *g = n > 1 ? calloc(1, sizeof(*g)) : NULL;
    edb.cmds = NULL, ARRAY_COUNT(edb.cmds) = 0, edb.cap = edb.depth = 0, edb.owner = NULL; /* the history takes them now */
    /* Ed_History, not Ed_Push: each edit got its revision when it was made (ed_changes.c), joining adds none */
    if (n == 1) Ed_History(&cmds[0]);
    else if (g) {
        g->cmds = cmds, ARRAY_COUNT(g->cmds) = n, g->name = S_COUNT; /* named after its first edit, as a selection's */
        return Ed_History(&(edCmd_t){ .kind = CMD_GROUP, .layer = cmds[0].layer, .rec.group = g });
    } else if (n) {
        /* HACK: no memory for the group: each edit goes into the history alone, in order, rather than being lost */
        fprintf(stderr, "editor: out of memory for a batch's group; its %u edits are pushed one by one\n", n);
        FOR_LOOP(i, n) Ed_History(&cmds[i]);
    }
    free(cmds);
}

void Ed_BatchBegin(void) {
    if (edb.depth && !Ed_BatchOpen()) Ed_BatchEnd(); /* never: ed_tabs.c ends a batch before its document leaves */
    edb.owner = ed.doc.w3e, edb.depth++;
}

void Ed_BatchClose(void) {
    if (!Ed_BatchOpen()) return;
    if (--edb.depth) return;
    edb.depth = 1, Ed_BatchEnd();
}

/* ed_begin: a batch opens on the open map, or goes one level deeper. Without a map there is nothing to batch, and no
 * error: a request that starts with ed_open or ed_newmap is wrapped too (tools/oww_editor.py), its ed_end then finds
 * no batch. */
static void Ed_Begin_f(void) {
    if (!ed.doc.open) return Ed_Reply("batch none (no map is open)");
    Ed_BatchBegin();
    Ed_Reply("batch begin depth=%u", edb.depth);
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
