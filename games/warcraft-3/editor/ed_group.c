/*
 * ed_group.c - several edits as one entry of the history (CMD_GROUP, docs/editor/selection.md). Each edit of a group
 * is applied as it would be alone, with the pathing and shadows it rebuilds, one after the other; undo takes them back
 * last to first, so every edit finds the lists as it left them. A group of deletes is therefore given from the highest
 * index of a layer down: no delete moves a record a later one names.
 */
#include "ed_group.h"
#include "ed_select.h"
#include <stdlib.h>

/* Whether an edit's record is in its list after the edit ran forward or back. A batch (ed_batch.c) also groups
 * edits that hold no record, terrain or files: those select nothing (a terrain edit read as a delete selected the
 * index its rectangle happened to share with a record). */
static bool Ed_GroupIn(edCmd_t const *c, bool forward) {
    return c->kind == CMD_MOVE || c->kind == CMD_MODIFY || (c->kind == CMD_PLACE && forward) || (c->kind == CMD_DELETE && !forward);
}

/* The group's records that are in their lists become the selection: what was moved or put in, forward; what a delete
 * took out, back. */
static void Ed_GroupSelect(edCmdGroup_t const *g, bool forward) {
    Ed_SelNone();
    FOR_EACH_ARRAY(edCmd_t, c, g->cmds) if (Ed_GroupIn(c, forward)) Ed_SelAdd((edPick_t){ c->layer, (int32_t)c->index });
}

/* The group forward (redo) or back (undo, last edit first), each edit with its pathing cells. False when a record
 * could not be put in: the edits before it stay applied (logged by Ed_Apply). */
bool Ed_GroupApply(edCmd_t *cmd, bool forward) {
    edCmdGroup_t *g = cmd->rec.group;
    bool ok = true;
    FOR_LOOP(i, ARRAY_COUNT(g->cmds)) {
        edCmd_t *c = &g->cmds[forward ? i : ARRAY_COUNT(g->cmds) - 1 - i];
        ok = Ed_Apply(c, forward) && ok;
        Ed_PathApply(c, forward);
    }
    Ed_GroupSelect(g, forward);
    return ok;
}

void Ed_GroupFree(edCmd_t *cmd, bool done) {
    edCmdGroup_t *g = cmd->rec.group;
    FOR_EACH_ARRAY(edCmd_t, c, g->cmds) Ed_Drop(c, done);
    free(g->cmds), free(g);
    cmd->rec.group = NULL;
}

/* The edit a group is named after, and the name it gave itself (S_COUNT: none); a single edit is its own. */
edCmd_t const *Ed_GroupNamed(edCmd_t const *cmd, edString_t *name) {
    *name = cmd->kind == CMD_GROUP ? cmd->rec.group->name : S_COUNT;
    return cmd->kind == CMD_GROUP ? cmd->rec.group->cmds : cmd;
}

/* count edits (at least one; CMD_MOVE, CMD_DELETE, CMD_PLACE or CMD_MODIFY, as Ed_Move and the others make them)
 * applied in order and pushed as one, the group taking what they hold; its records become the selection. False, and
 * nothing changed, when memory runs out: the edits already applied are taken back. */
bool Ed_GroupRun(edCmd_t const *cmds, uint32_t count, edString_t name) {
    edCmdGroup_t *g = calloc(1, sizeof(*g));
    Ed_EndDrag();
    if (g) g->cmds = malloc(count * sizeof(*cmds));
    if (!g || !g->cmds) {
        free(g);
        return Ed_Fail(S_ERROR_SYSTEM, ed.doc.path, "out of memory for an edit of %u objects", count), false;
    }
    memcpy(g->cmds, cmds, count * sizeof(*cmds));
    g->name = name;
    FOR_LOOP(i, count) {
        edCmd_t *c = &g->cmds[i];
        Ed_PathPlace(c);
        if (Ed_Apply(c, true)) {
            Ed_PathEnd(c), ARRAY_COUNT(g->cmds) = i + 1;
            continue;
        }
        Ed_PathFree(c);
        edCmd_t back = { .kind = CMD_GROUP, .rec.group = g };
        Ed_GroupApply(&back, false);
        for (uint32_t k = i; k < count; k++) Ed_Drop(&g->cmds[k], false); /* never applied: each still holds its record */
        Ed_GroupFree(&back, false);
        return false;
    }
    Ed_Push(&(edCmd_t){ .kind = CMD_GROUP, .layer = cmds[0].layer, .rec.group = g });
    Ed_GroupSelect(g, true);
    return true;
}
