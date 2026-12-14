/*
 * ed_tileset.c - the map's tile lists (docs/editor/tileset.md). Advanced > Modify Tileset changes war3map.w3e's
 * base tileset, its ground tiles and its cliff types, and war3map.w3i's tileset letter; Replace Tiles and Replace Cliff
 * Type move the vertices on one of the map's tiles or cliff types to another. Each is one edit (ed_terrain.c's
 * Ed_TerrainPush) that rebuilds the pathing where it changed, and the renderer draws the terrain again with the new
 * lists. UI\WorldEditLayout.txt's [TilesetDialog], [ReplaceTilesDialog] and [ReplaceCliffTypeDialog] place the dialogs,
 * UI\WorldEditStrings.txt gives their texts and UI\WorldEditData.txt's [TileSets] the base tilesets.
 */
#include "ed_doodad.h"
#include "ed_escape.h"
#include "ed_props.h"
#include "ed_newmap.h"

#define ED_COMBO_ROWS 12 // rows an open drop-down shows before it scrolls
#define ED_COMBO_PAD 8.0f // pixels; an open drop-down's room above and below its rows
#define ED_COMBO_TEXT_PAD 16.0f // pixels; a drop-down's room beside its text and its arrow (as wide as the menu is
                                // high): Nuklear's combo padding at both ends, so the text is not cut
#define ED_RED_LINE 2.0f // pixels; the outline of a cliff tile's button
#define ED_COUNT_TEXT 12 // bytes; a count as Modify Tileset shows it, in decimal

/* WESTRING_MODTEX_CLIFFNOTE: "Cliff tiles (red) may not be added, removed, or replaced". World Editor's code colours
 * them; its data has no colour for it. */
static struct nk_color const ed_cliff_red = { 255, 0, 0, 255 };

/* Modify Tileset while it is up: the lists OK makes one edit of and Cancel drops, where each of the map's tiles and
 * cliff types goes in them, and the dialog's choices. */
static struct {
    edWork_t w;
    bool custom;              /* Use custom tileset: Shift, Remove and the additional textures work */
    uint8_t tiles[W3_MAX_GROUNDS];  /* the map's ground tile i becomes w.grounds[tiles[i]] */
    uint8_t cliffs[W3_MAX_GROUNDS]; /* the map's cliff type i becomes w.cliffs[cliffs[i]] */
    uint32_t base, extra;     /* the chosen tile of the base palette and of the additional textures */
    uint32_t extra_set;       /* the [TileSets] row the additional textures come from */
    bool asking;              /* WESTRING_WARNING_REVERTINGTILESET is up */
} ed_ts;

/* Replace Tiles and Replace Cliff Type while one is up: indices into the map's list. */
typedef struct {
    uint32_t old, to;
    bool swap;
} edReplace_t;

static edReplace_t ed_rep;

/* Replace Tiles and Replace Cliff Type are one dialog with their own parts (the dialog's, then old label, old menu, new
 * label, new menu and swap, in edPart_t's order), texts (title, then old, new and swap) and list. */
static struct {
    edPart_t dlg;
    edString_t title;
    edPalSection_t pal; /* the map's list, as the terrain palette names it */
    edCmdKind_t kind;
} const ed_replace[2] = {
    { PART_RT_DLG, S_REPLACE_TILES, PAL_TEXTURE, CMD_REPLACE_TILES },
    { PART_RC_DLG, S_REPLACE_CLIFFTYPE, PAL_CLIFFTYPE, CMD_REPLACE_CLIFFS },
};
_Static_assert(PART_RT_SWAP == PART_RT_DLG + 5 && PART_RC_SWAP == PART_RC_DLG + 5, "a replace dialog's six parts");
_Static_assert(S_REPLACE_TILES_SWAP == S_REPLACE_TILES + 3 && S_REPLACE_CLIFFTYPE_SWAP == S_REPLACE_CLIFFTYPE + 3,
               "a replace dialog's four texts");

/* One of the dialog's palettes: part pal's buttons (each as large as part buttons) below its title (part title's
 * height), as many to a line as fit, for the tiles ids; chosen is overlaid. */
typedef struct {
    edPart_t pal, buttons, title;
    uint32_t const *ids;
    uint32_t count, chosen;
} edTilePal_t;

static int32_t Ed_Find(uint32_t const *ids, uint32_t count, uint32_t id) {
    FOR_LOOP(i, count) if (ids[i] == id) return (int32_t)i;
    return -1;
}

/* A ground tile as TerrainArt\Terrain.slk names and draws it; NULL when the table lacks it. */
static edButton_t *Ed_FindTile(uint32_t id) {
    FOR_EACH_ARRAY(edButton_t, t, ed.tiles) if (t->value == id) return t;
    return NULL;
}

/* A tile's palette button, its texture loaded the first time a dialog shows it; NULL when the table lacks it. */
edButton_t *Ed_TileButton(uint32_t id) {
    edButton_t *row = Ed_FindTile(id);
    if (row && !row->gl && row->icon[0]) {
        texture_t *tex = ed.re->LoadTexture(row->icon);
        row->gl = ed.re->GetTextureGLName(tex), row->atlas = ed.re->GetTextureSize(tex);
    }
    return row;
}

