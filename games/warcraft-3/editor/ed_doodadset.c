/*
 * ed_doodadset.c - what the Doodad palette opens on (docs/editor/doodad-palette.md). The category shown first is the
 * one UI\WorldEditData.txt's [WorldEditMisc] DefaultDoodadCategory names by its letter (retail: D, Trees/Destructibles)
 * instead of the first row of [DoodadCategories]. Over the category stands a drop-down of [TileSets], the open map's
 * tileset chosen: another row lists that tileset's doodads and destructables, which the map takes as any other.
 */
#include "ed_doodadset.h"
#include "ed_doodad.h"
#include "ed_escape.h"

/* The category the palette shows until another is chosen: the first of the categories ed_we.c has just read whose
 * letter is DefaultDoodadCategory's. A missing key or a letter no category has is logged and leaves the first one.
 * TODO: a letter both [DoodadCategories] and [DestructibleCategories] use is taken as the doodads'; retail's D is the
 * destructables' only, so World Editor 1.29.2's choice between them cannot be told. */
void Ed_DoodadDefault(stbIniCache_t const *data) {
    cstring_t const letter = Stb_IniCacheFind(data, "WorldEditMisc", "DefaultDoodadCategory");
    FOR_LOOP(i, letter && !letter[1] ? edd.num_cats : 0) {
        if (edd.cats[i].b.value != (uint8_t)letter[0]) continue;
        edd.cat = i;
        return;
    }
    fprintf(stderr, "editor: [WorldEditMisc] DefaultDoodadCategory %s names no category of the Doodad palette\n",
            letter ? letter : "(missing)");
}

/* The palette's height the tileset row takes, its spacing included. */
float Ed_DoodadSetHeight(void) { return (float)ed.button + ed.nk->style.window.spacing.y; }

/* The tileset row, width wide when dropped: [TileSets]' names in file order with the listed tileset's shown; a map
 * whose tileset the section lacks shows no name. Another row lists that tileset's objects (ed_doodad.c) and puts the
 * chosen object down. TODO: World Editor 1.29.2's palette is a dialog resource of its own, not in its data; the
 * row's place and order are not compared. */
void Ed_DoodadSetRow(float width) {
    struct nk_context *nk = ed.nk;
    struct nk_style_window const *s = &nk->style.window;
    float const lab = (float)ed.lay[LAY_LABEL].height;
    cstring_t name = "";
    FOR_LOOP(i, ed.num_tilesets) name = ed.tilesets[i].id == edd.tileset ? ed.tilesets[i].name : name;
    nk_layout_row_dynamic(nk, (float)ed.button, 1);
    if (!nk_combo_begin_label(nk, name, nk_vec2(width, ed.num_tilesets * (lab + s->spacing.y) + 2 * s->padding.y)))
        return;
    Ed_EscapePopup();
    nk_layout_row_dynamic(nk, lab, 1);
    FOR_LOOP(i, ed.num_tilesets)
        if (nk_combo_item_label(nk, ed.tilesets[i].name, NK_TEXT_LEFT) && ed.tilesets[i].id != edd.tileset)
            Ed_DoodadList(ed.tilesets[i].id);
    nk_combo_end(nk);
}
