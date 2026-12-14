/*
 * ed_agent.h - the Agent panel (ed_agent.c, docs/editor/agent-panel.md): the user watches, reviews and steers what an
 * AI does through the live bridge. Each bridge request is a card in a bottom-dock tab beside the Console, with its
 * name (ed_begin "<label>", the CLI's --intent), whether it works, is done or failed, chips counting what it
 * touched, and Show, Revert (Restore) and Keep; the status bar shows "AI working..." while one runs. The host tells
 * the module where a request begins and ends (editorExport_t.BridgeBegin, BridgeEnd); Ed_Push stamps each edit with
 * the running request (edCmd_t.req), which Revert and ed_undo's guard read.
 */
#ifndef ed_agent_h
#define ed_agent_h

#include "ed_changes.h"

#define ED_AGENT_CARDS 32  // requests the panel keeps, newest first; the oldest leaves for a new one
#define ED_AGENT_REFS 512  // records a card remembers for Show; more are counted in its chips and not selected
#define ED_AGENT_TEXT 96   // bytes; a card's name (the label, else its first command) and its last error, longer cut
#define ED_AGENT_ROW 24.0f // pixels; a card's row: the badge, the name, the chips and the buttons in one line

/* A placed record a request touched, by creation number (a camera by index: ed_changes.c's Ed_ChangeRef). */
typedef struct { edLayer_t layer; uint32_t ref; } edAgentRef_t;

/* What a request touched, for ed_agent_review.c's outline of one waiting for review and the Outliner's Last AI request
 * filter: its name, its first records and, when area, the world rectangle of terrain it changed. Points into its card,
 * valid until the next frame. */
typedef struct {
    cstring_t name;
    edAgentRef_t const *refs;
    uint32_t count;
    bool area;
    float rect[4];
} edAgentMarks_t;

/* ed_main.c: the panel registered in the workspace's bottom dock (after Ed_WorkspaceInit), its cards let go */
void Ed_AgentInit(void);
void Ed_AgentShutdown(void);
/* editorExport_t.BridgeBegin and BridgeEnd: a request's card opens before its first command runs, and closes */
void Ed_AgentBegin(cstring_t id, cstring_t cmds);
void Ed_AgentEnd(bool ok);
/* editorExport_t.BridgeHold: with Ask first on, a request that edited waits for the user's Accept or Reject once its
 * commands ran (ed_agent_review.h); true while it waits. Ed_AgentPending: what it touched, false while none waits. */
bool Ed_AgentHold(void);
bool Ed_AgentPending(edAgentMarks_t *out);
/* ed_outliner.c's Last AI request: the newest request on the open map whose edits stand (not reverted or rejected) and
 * that touched a placed record; false when there is none. */
bool Ed_AgentLast(edAgentMarks_t *out);
/* A record a card remembers, its index on the map now; -1 when it was taken out since */
int32_t Ed_AgentFind(edAgentRef_t const *it);
/* The running request's number, which Ed_Push stamps on each edit (edCmd_t.req); 0 while none runs: the user's */
uint32_t Ed_AgentReq(void);
/* The running request's number whoever's input this is, 0 while none runs: ed_batch.c splits its batch on a hand edit */
uint32_t Ed_AgentRunningReq(void);
/* ed_batch.c's ed_begin "<label>": the running request's name. Ed_ReplyError: one more error of it. */
void Ed_AgentLabel(cstring_t label);
void Ed_AgentError(cstring_t msg);
/* ed_changes.c's Ed_Changed: an edit made, undone or redone while a request runs goes into its card's chips */
void Ed_AgentChanged(edCmd_t const *cmd, edChangeAct_t act);
/* ed_ui.c's status bar: the "AI working..." pill's width (0 while no request runs) and the pill, which brings the
 * Agent panel to the front when clicked; an empty cell while none runs */
float Ed_AgentPillWidth(void);
void Ed_AgentPill(struct nk_context *nk);
/* A chip, text on a rounded fill in the row's next cell: a card's badge and chips, the History panel's AI / You */
void Ed_AgentChip(struct nk_context *nk, cstring_t text, struct nk_color fg, struct nk_color bg);

#endif
