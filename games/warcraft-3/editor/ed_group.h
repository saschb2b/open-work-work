/*
 * ed_group.h - several edits as one (ed_group.c, docs/editor/selection.md): what a selection of many objects does at
 * once (a move, a delete) is one entry of the history, which Undo takes back whole. ed_doc.c runs a group through its
 * own Ed_Apply; ed_select.c makes them.
 */
#ifndef ed_group_h
#define ed_group_h

#include "ed_local.h"

#define ED_GROUP_LABEL 64 // bytes; a batch's own name (ed_begin "<label>", the MCP tool's intent), longer cut

/* CMD_GROUP's edits, in the order they were applied; undo runs them last to first. Each is a whole edit with its own
 * record and pathing cells; the group owns them. name: the Edit menu's name of the group, S_COUNT for its first
 * edit's (by command and layer, as one such edit is named). label: a batch's name as ed_begin gave it, which the
 * Edit menu shows instead (ed_batch.c's Ed_BatchText), empty for none. */
typedef struct edCmdGroup {
    ARRAY(edCmd_t, cmds);
    edString_t name;
    char label[ED_GROUP_LABEL];
} edCmdGroup_t;

/* ed_doc.c: one edit forward or back, and what it holds let go as it leaves the history */
bool Ed_Apply(edCmd_t *cmd, bool forward);
void Ed_Drop(edCmd_t *cmd, bool done);

bool Ed_GroupRun(edCmd_t const *cmds, uint32_t count, edString_t name);
bool Ed_GroupApply(edCmd_t *cmd, bool forward);
void Ed_GroupFree(edCmd_t *cmd, bool done);
edCmd_t const *Ed_GroupNamed(edCmd_t const *cmd, edString_t *name);

#endif
