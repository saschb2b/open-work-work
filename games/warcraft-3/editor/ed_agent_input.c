/*
 * ed_agent_input.c - whose input an edit comes from while an AI request runs (ed_agent_input.h). A script's input
 * comes in as the same SDL events a hand makes; the host says which ones it queued (editorImport_t.EventScripted).
 * An edit happens while an event is handled (a key's shortcut, a press on the map) or in the frame after it (Nuklear
 * acts on a click when it draws the button; a brush paints while its button is held), so the source of the gesture
 * an edit belongs to is kept: the event that started it (a press, a key, typed text, the wheel). A pointer's move
 * belongs to the gesture it moves in, so the user's mouse moving over a request's ed_stroke leaves the stroke the
 * request's. Before, every edit made while a request ran was the request's, the user's during its wait too.
 */
#include "ed_agent_input.h"

/* Where the editor is: handling an event, drawing a frame, or neither (commands run, a request's among them). */
typedef enum { AGENT_IN_NONE, AGENT_IN_EVENT, AGENT_IN_FRAME } edAgentScope_t;

/* scope: as above. now: the event being handled is the user's. owner: the last gesture was started by the user.
 * fresh: the user started one this frame. held: mouse buttons the user holds. */
static struct {
    edAgentScope_t scope;
    bool now, owner, fresh;
    uint32_t held;
} edai;

void Ed_AgentInput(SDL_Event const *e, bool begin) {
    if (!begin) return (void)(edai.scope = AGENT_IN_NONE);
    bool const hand = !ed.ei.EventScripted();
    bool const starts = e->type == SDL_MOUSEBUTTONDOWN || e->type == SDL_KEYDOWN || e->type == SDL_TEXTINPUT || e->type == SDL_MOUSEWHEEL;
    bool const own = starts || e->type == SDL_MOUSEBUTTONUP || e->type == SDL_KEYUP; /* a release is its source's */
    if (starts) edai.owner = hand, edai.fresh = edai.fresh || hand;
    if (hand && e->type == SDL_MOUSEBUTTONDOWN) edai.held++;
    if (hand && e->type == SDL_MOUSEBUTTONUP && edai.held) edai.held--;
    edai.scope = AGENT_IN_EVENT, edai.now = own ? hand : edai.owner;
}

void Ed_AgentFrame(bool begin) {
    edai.scope = begin ? AGENT_IN_FRAME : AGENT_IN_NONE;
    if (!begin) edai.fresh = false;
}

bool Ed_AgentHand(void) {
    if (edai.scope == AGENT_IN_EVENT) return edai.now;
    return edai.scope == AGENT_IN_FRAME && edai.owner && (edai.fresh || edai.held);
}
