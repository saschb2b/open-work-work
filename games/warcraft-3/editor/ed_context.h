/*
 * ed_context.h - what the user points the AI at (ed_context.c, docs/editor/agent-panel.md): ed_context tells the AI
 * the user's selection and the view's middle, or what the user pinned with the Agent panel's Pin, so "put a shop
 * here" or "fix these two" needs no coordinates or creation numbers typed into a chat.
 */
#ifndef ed_context_h
#define ed_context_h

#include "ed_local.h"

#define ED_CONTEXT_REFS 64 // records of one layer a pin keeps and ed_context names by creation number; more are +N

/* ed_agent.c's header row: Pin selection (the selection and the view's middle kept for ed_context), or Unpin; a cell
 * of the row each. The pin as a few words for the row's text into out, empty while nothing is pinned. */
void Ed_ContextPin(struct nk_context *nk);
float Ed_ContextPinWidth(void);
void Ed_ContextSummary(char *out, size_t size);
void Ed_ContextInit(void);
void Ed_ContextShutdown(void);

#endif