static edButton_t const *Ed_FindCliff(uint32_t id) {
    FOR_EACH_ARRAY(edButton_t, c, ed.cliffs) if (c->value == id) return c;
    return NULL;
}

/* A cliff tile: the ground tile a cliff type of TerrainArt\CliffTypes.slk lays, which Modify Tileset neither adds,
 * removes nor replaces. */
static bool Ed_CliffTile(uint32_t id) {
    FOR_EACH_ARRAY(edButton_t, c, ed.cliffs) if (c->ground == id) return true;
    return false;
}

/* A base tileset's own lists, as every 1.29.2 map without a custom tileset has them (maptool -tileset): the
 * Terrain.slk tiles whose id begins with its letter and the CliffTypes.slk cliff types whose id's second letter it
 * is, in the tables' order. */
void Ed_Standard(uint8_t tileset, edWork_t *w) {
    *w = (edWork_t){ .tileset = tileset };
    FOR_EACH_ARRAY(edButton_t, t, ed.tiles)
        if (W3_InTileset(t->value, tileset, W3_TILESET_TILE) && w->num_grounds < W3_MAX_GROUNDS)
            w->grounds[w->num_grounds++] = t->value;
    FOR_EACH_ARRAY(edButton_t, c, ed.cliffs)
        if (W3_InTileset(c->value, tileset, W3_TILESET_CLIFF) && w->num_cliffs < W3_MAX_GROUNDS)
            w->cliffs[w->num_cliffs++] = c->value;
}

static bool Ed_SameWork(edWork_t const *a, edWork_t const *b) {
    return a->tileset == b->tileset && a->num_grounds == b->num_grounds && a->num_cliffs == b->num_cliffs &&
           !memcmp(a->grounds, b->grounds, a->num_grounds * 4) && !memcmp(a->cliffs, b->cliffs, a->num_cliffs * 4);
}

/* The tile standing for id in tileset: id itself when it is one of that tileset's, else its Terrain.slk convertTo
 * counterpart there; 0 when it has none. */
static uint32_t Ed_Convert(uint32_t id, uint8_t tileset) {
    edButton_t const *t = Ed_FindTile(id);
    if (W3_InTileset(id, tileset, W3_TILESET_TILE)) return id;
    FOR_LOOP(i, t ? ED_CONVERTS : 0)
        if (t->convert[i] && W3_InTileset(t->convert[i], tileset, W3_TILESET_TILE)) return t->convert[i];
    return 0;
}

/* The working lists become tileset's own (a new base tileset, or Use custom tileset turned off): each tile the map's
 * vertices stand on goes to its counterpart there, each cliff type to the one whose ground tile is its ground tile's
 * counterpart; one with none goes to the list's first (logged). A tileset whose lists the tables lack is refused.
 * TODO: World Editor 1.29.2 is not compared for what a new base tileset does to a custom tileset's own tiles (here the
 * lists become the new tileset's) and to a tile with no counterpart (here the first). */
static void Ed_Rebase(uint8_t tileset) {
    edWork_t const was = ed_ts.w;
    edWork_t to;
    Ed_Standard(tileset, &to);
    if (!to.num_grounds || !to.num_cliffs) {
        fprintf(stderr, "editor: the tables give tileset %c no ground tiles or no cliff types; it is not taken\n",
                tileset);
        return;
    }
    ed_ts.w = to, ed_ts.base = 0;
    FOR_LOOP(k, MIN(ARRAY_COUNT(ed.doc.w3e->grounds), W3_MAX_GROUNDS)) {
        uint32_t const id = was.grounds[ed_ts.tiles[k]];
        int32_t const at = Ed_Find(to.grounds, to.num_grounds, Ed_Convert(id, tileset));
        if (at < 0) fprintf(stderr, "editor: %.4s has no counterpart in tileset %c; its vertices take %.4s\n",
                            (char const *)&id, tileset, (char const *)&to.grounds[0]);
        ed_ts.tiles[k] = (uint8_t)MAX(at, 0);
    }
    FOR_LOOP(k, MIN(ARRAY_COUNT(ed.doc.w3e->cliffs), W3_MAX_GROUNDS)) {
        edButton_t const *old = Ed_FindCliff(was.cliffs[ed_ts.cliffs[k]]);
        uint32_t const ground = old ? Ed_Convert(old->ground, tileset) : 0;
        int32_t at = -1;
        FOR_LOOP(i, to.num_cliffs) {
            edButton_t const *c = Ed_FindCliff(to.cliffs[i]);
            if (at < 0 && ground && c && c->ground == ground) at = (int32_t)i;
        }
        if (at < 0)
            fprintf(stderr, "editor: cliff type %.4s has no counterpart in tileset %c; its vertices take %.4s\n",
                    (char const *)&was.cliffs[ed_ts.cliffs[k]], tileset, (char const *)&to.cliffs[0]);
        ed_ts.cliffs[k] = (uint8_t)MAX(at, 0);
    }
}

