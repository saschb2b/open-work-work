/*
 * ed_history.h - the History panel (ed_history.c, docs/editor/history-panel.md): every step of the map's undo history
 * in a bottom-dock tab, newest first, each with a badge saying who made it (AI, a bridge request's, or You) and
 * whether it is undone; a click on a row undoes or redoes to it. Beside the Agent panel, which shows the AI's
 * requests, it shows the AI's and the user's edits in the one order Ctrl+Z takes them back.
 */
#ifndef ed_history_h
#define ed_history_h

#include "ed_local.h"

#define ED_HISTORY_BADGE 44.0f // pixels; the AI / You badge's cell
#define ED_HISTORY_ROW 22.0f   // pixels; one step's row

/* ed_agent.c's Ed_AgentInit: the panel registered in the workspace's bottom dock, after the Agent tab */
void Ed_HistoryPanelInit(void);
/* ed_ui.c: an edit's name as the Edit menu shows it after Undo or Redo, "AI: Shop area (3 edits)" */
cstring_t Ed_CmdText(edCmd_t const *cmd);

#endif
