/* ed_agent_follow.c - Follow agent (docs/editor/agent-follow.md). The editor looks at the next brush or placement
 * before the bridge applies it. The original command stays in the host's queue while the camera travels. */
#include "ed_agent_follow.h"
#include "ed_agent.h"
#include "ed_ai.h"
#include "ed_control.h"
#include "ed_fit.h"
#include "editor/edp_theme.h"
#include <stdlib.h>
#include <string.h>

#define ED_FOLLOW_LABEL "Follow agent"
#define ED_FOLLOW_BOX 30.0f     // pixels for the header checkbox and its gap
#define ED_FOLLOW_BUDGET 7000u  // ms of motion per request, leaving time for edits in the bridge's 15 s timeout
#define ED_FOLLOW_PAN 620.0f    // ms to cross a full view or more without a long flight on a large map
#define ED_FOLLOW_PAUSE 180.0f  // ms to see each placement before moving on to the next
#define ED_FOLLOW_NEAR 0.10f    // fraction of zoom within which only the marker moves, sparing small camera jitters
#define ED_FOLLOW_RADIUS 14.0f  // logical pixels around a point, visible over both the terrain and a tree crown

/* The preference lasts across sessions. A pan belongs to one bridge request. last and zoom let a user take
 * the camera back for the rest of that request by moving it with the keyboard, mouse or minimap. */
static struct {
    nk_bool on;
    bool moving, paused;
    vec2_t from, last, point;
    float zoom;
    uint32_t start, limit, left;
} edfollow;

void Ed_FollowInit(void) {
    memset(&edfollow, 0, sizeof(edfollow));
    edfollow.on = atoi(ed.ei.CvarString("ed_agent_follow", "0")) != 0;
}

float Ed_FollowWidth(void) { return Ed_TextWidth(ED_FOLLOW_LABEL) + ED_FOLLOW_BOX; }

void Ed_FollowToggle(struct nk_context *nk) {
    if (nk_widget_is_hovered(nk)) Ed_Tooltip("Pan to each map edit. Move the camera to pause until the next request.");
    if (!nk_checkbox_label(nk, ED_FOLLOW_LABEL, &edfollow.on)) return;
    ed.ei.InsertText(edfollow.on ? "seta ed_agent_follow 1" : "seta ed_agent_follow 0");
}

/* Share the travel time across the request, including large terrain batches. Separators inside labels can
 * only shorten a pan. The elapsed time cap also covers commands added by a running script. */
void Ed_FollowBegin(cstring_t cmds) {
    edfollow.moving = edfollow.paused = false;
    uint32_t lines = 1;
    for (cstring_t p = cmds; *p; p++) lines += *p == '\n' || *p == ';';
    edfollow.limit = ED_FOLLOW_BUDGET / lines;
    edfollow.left = ED_FOLLOW_BUDGET;
}

/* A hand edit or a tab switch can change which record an index means between two frames. Stop as ed_expect
 * does. The bridge closes its batch at request end, preserving the edits that were already made. */
void Ed_FollowChanged(void) {
    if (!edfollow.moving || !Ed_AgentRunningReq()) return;
    edfollow.moving = false;
    Ed_ReplyError("The map changed during Follow agent. Read the new revision before continuing.");
    ed.ei.ClearText();
}

/* Start during the command's first dispatch. The host dispatches it again once per frame, even when the
 * command was the last line. Render the target once before committing. Keep zoom, angles and selection. */
bool Ed_FollowPoint(float x, float y) {
    if (!edfollow.on || !Ed_AgentReq() || edfollow.paused || !edfollow.left || !edfollow.limit)
        return edfollow.moving = false;
    float r[4];
    Ed_MapRect(r);
    if (!edfollow.moving) {
        edfollow.point = (vec2_t){ MAX(r[0], MIN(x, r[2])), MAX(r[1], MIN(y, r[3])) };
        edfollow.from = edfollow.last = ed.cam.pos;
        edfollow.zoom = ed.cam.dist;
        edfollow.start = ed.time;
        edfollow.moving = true;
    }
    if (ed.cam.dist != edfollow.zoom || Vector2_distance(&ed.cam.pos, &edfollow.last) > 0) {
        edfollow.paused = true;
        return edfollow.moving = false;
    }
    uint32_t const elapsed = ed.time - edfollow.start;
    float const range = Vector2_distance(&edfollow.from, &edfollow.point) / edfollow.zoom;
    float const travel = ED_FOLLOW_PAUSE + MIN(1.0f, range) * ED_FOLLOW_PAN;
    float const span = MIN(travel, MIN(edfollow.limit, edfollow.left));
    float const f = MIN(1.0f, elapsed / (span * 0.8f));
    if (range > ED_FOLLOW_NEAR) ed.cam.pos = edfollow.last = Vector2_lerp(&edfollow.from, &edfollow.point, f * f * (3 - 2 * f));
    if (elapsed < span && ed.ei.DeferCommand()) return true;
    if (elapsed < span) fprintf(stderr, "editor: could not defer %s for Follow agent\n", ed.ei.Argv(0));
    edfollow.left -= MIN(edfollow.left, elapsed);
    edfollow.moving = false;
    return false;
}

/* Mark the pending point without moving the real pointer or changing the selection. */
void Ed_FollowDraw(struct nk_command_buffer *out) {
    if (!edfollow.moving) return;
    struct nk_vec2 p;
    float const x = edfollow.point.x, y = edfollow.point.y, r = ED_FOLLOW_RADIUS;
    if (!Ed_Project(x, y, ed.re->GetHeightAtPoint(x, y), &p)) return;
    struct nk_rect const circle = nk_rect(p.x - r, p.y - r, r * 2, r * 2);
    nk_stroke_circle(out, circle, 4.0f, nk_rgba(0, 0, 0, 160));
    nk_stroke_circle(out, circle, 2.0f, Edp_Theme()->accent);
}

/* Look at a deletion while its record still exists. Regions store opposite corners in place of a point. */
bool Ed_FollowObject(edLayer_t layer, uint32_t index) {
    float const *p = Ed_Pos(layer, index);
    if (layer == LAYER_REGIONS) return Ed_FollowPoint((p[0] + p[2]) / 2, (p[1] + p[3]) / 2);
    return Ed_FollowPoint(p[0], p[1]);
}