/* Shift Left (-1) and Shift Right (+1): the chosen tile trades places with its neighbour; the vertices keep their
 * tiles. */
static void Ed_Shift(int32_t by) {
    uint32_t const a = ed_ts.base, b = (uint32_t)((int32_t)a + by), id = ed_ts.w.grounds[a];
    ed_ts.w.grounds[a] = ed_ts.w.grounds[b], ed_ts.w.grounds[b] = id, ed_ts.base = b;
    FOR_LOOP(k, W3_MAX_GROUNDS) ed_ts.tiles[k] = ed_ts.tiles[k] == a ? (uint8_t)b : ed_ts.tiles[k] == b ? (uint8_t)a
                                                                                                   : ed_ts.tiles[k];
}

/* A tile the additional textures offer: a Terrain.slk tile of a [TileSets] row, the base palette Ed_Standard lists. */
static bool Ed_Offered(uint32_t id) {
    FOR_LOOP(i, ed.num_tilesets)
        if (W3_InTileset(id, ed.tilesets[i].id, W3_TILESET_TILE)) return Ed_FindTile(id) != NULL;
    return false;
}

/* Why Add Tile (add) or Remove Tile (!add) would not take id, as the dialog greys the button for it; NULL when it
 * would. Add takes a tile the additional textures offer, never a cliff tile, one the list has or a seventeenth; Remove
 * one the list has, never a cliff tile or the last. The dialog and ed_tileset (Ed_TilesetTile) ask the same. */
static cstring_t Ed_CannotTile(uint32_t id, bool add) {
    bool const listed = Ed_Find(ed_ts.w.grounds, ed_ts.w.num_grounds, id) >= 0;
    if (add && !Ed_Offered(id)) return "is no tile of TerrainArt\\Terrain.slk that a [TileSets] tileset offers";
    if (!add && !listed) return "is not one of the map's ground tiles";
    if (Ed_CliffTile(id)) return "is a cliff tile, which Modify Tileset neither adds nor removes";
    if (add && listed) return "is one of the map's ground tiles already";
    if (add && ed_ts.w.num_grounds >= ED_MAX_TILES) return "does not fit: the map has no texture space left";
    if (!add && ed_ts.w.num_grounds < 2) return "is the map's last ground tile";
    return NULL;
}

/* Add Tile: id at the list's end, chosen. */
static void Ed_AddTile(uint32_t id) { ed_ts.w.grounds[ed_ts.w.num_grounds] = id, ed_ts.base = ed_ts.w.num_grounds++; }

/* Remove Tile: the chosen tile leaves the list, and the vertices on it take the list's first tile.
 * TODO: World Editor 1.29.2 is not compared for the tile a removed tile's vertices take. */
static void Ed_RemoveTile(void) {
    uint32_t const j = ed_ts.base;
    memmove(&ed_ts.w.grounds[j], &ed_ts.w.grounds[j + 1], (ed_ts.w.num_grounds - j - 1) * 4), ed_ts.w.num_grounds--;
    FOR_LOOP(k, W3_MAX_GROUNDS) ed_ts.tiles[k] = ed_ts.tiles[k] == j ? 0 : ed_ts.tiles[k] - (ed_ts.tiles[k] > j);
    ed_ts.base = MIN(j, ed_ts.w.num_grounds - 1);
}

/* The tileset as war3map.w3e has it, its lists the file's own (not copied). */
static edTileset_t Ed_MapTileset(void) {
    w3eFile_t const *w3e = ed.doc.w3e;
    edTileset_t set = { .tileset = w3e->tileset, .custom = w3e->custom, .grounds = w3e->grounds,
                        .cliffs = w3e->cliffs };
    ARRAY_COUNT(set.grounds) = ARRAY_COUNT(w3e->grounds), ARRAY_COUNT(set.cliffs) = ARRAY_COUNT(w3e->cliffs);
    return set;
}

/* A copy of in whose lists out owns; false, nothing held, when there is no memory for them. */
bool Ed_CopyTileset(edTileset_t *out, edTileset_t const *in) {
    size_t const g = ARRAY_COUNT(in->grounds) * 4, c = ARRAY_COUNT(in->cliffs) * 4;
    *out = *in, out->grounds = malloc(MAX(g, 1)), out->cliffs = malloc(MAX(c, 1));
    if (!out->grounds || !out->cliffs) return Ed_FreeTileset(out), false;
    if (g) memcpy(out->grounds, in->grounds, g);
    if (c) memcpy(out->cliffs, in->cliffs, c);
    return true;
}

void Ed_FreeTileset(edTileset_t *set) {
    free(set->grounds), free(set->cliffs);
    set->grounds = NULL, set->cliffs = NULL, ARRAY_COUNT(set->grounds) = 0, ARRAY_COUNT(set->cliffs) = 0;
}

