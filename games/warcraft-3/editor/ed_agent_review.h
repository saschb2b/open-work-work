/*
 * ed_agent_review.h - Ask before applying (ed_agent_review.c, docs/editor/agent-review.md): with "Ask first" on in the
 * Agent panel's header, an AI bridge request that edits is held after its last command (editorExport_t.BridgeHold,
 * ed_agent.c's Ed_AgentHold). Its edits stand on the map, outlined, until the user presses Accept or Reject on its
 * card; meanwhile the host answers it pending and reads no next request, so the AI never builds on edits the user may
 * still take back. The choice lasts as the archived cvar ed_agent_ask.
 */
#ifndef ed_agent_review_h
#define ed_agent_review_h

#include "ed_local.h"

#define ED_REVIEW_TOGGLE "Ask first"           /* the header's checkbox */
#define ED_REVIEW_PILL "AI waiting for review" /* the status bar's pill while a request waits */

/* ed_agent.c's Ed_AgentInit: Ask first as ed_agent_ask left it. Ed_AgentAsking: whether it is on. */
void Ed_AgentReviewInit(void);
bool Ed_AgentAsking(void);
/* The Agent panel's header: the checkbox's width, and the checkbox in the row's next cell */
float Ed_AgentAskWidth(void);
void Ed_AgentAskToggle(struct nk_context *nk);
/* ed_view.c's overlays: the waiting request's records and terrain outlined; how many outlines the last frame drew */
void Ed_AgentReviewDraw(struct nk_command_buffer *out);
uint32_t Ed_AgentReviewOutlines(void);

#endif
