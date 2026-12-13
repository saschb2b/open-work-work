/*
 * ed_batch.h - several edits made one after the other as one entry of the history (ed_batch.c,
 * docs/editor/ai-batch.md): between ed_begin and ed_end every edit the document pushes (a placement, a terrain
 * stroke, an Object Editor field, a trigger) is applied as it comes and kept aside, and ed_end puts them into the
 * history as one CMD_GROUP, which Ctrl+Z takes back whole. An AI request that plants a forest is one step to undo,
 * and the 256 edits the history holds are not used up by one request. ed_doc.c hands each pushed edit to
 * Ed_BatchTake and closes an open batch before an undo, a redo, a write or a close; ed_tabs.c before another map's
 * tab takes the document.
 */
#ifndef ed_batch_h
#define ed_batch_h

#include "ed_local.h"

/* Ed_Push: while a batch of this document is open the applied edit joins it; true when it did. */
bool Ed_BatchTake(edCmd_t const *cmd);
/* ed_doc.c: an applied edit into the history without a new revision, Ed_Push already counted it (ed_changes.c) */
void Ed_History(edCmd_t const *cmd);
/* The open batch, every level of ed_begin, goes into the history as one edit (none for an empty batch, the edit
 * itself for one edit). Nothing for a batch of another document, which ed_tabs.c closed when it left. */
void Ed_BatchEnd(void);
/* ed_agent.c, as a bridge request ends: its batch, if it left one open, goes into the history as Ed_BatchEnd does */
void Ed_BatchEndReq(uint32_t req);
bool Ed_BatchOpen(void);
/* The open batch's last edit, the one Undo's menu names and an AI command reports; NULL for no batch or none yet. */
edCmd_t const *Ed_BatchLast(void);
/* One level of a batch opened on the open map, and one closed, the last putting it into the history: ed_begin and
 * ed_end, and a command that makes many edits as one (ed_scatter), inside a request's batch or alone. */
void Ed_BatchBegin(void);
void Ed_BatchClose(void);
/* The open batch's name in the Edit menu, World Editor's string (ed_sym.c's "Mirror Terrain"), when it is the
 * outermost level; otherwise the group is named after its first edit. */
void Ed_BatchName(edString_t name);
#define ED_BATCH_AI "AI: " /* what an AI request's edit's name starts with; the History panel's badge says it instead */
/* ed_ui.c: an edit's name as the Edit menu shows it, given the name of its first edit: "AI: Shop area (3 edits)" */
cstring_t Ed_BatchText(edCmd_t const *cmd, cstring_t name);
void Ed_BatchInit(void);
void Ed_BatchShutdown(void);

#endif