/* The map's tileset becomes set: war3map.w3e's header and war3map.w3i's tileset letter, as all 187 1.29.2 maps have
 * the two alike. The pathing takes the new tiles' flags and water, Apply Texture and Cliff Type show the new lists and
 * the Doodad palette the new tileset's objects. Without memory for the lists nothing changes (logged, false); a map
 * that keeps war3map.w3i as read keeps its letter there (logged). */
bool Ed_SetTileset(edTileset_t const *set) {
    w3eFile_t *w3e = ed.doc.w3e;
    edTileset_t copy;
    if (!Ed_CopyTileset(&copy, set)) {
        Ed_Fail(S_ERROR_SYSTEM, ed.doc.path, "out of memory for the tile lists; the map keeps its tileset");
        return false;
    }
    free(w3e->grounds), free(w3e->cliffs);
    w3e->grounds = copy.grounds, w3e->cliffs = copy.cliffs, w3e->tileset = set->tileset, w3e->custom = set->custom;
    ARRAY_COUNT(w3e->grounds) = ARRAY_COUNT(set->grounds), ARRAY_COUNT(w3e->cliffs) = ARRAY_COUNT(set->cliffs);
    if (ed.doc.w3i) ed.doc.w3i->ground = set->tileset;
    else fprintf(stderr, "editor: %s keeps war3map.w3i as read; its tileset letter stays\n", ed.doc.path);
    Ed_PathTiles();
    Ed_PaletteOpen(), Ed_DoodadOpen();
    return true;
}

/* OK: the working lists as one edit. Each vertex takes the tile and cliff type its own became, the map takes the
 * lists, and the edit rebuilds the whole map's pathing (a tile's flags, the water's height may have changed). The same
 * lists with every tile and cliff type where it was are no edit. False when there was no memory for it (the map as it
 * was, ed.status says so). */
static bool Ed_TilesetOK(void) {
    w3eFile_t const *w3e = ed.doc.w3e;
    edTileset_t const now = Ed_MapTileset();
    edTileset_t to = { .tileset = ed_ts.w.tileset, .custom = ed_ts.custom, .grounds = ed_ts.w.grounds,
                       .cliffs = ed_ts.w.cliffs };
    ARRAY_COUNT(to.grounds) = ed_ts.w.num_grounds, ARRAY_COUNT(to.cliffs) = ed_ts.w.num_cliffs;
    uint32_t const grounds = MIN(ARRAY_COUNT(now.grounds), W3_MAX_GROUNDS);
    uint32_t const cliffs = MIN(ARRAY_COUNT(now.cliffs), ED_MAX_CLIFFS);
    bool same = now.tileset == to.tileset && now.custom == to.custom &&
                      ARRAY_COUNT(now.grounds) == ARRAY_COUNT(to.grounds) &&
                      ARRAY_COUNT(now.cliffs) == ARRAY_COUNT(to.cliffs) &&
                      !memcmp(now.grounds, to.grounds, ARRAY_COUNT(to.grounds) * 4) &&
                      !memcmp(now.cliffs, to.cliffs, ARRAY_COUNT(to.cliffs) * 4);
    FOR_LOOP(k, grounds) same &= ed_ts.tiles[k] == k;
    FOR_LOOP(k, cliffs) same &= ed_ts.cliffs[k] == k;
    if (same) return true;
    edTileset_t *sets = calloc(2, sizeof(*sets));
    uint8_t *before = malloc(Ed_VertBytes());
    if (!sets || !before || !Ed_CopyTileset(&sets[0], &now) || !Ed_CopyTileset(&sets[1], &to)) {
        if (sets) Ed_FreeTileset(&sets[0]), Ed_FreeTileset(&sets[1]);
        free(sets), free(before);
        Ed_Fail(S_ERROR_SYSTEM, ed.doc.path, "out of memory for the tileset's undo; the map keeps its tileset");
        return false;
    }
    memcpy(before, Ed_Verts(), Ed_VertBytes());
    FOR_LOOP(y, w3e->height) FOR_LOOP(x, w3e->width) {
        war3mapVertex_t const v = Ed_Vertex(x, y);
        if (v.ground < grounds) Ed_SetTile(x, y, ed_ts.tiles[v.ground]);
        if (v.cliff < cliffs) Ed_SetCliffType(x, y, ed_ts.cliffs[v.cliff]);
    }
    if (!Ed_SetTileset(&sets[1])) {
        memcpy(Ed_Verts(), before, Ed_VertBytes());
        Ed_FreeTileset(&sets[0]), Ed_FreeTileset(&sets[1]), free(sets), free(before);
        return false;
    }
    edCmd_t cmd = { .kind = CMD_TILESET, .rec.terrain.sets = sets,
                    .path = { .at = { W3_VertexCells(0, 0, w3e->width, w3e->height) }, .count = 1 } };
    Ed_TerrainPush(&cmd, before);
    Ed_Redraw();
    return true;
}

