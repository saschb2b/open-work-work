/*
 * ed_height.c - a placed object's height (docs/editor/doodad-height.md). war3map.doo and war3mapUnits.doo keep a z
 * with every placement: a new one stands on the ground, a floating doodad on the water (w3_placing.c), and the maps'
 * makers raised 29,390 doodads off it, which their records mark with the z flag (W3_PLACE_FIXED_Z). Ctrl+Page Up and
 * Ctrl+Page Down are World Editor's keys for that; here a moved object also keeps its height over the ground, which
 * World Editor 1.29.2 reset (1.31 kept it).
 * TODO: the step is World Editor 1.29.2's code, not its data; measure it there (raise once, save, compare z).
 */
#include "ed_height.h"
#include "ed_doodad.h"

#define ED_HEIGHT_STEP 8.0f // world units; a key press raises or lowers by this: a sixteenth of a cliff layer (128)

/* The edit a held key grows: its place in the history and the doodad it raised. A repeat of the key that finds the
 * last edit to be this one changes the doodad again without a new edit, so holding the key is one Undo. */
static struct {
    uint32_t done;
    int32_t index;
} ed_raise = { 0, -1 };

/* Where a new placement of the record's type would stand at pos: a unit on the ground, a doodad as its table says. An
 * id no table lists stands on the ground. Both records begin with the id. */
static float Ed_RestZ(edLayer_t layer, uint32_t index, float const pos[2]) {
    w3Site_t site;
    uint32_t const id = *(uint32_t const *)(Ed_List(layer)->recs + index * ed_places[layer].size);
    bool const doodad = layer == LAYER_DOODADS && Ed_DoodadSite(id, &site);
    return doodad ? W3_SiteZ(&site, pos) : W3_GroundZ(ed.doc.w3e, NULL, pos);
}

/* Only a doodad whose z the maker set (the flag) keeps its height: a unit stands on the ground in the game whatever
 * its record says, and a doodad without the flag that is off the ground had the ground changed under it. */
float Ed_MovedZ(edLayer_t layer, uint32_t index, float const from[3], float const to[2]) {
    float const rest = Ed_RestZ(layer, index, to);
    if (layer != LAYER_DOODADS) return rest;
    bool const set = ((dooDoodad_t const *)Ed_List(layer)->recs)[index].flags & W3_PLACE_FIXED_Z;
    return set ? rest + from[2] - Ed_RestZ(layer, index, from) : rest;
}

/* The selected doodad a step up or down, with war3map.doo's z flag, as one edit (a record swapped, as a properties
 * dialog's OK); a repeat of the held key joins the edit the press made. */
static void Ed_Raise(float step, bool repeat) {
    uint32_t const index = (uint32_t)ed.sel.index;
    dooDoodad_t *d = &((dooDoodad_t *)Ed_List(LAYER_DOODADS)->recs)[index], rec;
    edCmd_t const *last = Ed_UndoCmd();
    if (repeat && last && last->kind == CMD_MODIFY && ed_raise.done == ed.doc.done && ed_raise.index == ed.sel.index) {
        d->pos[2] += step;
        return;
    }
    if (!W3_CopyRecord(W3F_DOO, ed.doc.place[LAYER_DOODADS], d, &rec))
        return (void)Ed_Fail(S_ERROR_SYSTEM, ed.doc.path, "the record does not copy");
    rec.pos[2] += step, rec.flags |= W3_PLACE_FIXED_Z;
    Ed_Modify(LAYER_DOODADS, index, &rec);
    ed_raise.done = ed.doc.done, ed_raise.index = ed.sel.index;
}

bool Ed_HeightShortcut(SDL_Event const *e) {
    SDL_Keycode const key = e->key.keysym.sym;
    if (!(e->key.keysym.mod & KMOD_CTRL) || (key != SDLK_PAGEUP && key != SDLK_PAGEDOWN)) return false;
    if (ed.doc.open && ed.sel.layer == LAYER_DOODADS && ed.sel.index >= 0)
        Ed_Raise(key == SDLK_PAGEUP ? ED_HEIGHT_STEP : -ED_HEIGHT_STEP, e->key.repeat);
    return true;
}
