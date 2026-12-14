/*
 * ed_agent_review.c - Ask before applying (ed_agent_review.h, docs/editor/agent-review.md): the Agent panel's "Ask
 * first" checkbox, and the outline of a request that waits for the user's Accept or Reject. The request's edits stand
 * on the map as made, so the AI's own reads see them and the user sees them in place; the outline in the theme's
 * attention color marks which they are, as the card's "Review" badge says in words. ed_agent.c holds the card's state
 * and answers the host (Ed_AgentHold); this file is what the user sets and sees.
 */
#include "ed_agent_review.h"
#include "ed_agent.h"
#include "ed_fit.h"
#include "ed_region.h"
#include "ed_select.h"
#include "editor/edp_theme.h"
#include <stdlib.h>

#define ED_REVIEW_BOX 30.0f  // pixels; the checkbox's square and its gap before the label, at the header's row height
#define ED_REVIEW_LINE 2.0f  // pixels; the outline's line, a selection box's (ED_SEL_LINE), in another color
#define ED_REVIEW_MAX 256    // outlines one frame draws at most, as many as a large request's first records in view

/* ask: Ask first is on (ed_agent_ask). drawn: the outlines the last frame drew, which the tests read. */
static struct {
    nk_bool ask;
    uint32_t drawn;
} edrv;

void Ed_AgentReviewInit(void) { edrv.ask = atoi(ed.ei.CvarString("ed_agent_ask", "0")) != 0, edrv.drawn = 0; }
bool Ed_AgentAsking(void) { return edrv.ask; }
float Ed_AgentAskWidth(void) { return Ed_TextWidth(ED_REVIEW_TOGGLE) + ED_REVIEW_BOX; }

/* The choice lasts as an archived cvar, as World Editor's preferences do here (ed_prefs.c). Off by default: Revert
 * already takes a request back after the fact, and a gate on every request is friction most sessions do not want. */
void Ed_AgentAskToggle(struct nk_context *nk) {
    if (nk_widget_is_hovered(nk)) Ed_Tooltip("Hold each AI request's edits until you Accept or Reject them");
    if (!nk_checkbox_label(nk, ED_REVIEW_TOGGLE, &edrv.ask)) return;
    ed.ei.InsertText(edrv.ask ? "seta ed_agent_ask 1\n" : "seta ed_agent_ask 0\n");
}

/* A record's box: its model's, as a selected one's, else a selection box's least square on its point (a record whose
 * model is missing still shows); false when it is behind the camera. */
static bool Ed_AgentReviewBox(edLayer_t layer, uint32_t index, struct nk_rect *box) {
    float const *pos = Ed_Pos(layer, index);
    struct nk_vec2 p;
    if (Ed_SelBox(layer, index, box)) return true;
    if (!Ed_Project(pos[0], pos[1], pos[2], &p)) return false;
    *box = nk_rect(p.x - ED_SEL_MIN, p.y - ED_SEL_MIN, 2 * ED_SEL_MIN, 2 * ED_SEL_MIN);
    return true;
}

/* The waiting request's doodads and units still on the map boxed, its regions' and its terrain's rectangles
 * outlined on the ground; nothing while no request waits on the open map. */
void Ed_AgentReviewDraw(struct nk_command_buffer *out) {
    struct nk_color const color = Edp_Theme()->warning;
    edAgentMarks_t m;
    float pts[8];
    edrv.drawn = 0;
    if (!Ed_AgentPending(&m)) return;
    if (m.area && Ed_GroundRect(m.rect, pts)) nk_stroke_polygon(out, pts, 4, ED_REVIEW_LINE, color), edrv.drawn++;
    FOR_LOOP(i, m.count) {
        edAgentRef_t const *it = &m.refs[i];
        int32_t const at = Ed_AgentFind(it);
        struct nk_rect box;
        if (at < 0 || edrv.drawn == ED_REVIEW_MAX || !ed.layers[it->layer]) continue;
        if (it->layer == LAYER_REGIONS && Ed_GroundRect(Ed_Pos(it->layer, (uint32_t)at), pts))
            nk_stroke_polygon(out, pts, 4, ED_REVIEW_LINE, color), edrv.drawn++;
        else if (it->layer <= LAYER_UNITS && Ed_AgentReviewBox(it->layer, (uint32_t)at, &box))
            nk_stroke_rect(out, box, 0, ED_REVIEW_LINE, color), edrv.drawn++;
    }
}

uint32_t Ed_AgentReviewOutlines(void) { return edrv.drawn; }