/* A part of a dialog, in pixels from its client area's top left. */
static struct nk_rect Ed_Rect(edPart_t p) {
    edRect_t const *r = &ed.parts[p];
    return nk_rect((float)r->x, (float)r->y, (float)r->w, (float)r->h);
}

static void Ed_PutRect(struct nk_rect r) { Ed_Put(r.x, r.y, r.w, r.h); }

/* A checkbox at part p, which WorldEditLayout.txt places without a size: as wide as its text and box, a label high. */
static void Ed_Check(edPart_t p, edString_t text, bool *on) {
    struct nk_rect r = Ed_Rect(p);
    r.w = r.w ? r.w : Ed_TextWidth(Ed_Text(text)) + ED_CHECK_W, r.h = r.h ? r.h : (float)ed.lay[LAY_LABEL].height;
    Ed_PutRect(r);
    nk_checkbox_label(ed.nk, Ed_Text(text), on);
}

static void Ed_Label(edPart_t p, cstring_t text) {
    Ed_PutRect(Ed_Rect(p));
    nk_label(ed.nk, text, NK_TEXT_LEFT);
}

/* A group box's frame at part p, in the window's border colour. */
static void Ed_Border(edPart_t p) {
    struct nk_rect const r = nk_layout_space_rect_to_screen(ed.nk, Ed_Rect(p));
    nk_stroke_rect(nk_window_get_canvas(ed.nk), r, 0, 1, ed.nk->style.window.border_color);
}

/* A push button at part p, greyed while it cannot be used; true when it was pressed. */
static bool Ed_PartButton(edPart_t p, edString_t text, bool can) {
    Ed_PutRect(Ed_Rect(p));
    if (!can) Ed_Grey(true);
    bool const hit = nk_button_label(ed.nk, Ed_Text(text));
    if (!can) Ed_Grey(false);
    return hit && can;
}

float Ed_ComboWidth(float w, float h, cstring_t const *names, uint32_t count) {
    FOR_LOOP(i, count) w = MAX(w, Ed_TextWidth(names[i]) + h + ED_COMBO_TEXT_PAD);
    return w;
}

/* A drop-down at r showing names[chosen], the names while it is open; the one picked, else -1. Map Properties' menus
 * are drop-downs too (ed_props.c). */
int32_t Ed_Combo(struct nk_rect r, cstring_t const *names, uint32_t count, uint32_t chosen) {
    struct nk_vec2 const size = nk_vec2(r.w, MIN(count, ED_COMBO_ROWS) * r.h + 2 * ED_COMBO_PAD);
    int32_t hit = -1;
    Ed_PutRect(r);
    if (!nk_combo_begin_label(ed.nk, chosen < count ? names[chosen] : "", size)) return -1;
    Ed_EscapePopup();
    nk_layout_row_dynamic(ed.nk, r.h, 1);
    FOR_LOOP(i, count) if (nk_combo_item_label(ed.nk, names[i], NK_TEXT_LEFT)) hit = (int32_t)i;
    nk_combo_end(ed.nk);
    return hit;
}

/* The title above a palette: at the palette's top left, its title part's size. */
static struct nk_rect Ed_PalTitle(edPart_t pal, edPart_t title) {
    struct nk_rect const p = Ed_Rect(pal), t = Ed_Rect(title);
    return nk_rect(p.x, p.y, t.w, t.h);
}

/* One of the dialog's palettes, a tile's upper-left cell on each button (its texture loaded the first time a dialog
 * shows it), the chosen one overlaid and cliff tiles outlined red. The one clicked, else -1.
 * TODO: World Editor 1.29.2's palettes are not compared; the title's part is read as standing above the buttons. */
static int32_t Ed_TilePal(edTilePal_t const *tp) {
    struct nk_rect const r = Ed_Rect(tp->pal), b = Ed_Rect(tp->buttons), t = Ed_Rect(tp->title);
    uint32_t const per = b.w > 0 ? MAX(1, (uint32_t)(r.w / b.w)) : 1;
    int32_t hit = -1;
    FOR_LOOP(i, tp->count) {
        edButton_t *row = Ed_TileButton(tp->ids[i]), none = { 0 };
        if (!row) snprintf(none.text, sizeof(none.text), "%.4s", (char const *)&tp->ids[i]), row = &none;
        Ed_Put(r.x + (float)(i % per) * b.w, r.y + t.h + (float)(i / per) * b.h, b.w, b.h);
        struct nk_rect const at = nk_widget_bounds(ed.nk);
        if (Ed_PalButton(row, i == tp->chosen)) hit = (int32_t)i;
        if (Ed_CliffTile(tp->ids[i])) nk_stroke_rect(nk_window_get_canvas(ed.nk), at, 0, ED_RED_LINE, ed_cliff_red);
    }
    return hit;
}

static cstring_t Ed_TileName(uint32_t id) {
    edButton_t const *t = Ed_FindTile(id);
    return t ? t->text : "";
}

static uint32_t Ed_TilesetRow(uint8_t id) {
    FOR_LOOP(i, ed.num_tilesets) if (ed.tilesets[i].id == id) return i;
    return 0;
}

