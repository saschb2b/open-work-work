/*
 * ed_agent_input.h - whose input an edit comes from while an AI request runs (ed_agent_input.c,
 * docs/editor/agent-panel.md#who-made-an-edit): the request's own scripted input (ed_click, ed_key, ed_stroke), which
 * the host marks (editorImport_t.EventScripted), or the user's hand during the request's wait. ed_agent.c's
 * Ed_AgentReq stamps an edit by hand 0, the user's, and ed_batch.c splits the request's open batch around it.
 */
#ifndef ed_agent_input_h
#define ed_agent_input_h

#include "ed_local.h"

/* ed_main.c: around each event the editor handles (begin true, then false) and around each frame */
void Ed_AgentInput(SDL_Event const *e, bool begin);
void Ed_AgentFrame(bool begin);
/* Whether an edit made now is the user's hand's: while an event of the user's is handled, or while a frame acts on a
 * gesture the user started (a click this frame, a button the user holds). False while commands run. */
bool Ed_AgentHand(void);

#endif
