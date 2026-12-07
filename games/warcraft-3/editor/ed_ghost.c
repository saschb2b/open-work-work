/*
 * ed_ghost.c - the placement ghost says where the chosen object cannot go (docs/editor/placement-ghost.md). The
 * placement a click would make is checked against war3map.wpm as the edits keep it, and against the pathing textures
 * of the placed destructables, which war3map.wpm does not hold (the game stamps a tree when it loads the map): a
 * doodad or destructable with a pathing texture must not put a wall on a wall (a cliff, another object's wall); a
 * building or start location needs every cell of its texture walkable and buildable; a unit or item needs the cell
 * it stands on open to its movement type (UnitData.slk's movetp). Where it is refused the preview model is red, its
 * footprint lies on the ground with the cells in its way red, and a click places nothing unless Shift is held
 * (ed_view.c). Beside a refused ghost a line says so (OWWSTRING_PLACE_SHIFT in the editor's own
 * UI\OpenWorkWorkEditStrings.txt, as World Editor's data has no such text); while Shift is held the line and the red
 * go, since the click will place.
 * TODO: World Editor 1.29.2's own rules are not measured: it refuses placements and Shift overrides it, but which
 * cells it tests, and that it shows no footprint, is from use, not from its data ([WorldEditColors] names no colour
 * for it). Placed units and buildings are not in war3map.wpm, so one building is not refused on another.
 */
#include "ed_ghost.h"
#include "ed_doodad.h"
#include "ed_unit.h"
#include <math.h>
#include <stdlib.h>

#define ED_GHOST_HINT 14.0f   // pixels; the hint's corner right of and below the pointer, clear of the outline
#define ED_GHOST_REACH 512.0f // world units; how far from a cell a placed object is looked at: half the widest
                              // pathing texture of 1.29.2 (32 cells of 32 units)

/* The chosen object's footprint where a click would put it, and what refuses a cell of it: a footprint cell holding a
 * flag of on is refused by a pathing cell holding one flag of mask, or all of them (all). ed_ghost.c only. */
typedef struct {
    w3Footprint_t const *foot; /* NULL: the one cell a unit or item stands on */
    uint32_t turns;            /* quarter turns, W3_FootTurns */
    w3CellRect_t at;
    uint8_t on, mask;
    bool all;
} edGhost_t;

/* The footprint's cells on the ground: free, and in the way. The red is the pathing view's wall red, stronger. */
static struct nk_color const ed_ghost_cells[2] = { { 255, 255, 255, 70 }, { 255, 30, 30, 170 } };
static color32_t const ed_ghost_red = { 255, 70, 70, 255 }; /* the refused preview model's tint */
/* The hint's section and key in UI\OpenWorkWorkEditStrings.txt (games/warcraft-3/share), and its text as read. */
static cstring_t const ed_ghost_string[2] = { "OpenWorkWorkEditStrings", "OWWSTRING_PLACE_SHIFT" };
static char ed_ghost_hint[ED_MAX_STRING];

/* The hint from the editor's own strings; the key stands in, logged, where the file or the key is missing. */
void Ed_LoadGhost(void) {
    char *own = Ed_ReadText("UI\\OpenWorkWorkEditStrings.txt");
    stbIniCache_t mine = { 0 };
    cstring_t const hint = own && Stb_IniCacheLoadBuffer(&mine, own) ? Stb_IniCacheFind(&mine, ed_ghost_string[0], ed_ghost_string[1]) : NULL;
    if (!hint) fprintf(stderr, "editor: UI\\OpenWorkWorkEditStrings.txt has no %s\n", ed_ghost_string[1]);
    snprintf(ed_ghost_hint, sizeof(ed_ghost_hint), "%s", hint ? hint : ed_ghost_string[1]);
    Stb_IniCacheFree(&mine);
    free(own);
}

/* Whether Shift is held: the click will place whatever the pathing says. */
static bool Ed_GhostForced(void) { return SDL_GetModState() & KMOD_SHIFT; }

/* A doodad's or destructable's pathing texture as a wall in the way of others; NULL for none and for a bridge, whose
 * texture clears the pathing under it. */
static w3Footprint_t const *Ed_WallOf(uint32_t id) {
    w3Stamp_t const st = ed.doc.pathing.stamp(id, ed.doc.pathing.user);
    return st.foot && st.clears ? NULL : W3_PathTexture(Ed_PathTables(), id);
}

static bool Ed_Ghost(edGhost_t *g) {
    w3eFile_t const *w3e = ed.doc.w3e;
    dooDoodad_t d;
    dooUnit_t u;
    w3UnitSite_t site;
    if (!ed.doc.repath || !ed.doc.wpm) return false;
    if (Ed_Placing(&d)) {
        w3Footprint_t const *foot = Ed_WallOf(d.id);
        if (!foot) return false; /* no pathing, or a bridge: it goes anywhere */
        *g = (edGhost_t){ .foot = foot, .turns = W3_FootTurns(d.angle), .on = WC3_PATH_UNWALKABLE, .mask = WC3_PATH_SOLID };
        g->at = W3_FootRect(w3e, foot, d.pos, g->turns);
        return true;
    }
    if (!Ed_UnitPlacing(&u) || !Ed_ChosenSite(&site)) return false;
    *g = (edGhost_t){ .foot = site.foot, .turns = W3_FootTurns(u.angle), .on = 0xFF, .mask = site.move, .all = true };
    g->at = (w3CellRect_t){ (int32_t)floorf((u.pos[0] - w3e->center[0]) / W3_PATH_CELL), (int32_t)floorf((u.pos[1] - w3e->center[1]) / W3_PATH_CELL), 1, 1 };
    if (!site.foot) return true;
    g->mask = WC3_PATH_UNWALKABLE | WC3_PATH_UNBUILDABLE, g->all = false;
    g->at = W3_FootRect(w3e, site.foot, u.pos, g->turns);
    return true;
}