/* Additional Textures, with Use custom tileset on: the tiles of the tileset its menu (the palette's title) chose; Add
 * Tile puts the chosen one at the list's end, Replace Tile in the chosen base tile's place, whose vertices then stand
 * on it. Neither takes a cliff tile, a tile the list has, or (Add) a seventeenth tile.
 * TODO: World Editor 1.29.2 is not compared for whether the additional palette lists a tileset's tiles or all, and
 * how it counts the texture space (here one tile, one of 16). */
static void Ed_ExtraTextures(cstring_t const *names) {
    edWork_t list;
    Ed_Border(PART_TS_EXTRA_BORDER);
    Ed_Label(PART_TS_EXTRA_LABEL, Ed_Text(S_MODTEX_ADDITIONALTEX));
    int32_t const set = Ed_Combo(Ed_PalTitle(PART_TS_EXTRA_PAL, PART_TS_EXTRA_TITLE), names, ed.num_tilesets,
                                 ed_ts.extra_set);
    if (set >= 0) ed_ts.extra_set = (uint32_t)set, ed_ts.extra = 0;
    Ed_Standard(ed_ts.extra_set < ed.num_tilesets ? ed.tilesets[ed_ts.extra_set].id : 0, &list);
    int32_t const hit = Ed_TilePal(&(edTilePal_t){ PART_TS_EXTRA_PAL, PART_TS_EXTRA_BUTTONS, PART_TS_EXTRA_TITLE,
                                                   list.grounds, list.num_grounds, ed_ts.extra });
    if (hit >= 0) ed_ts.extra = (uint32_t)hit;
    uint32_t const id = ed_ts.extra < list.num_grounds ? list.grounds[ed_ts.extra] : 0;
    bool const fresh = id && !Ed_CliffTile(id) && Ed_Find(ed_ts.w.grounds, ed_ts.w.num_grounds, id) < 0;
    if (Ed_PartButton(PART_TS_ADD, S_MODTEX_ADDTILE, !Ed_CannotTile(id, true))) Ed_AddTile(id);
    if (Ed_PartButton(PART_TS_REPLACE, S_MODTEX_REPLACETILE, fresh && !Ed_CliffTile(ed_ts.w.grounds[ed_ts.base])))
        ed_ts.w.grounds[ed_ts.base] = id;
}

/* Modify Tileset, as large as [TilesetDialog]'s Dlg_Size with Use custom tileset on and DlgNoExtra_Size without the
 * additional textures: the base tileset's menu, its tiles with Shift Left, Shift Right and Remove Tile (custom only;
 * never a cliff tile or the last tile), the texture space used and left, the cliff note; OK makes the lists one edit.
 * TODO: World Editor 1.29.2 is not compared for which buttons it greys when; here what the cliff note and the 16 tiles
 * forbid. */
static void Ed_TilesetDialog(void) {
    struct nk_context *nk = ed.nk;
    edRect_t const *dlg = &ed.parts[ed_ts.custom ? PART_TS_DLG : PART_TS_DLG_NOEXTRA];
    float const w = (float)dlg->w, h = (float)dlg->h;
    uint32_t const n = ed_ts.w.num_grounds;
    cstring_t names[ED_MAX_TILESETS];
    char title[ED_MAX_STRING], used[ED_COUNT_TEXT], left[ED_COUNT_TEXT];
    FOR_LOOP(i, ed.num_tilesets) names[i] = ed.tilesets[i].name;
    snprintf(used, sizeof(used), "%u", n), snprintf(left, sizeof(left), "%u", ED_MAX_TILES - MIN(n, ED_MAX_TILES));
    bool const shown = Ed_DialogBegin("tileset", Ed_Title(S_MODIFYTEXTURES, title, sizeof(title)), w, h);
    if (shown) {
        bool custom = ed_ts.custom;
        Ed_Border(PART_TS_BASE_BORDER);
        Ed_Label(PART_TS_BASE_LABEL, Ed_Text(S_MODTEX_BASETILESET));
        int32_t const set = Ed_Combo(Ed_Rect(PART_TS_BASE_MENU), names, ed.num_tilesets,
                                     Ed_TilesetRow(ed_ts.w.tileset));
        Ed_Check(PART_TS_USE_CUSTOM, S_MODTEX_USECUSTOM, &custom);
        Ed_PutRect(Ed_PalTitle(PART_TS_BASE_PAL, PART_TS_BASE_TITLE));
        nk_label(nk, Ed_TileName(ed_ts.w.grounds[ed_ts.base]), NK_TEXT_LEFT);
        int32_t const hit = Ed_TilePal(&(edTilePal_t){ PART_TS_BASE_PAL, PART_TS_BASE_BUTTONS, PART_TS_BASE_TITLE,
                                                       ed_ts.w.grounds, n, ed_ts.base });
        bool const shl = Ed_PartButton(PART_TS_SHIFT_LEFT, S_MODTEX_SHIFTLEFT, ed_ts.custom && ed_ts.base > 0);
        bool const shr = Ed_PartButton(PART_TS_SHIFT_RIGHT, S_MODTEX_SHIFTRIGHT, ed_ts.custom && ed_ts.base + 1 < n);
        bool const rm = Ed_PartButton(PART_TS_REMOVE, S_MODTEX_REMOVETILE,
                                      ed_ts.custom && !Ed_CannotTile(ed_ts.w.grounds[ed_ts.base], false));
        Ed_Label(PART_TS_USED_LABEL, Ed_Text(S_MODTEX_SPACEUSED)), Ed_Label(PART_TS_USED_TEXT, used);
        Ed_Label(PART_TS_LEFT_LABEL, Ed_Text(S_MODTEX_SPACELEFT)), Ed_Label(PART_TS_LEFT_TEXT, left);
        Ed_PutRect(Ed_Rect(PART_TS_CLIFF_NOTE));
        nk_label_wrap(nk, Ed_Text(S_MODTEX_CLIFFNOTE));
        if (ed_ts.custom) Ed_ExtraTextures(names);
        int const ok = Ed_Buttons(w, h, (edString_t[]){ S_OK, S_CANCEL }, 2);
        if (hit >= 0) ed_ts.base = (uint32_t)hit;
        if (shl || shr) Ed_Shift(shl ? -1 : 1);
        if (rm) Ed_RemoveTile();
        if (set >= 0 && ed.tilesets[set].id != ed_ts.w.tileset) Ed_Rebase(ed.tilesets[set].id);
        if (custom && !ed_ts.custom) ed_ts.custom = true;
        else if (!custom && ed_ts.custom) {
            edWork_t own;
            Ed_Standard(ed_ts.w.tileset, &own);
            if (Ed_SameWork(&own, &ed_ts.w)) ed_ts.custom = false;
            else ed_ts.asking = true;
        }
        if (ok == 0) Ed_TilesetOK();
        if (ok >= 0) ed.dialog = DLG_NONE;
    }
    Ed_DialogEnd(shown);
}

