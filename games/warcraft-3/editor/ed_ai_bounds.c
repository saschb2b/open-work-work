/*
 * ed_ai_bounds.c - a map's camera bounds for the AI bridge (ed_ai.h, docs/editor/ai-bounds.md): ed_bounds replies the
 * terrain's size, war3map.w3i's camera margins, the playable area and the camera bounds, and sets the four margins as
 * the Map Properties dialog's Size page does with Modify Camera Bounds on: what its arrows refuse is refused
 * (Ed_CameraInOrder), and the margins go in as its OK puts them on a map that can be resized (ed_resize.c's
 * Ed_ResizeOK), one undoable edit in which the terrain's map edge and the pathing along it follow the margins.
 */
#include "ed_ai.h"
#include "ed_resize.h"

#define ED_AI_SIDES 4 // war3map.w3i's camera margins: left, right, bottom, top

/* The bounds as war3map.w3i and war3map.w3e hold them: the terrain's size in tiles, the margins, the playable area in
 * tiles and its edges in world units, the camera bounds' lower left and upper right corners. */
static void Ed_AIBoundsReply(void) {
    w3iFile_t const *w = ed.doc.w3i;
    w3eFile_t const *e = ed.doc.w3e;
    int32_t const *m = w->margins;
    float area[8];
    W3_PlayableEdges(w, e, area);
    Ed_Reply("bounds size=%ux%u margins=%d,%d,%d,%d playable=%ux%u area=%g,%g,%g,%g camera=%g,%g,%g,%g history=%u/%u",
             e->width - 1, e->height - 1, m[0], m[1], m[2], m[3], w->width, w->height, area[0], area[1], area[2],
             area[3], w->camera[0], w->camera[1], w->camera[2], w->camera[3], ed.doc.done, ed.doc.count);
}

/* ed_bounds [margins <left> <right> <bottom> <top>]: the bounds, or the camera margins in tiles set; the margins the
 * map has already are no edit, as the dialog's OK makes none. */
static void Ed_Bounds_f(void) {
    int32_t m[ED_AI_SIDES];
    cstring_t why = "";
    edCopies_t work;
    w3iFile_t t;
    bool ok = ed.ei.Argc() == 2 + ED_AI_SIDES && !strcasecmp(ed.ei.Argv(1), "margins");
    if (!Ed_AINeedMap("ed_bounds")) return;
    if (!ed.doc.w3i || !ed.doc.w3e)
        return Ed_ReplyError("ed_bounds: %s keeps war3map.w3i or war3map.w3e as read", ed.doc.path);
    if (ed.ei.Argc() == 1) return Ed_AIBoundsReply();
    FOR_LOOP(i, ED_AI_SIDES) ok = ok && Ed_AIInt(ed.ei.Argv(2 + i), &m[i]);
    if (!ok) return Ed_ReplyError("usage: ed_bounds [margins <left> <right> <bottom> <top>]");
    if (m[0] < 0 || m[1] < 0 || m[2] < 0 || m[3] < 0)
        return Ed_ReplyError("ed_bounds: margins %d %d %d %d hold a negative margin", m[0], m[1], m[2], m[3]);
    t = *ed.doc.w3i, memcpy(t.margins, m, sizeof(m));
    if (!Ed_CameraInOrder(&t, ed.doc.w3e))
        return Ed_ReplyError("ed_bounds: margins %d %d %d %d leave the camera bounds no room: the playable area must be over %g tiles wide and %g high", m[0], m[1], m[2], m[3], 2 * W3_CAMERA_SIDE / TILE_SIZE, 2 * W3_CAMERA_END / TILE_SIZE);
    if (!memcmp(m, ed.doc.w3i->margins, sizeof(m))) return Ed_AIBoundsReply();
    if (!Ed_CanResize(&why)) return Ed_ReplyError("ed_bounds: the map cannot be resized: %s", why);
    if (!Ed_WorkOpen(&work)) return Ed_ReplyError("ed_bounds: %s", ed.status);
    memcpy(work.w3i->margins, m, sizeof(m)), W3_CameraBounds(work.w3i, ed.doc.w3e);
    ok = Ed_ResizeOK(&work, (int32_t[ED_AI_SIDES]){ 0 }); /* no tiles added: the terrain keeps its size */
    Ed_WorkClose(&work);
    if (!ok) return Ed_ReplyError("ed_bounds: %s", ed.status);
    Ed_AIBoundsReply();
}

void Ed_AIBoundsInit(void) { ed.ei.AddCommand("ed_bounds", Ed_Bounds_f); }
void Ed_AIBoundsShutdown(void) { ed.ei.RemoveCommand("ed_bounds"); }