/* The pathing of cell (x, y): war3map.wpm's, and a wall where a placed destructable's pathing texture has one. */
static uint8_t Ed_CellPathing(int32_t x, int32_t y) {
    wpmFile_t const *wpm = ed.doc.wpm;
    w3eFile_t const *w3e = ed.doc.w3e;
    float const cx = w3e->center[0] + (x + 0.5f) * W3_PATH_CELL, cy = w3e->center[1] + (y + 0.5f) * W3_PATH_CELL;
    uint8_t cell = wpm->cells[(size_t)y * wpm->width + x];
    edList_t const *list = Ed_List(LAYER_DOODADS);
    FOR_LOOP(i, list ? ARRAY_COUNT(list->recs) : 0) {
        dooDoodad_t const *d = &((dooDoodad_t const *)list->recs)[i];
        if (fabsf(d->pos[0] - cx) > ED_GHOST_REACH || fabsf(d->pos[1] - cy) > ED_GHOST_REACH) continue;
        /* a doodad's wall and a bridge's clearing are in war3map.wpm already: only what stamps nothing is added */
        bool const stamps = ed.doc.pathing.stamp(d->id, ed.doc.pathing.user).foot;
        w3Footprint_t const *foot = stamps ? NULL : W3_PathTexture(Ed_PathTables(), d->id);
        uint32_t const turns = W3_FootTurns(d->angle);
        w3CellRect_t const at = foot ? W3_FootRect(w3e, foot, d->pos, turns) : (w3CellRect_t){ 0 };
        if (x < at.x || y < at.y || x >= at.x + at.w || y >= at.y + at.h) continue;
        if (W3_FootCell(foot, turns, x - at.x, y - at.y) & WC3_PATH_UNWALKABLE) cell |= W3_PATH_WALL;
    }
    return cell;
}

/* Whether pathing cell (x, y) is one of the ghost's, and then whether it is in the way. A cell off the map is none:
 * the pathing says nothing there, and the map's edge is not this check's to enforce. */
static bool Ed_GhostCell(edGhost_t const *g, int32_t x, int32_t y, bool *blocked) {
    wpmFile_t const *wpm = ed.doc.wpm;
    if (g->foot && !(W3_FootCell(g->foot, g->turns, x - g->at.x, y - g->at.y) & g->on)) return false;
    if (x < 0 || y < 0 || x >= (int32_t)wpm->width || y >= (int32_t)wpm->height) return false;
    uint8_t const cell = Ed_CellPathing(x, y);
    *blocked = g->all ? (cell & g->mask) == g->mask : cell & g->mask;
    return true;
}

static bool Ed_GhostBlocked(edGhost_t const *g) {
    bool blocked = false;
    for (int32_t y = g->at.y; y < g->at.y + g->at.h; y++)
        for (int32_t x = g->at.x; x < g->at.x + g->at.w; x++)
            if (Ed_GhostCell(g, x, y, &blocked) && blocked) return true;
    return false;
}

bool Ed_PlacingBlocked(void) {
    edGhost_t g;
    return Ed_Ghost(&g) && Ed_GhostBlocked(&g);
}

void Ed_GhostTint(renderEntity_t *ent) {
    if (Ed_PlacingBlocked() && !Ed_GhostForced()) ent->tint = ed_ghost_red, ent->tint_valid = true;
}

void Ed_DrawGhost(struct nk_command_buffer *out) {
    edGhost_t g;
    bool blocked;
    if (!Ed_Ghost(&g) || !Ed_GhostBlocked(&g)) return;
    float const *o = ed.doc.w3e->center;
    for (int32_t y = g.at.y; y < g.at.y + g.at.h; y++)
        for (int32_t x = g.at.x; x < g.at.x + g.at.w; x++) {
            float const rect[4] = { o[0] + x * W3_PATH_CELL, o[1] + y * W3_PATH_CELL, o[0] + (x + 1) * W3_PATH_CELL, o[1] + (y + 1) * W3_PATH_CELL };
            if (Ed_GhostCell(&g, x, y, &blocked)) Ed_GroundQuad(out, rect, ed_ghost_cells[blocked]);
        }
    if (Ed_GhostForced()) return;
    struct nk_user_font const *font = ed.nk->style.font;
    int const len = (int)strlen(ed_ghost_hint);
    float const w = font->width(font->userdata, font->height, ed_ghost_hint, len);
    struct nk_rect const box = nk_rect(ed.pointer.x + ED_GHOST_HINT, ed.pointer.y + ED_GHOST_HINT, w + 8, font->height + 4);
    nk_fill_rect(out, box, 0, nk_rgba(0, 0, 0, 170));
    nk_draw_text(out, nk_rect(box.x + 4, box.y + 2, w + 2, font->height), ed_ghost_hint, len, font, nk_rgba(0, 0, 0, 0), nk_rgb(255, 255, 255));
}