/* WESTRING_WARNING_REVERTINGTILESET, World Editor's question before Use custom tileset goes off with lists not the
 * base tileset's own: Yes reverts them (Ed_Rebase), No keeps the custom tileset. As wide as [StringDialog], or as its
 * message needs. */
static void Ed_RevertQuestion(void) {
    edLayout_t const *s = &ed.lay[LAY_STRING];
    cstring_t const msg = Ed_Text(S_WARNING_REVERTINGTILESET);
    float const w = MAX((float)s->dlg[0], Ed_TextWidth(msg) + 2 * (float)s->msg_pos[0]);
    bool const shown = Ed_DialogBegin("revert", Ed_Text(S_APPNAME), w, (float)s->dlg[1]);
    if (shown) {
        Ed_Put((float)s->msg_pos[0], (float)s->msg_pos[1], w - 2 * (float)s->msg_pos[0], (float)s->msg_size[1]);
        nk_label(ed.nk, msg, NK_TEXT_LEFT);
        int const hit = Ed_Buttons(w, (float)s->dlg[1], (edString_t[]){ S_YES, S_NO }, 2);
        if (hit == 0) Ed_Rebase(ed_ts.w.tileset), ed_ts.custom = false;
        if (hit >= 0) ed_ts.asking = false;
    }
    Ed_DialogEnd(shown);
}

/* OK in Replace Tiles or Replace Cliff Type: every vertex on the old tile (cliff type) takes the new one, and with Swap
 * every one on the new takes the old; one edit, unless no vertex changed.
 * TODO: World Editor 1.29.2 is not compared for whether a replaced tile keeps its vertices' variations (here it does)
 * and whether Replace Cliff Type also repaints the ground under the cliffs (here it does not). */
static void Ed_Replace(edCmdKind_t kind) {
    w3eFile_t const *w3e = ed.doc.w3e;
    uint8_t *before = malloc(Ed_VertBytes());
    if (!before) {
        Ed_Fail(S_ERROR_SYSTEM, ed.doc.path, "out of memory for the replacement's undo");
        return;
    }
    memcpy(before, Ed_Verts(), Ed_VertBytes());
    FOR_LOOP(y, w3e->height) FOR_LOOP(x, w3e->width) {
        war3mapVertex_t const v = Ed_Vertex(x, y);
        uint32_t const at = kind == CMD_REPLACE_TILES ? v.ground : v.cliff;
        uint32_t const to = at == ed_rep.old ? ed_rep.to : ed_rep.swap && at == ed_rep.to ? ed_rep.old : at;
        if (to != at && kind == CMD_REPLACE_TILES) Ed_SetTile(x, y, to);
        else if (to != at) Ed_SetCliffType(x, y, to);
    }
    Ed_TerrainPush(&(edCmd_t){ .kind = kind }, before);
    Ed_Redraw();
}

