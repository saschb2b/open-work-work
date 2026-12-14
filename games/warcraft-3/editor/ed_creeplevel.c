/*
 * ed_creeplevel.c - the Unit palette's creep levels (docs/editor/creep-levels.md). A melee map's camps are built from
 * creeps of a level (a camp's level is the sum of its creeps', ed_camps.c), but World Editor 1.29.2's palette shows
 * only icons, so finding a level 3 creep meant hovering each one. For Neutral Hostile and the Naga the palette now
 * puts each creep's UnitBalance.slk level on its icon and offers the items' level menu (WESTRING_ANYLEVEL,
 * WESTRING_LEVEL) in the row the item menus take, filtering the list to one level. Beyond World Editor: the editor's own.
 */
#include "ed_creeplevel.h"
#include "editor/edp.h"

#define ED_BADGE_PAD 2.0f    // pixels; between the badge's text and its edge, and between the badge and the icon's
#define ED_BADGE_BACK 200    // of 255; the badge's dark background over the icon, so the digits read on any art

/* The races whose units are creeps: Neutral Hostile and the Naga (The Frozen Throne's melee creeps). */
bool Ed_CreepRace(uint32_t race) { return race == RACE_HOSTILE || race == RACE_NAGA; }

/* A creep's level in the icon's bottom-right corner, white on dark; none for a level 0, an item or the start. */
void Ed_CreepBadge(edUnitObj_t const *o, struct nk_rect icon) {
    if (!Ed_CreepRace(o->race) || o->kind == W3_UK_ITEM || o->kind == W3_UK_START || !o->level) return;
    struct nk_command_buffer *out = nk_window_get_canvas(ed.nk);
    struct nk_user_font const *font = ed.nk->style.font;
    char text[12];
    int const len = snprintf(text, sizeof(text), "%u", o->level);
    float const w = font->width(font->userdata, font->height, text, len) + 2 * ED_BADGE_PAD, h = font->height;
    struct nk_rect const r = nk_rect(icon.x + icon.w - w - ED_BADGE_PAD, icon.y + icon.h - h - ED_BADGE_PAD, w, h);
    nk_fill_rect(out, r, EDP_RADIUS_SM, nk_rgba(0, 0, 0, ED_BADGE_BACK));
    nk_draw_text(out, nk_rect(r.x + ED_BADGE_PAD, r.y, w, h), text, len, font, nk_rgba(0, 0, 0, 0), nk_rgb(255, 255, 255));
}