/* Replace Tiles or Replace Cliff Type: the old and the new of the map's list in two menus, Swap, OK and Cancel. */
static void Ed_ReplaceDialog(uint32_t which) {
    edPart_t const p = ed_replace[which].dlg;
    edString_t const s = ed_replace[which].title;
    edPalette_t const *pal = &ed.pal[ed_replace[which].pal];
    uint32_t const count = ed_replace[which].pal == PAL_TEXTURE ? MIN(pal->count, ARRAY_COUNT(ed.doc.w3e->grounds))
                                                                 : pal->count;
    float const w = (float)ed.parts[p].w, h = (float)ed.parts[p].h;
    cstring_t names[ED_PALETTE_ROWS];
    char title[ED_MAX_STRING];
    FOR_LOOP(i, count) names[i] = pal->rows[i].text;
    bool const shown = Ed_DialogBegin("replace", Ed_Title(s, title, sizeof(title)), w, h);
    if (shown) {
        Ed_Label(p + 1, Ed_Text(s + 1));
        int32_t const old = Ed_Combo(Ed_Rect(p + 2), names, count, ed_rep.old);
        Ed_Label(p + 3, Ed_Text(s + 2));
        int32_t const to = Ed_Combo(Ed_Rect(p + 4), names, count, ed_rep.to);
        Ed_Check(p + 5, s + 3, &ed_rep.swap);
        int const ok = Ed_Buttons(w, h, (edString_t[]){ S_OK, S_CANCEL }, 2);
        if (old >= 0) ed_rep.old = (uint32_t)old;
        if (to >= 0) ed_rep.to = (uint32_t)to;
        if (ok == 0 && count) Ed_Replace(ed_replace[which].kind);
        if (ok >= 0) ed.dialog = DLG_NONE;
    }
    Ed_DialogEnd(shown);
}

/* Modify Tileset opens: the working lists start as the map's. A map listing more tiles or cliff types than a vertex
 * can name is not changed here (logged, false). */
static bool Ed_TilesetStart(void) {
    w3eFile_t const *w3e = ed.doc.w3e;
    if (ARRAY_COUNT(w3e->grounds) > W3_MAX_GROUNDS || ARRAY_COUNT(w3e->cliffs) > W3_MAX_GROUNDS || !w3e->grounds) {
        Ed_Fail(S_ERROR_SYSTEM, ed.doc.path, "Modify Tileset takes a map of 1 to %d ground tiles and cliff types",
                W3_MAX_GROUNDS);
        return false;
    }
    memset(&ed_ts, 0, sizeof(ed_ts));
    ed_ts.w.tileset = w3e->tileset, ed_ts.custom = w3e->custom != 0;
    ed_ts.w.num_grounds = ARRAY_COUNT(w3e->grounds), ed_ts.w.num_cliffs = ARRAY_COUNT(w3e->cliffs);
    memcpy(ed_ts.w.grounds, w3e->grounds, ed_ts.w.num_grounds * 4);
    if (ed_ts.w.num_cliffs) memcpy(ed_ts.w.cliffs, w3e->cliffs, ed_ts.w.num_cliffs * 4);
    FOR_LOOP(i, W3_MAX_GROUNDS) ed_ts.tiles[i] = ed_ts.cliffs[i] = (uint8_t)i;
    ed_ts.extra_set = Ed_TilesetRow(w3e->tileset);
    return true;
}

void Ed_CmdModifyTileset(void) { if (Ed_TilesetStart()) ed.dialog = DLG_TILESET; }

/* ed_tileset add and remove (ed_ai_tileset.c): Modify Tileset opened on the map, Use custom tileset turned on, id
 * chosen and Add Tile or Remove Tile pressed, then OK, the dialog's own steps and refusals: one edit. The dialog open
 * holds the user's working lists, which this would overwrite. NULL when made, else why not; nothing changed then. */
cstring_t Ed_TilesetTile(uint32_t id, bool add) {
    if (ed.dialog == DLG_TILESET) return "is not taken while Modify Tileset is open";
    if (!Ed_TilesetStart()) return ed.status;
    cstring_t const why = Ed_CannotTile(id, add);
    if (why) return why;
    ed_ts.custom = true;
    if (add) Ed_AddTile(id);
    else ed_ts.base = (uint32_t)Ed_Find(ed_ts.w.grounds, ed_ts.w.num_grounds, id), Ed_RemoveTile();
    return Ed_TilesetOK() ? NULL : ed.status;
}

void Ed_CmdReplaceTiles(void) { ed_rep = (edReplace_t){ 0 }, ed.dialog = DLG_REPLACE_TILES; }
void Ed_CmdReplaceCliffs(void) { ed_rep = (edReplace_t){ 0 }, ed.dialog = DLG_REPLACE_CLIFFS; }

void Ed_TilesetFrame(void) {
    if (ed.dialog == DLG_TILESET && ed_ts.asking) Ed_RevertQuestion();
    else if (ed.dialog == DLG_TILESET) Ed_TilesetDialog();
    else Ed_ReplaceDialog(ed.dialog == DLG_REPLACE_CLIFFS);
}
