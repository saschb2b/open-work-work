/*
 * ed_doodad.c - World Editor's Doodad palette and placing doodads and destructables
 * (docs/editor/placement.md). The palette lists the rows of Doodads\Doodads.slk and Units\DestructableData.slk
 * under the categories of
 * UI\WorldEditData.txt ([DoodadCategories], then [DestructibleCategories]) that the open map's palette offers: rows
 * whose tilesets name the map's or are "*" and, in a Reign of Chaos map, none of The Frozen Throne's (version 1). Their
 * names are the strings their Name names, a destructable's EditorSuffix after it. With an object chosen a click on the
 * map places one there with World Editor's defaults (w3_placing.c) as one edit: war3map.doo takes it at its end with
 * the next creation number, and the pathing under it is rebuilt (ed_path.c).
 */
#include "ed_doodad.h"
#include "ed_paint.h"
#include "ed_doodadset.h"
#include "ed_filter.h"
#include "ed_workspace.h"
#include "ed_escape.h"
#include "ed_variation.h"
#include "editor/edp_inspect.h"
#include <stdlib.h>

#define ED_PREVIEW 6.0f   // pixels; half the side of the outline where a click would place the chosen object
#define ED_PREVIEW_LINE 2.0f // pixels; that outline's thickness

static struct nk_color const ed_preview = { 255, 255, 255, 230 };

static w3PlaceTables_t ed_place_tables; /* both tables, read through ed_path.c's reader at Ed_Init */

edDoodads_t edd;

/* Every row of both tables as the palette shows it, in table order; the tables stay loaded for the placements. A row
 * without a Name shows its id, logged. What the palette held before is let go: this comes before its categories. */
void Ed_LoadObjects(stbIniCache_t const *strings) {
    Ed_FreeObjects();
    ed_place_tables = (w3PlaceTables_t){ .path = Ed_PathTables() };
    W3_LoadPlaceTables(&ed_place_tables);
    uint32_t const n = ed_place_tables.count[W3_PLACE_DOODADS] + ed_place_tables.count[W3_PLACE_DESTRUCTS];
    if (n && !(edd.objects = calloc(n, sizeof(*edd.objects)))) {
        fprintf(stderr, "editor: out of memory for the Doodad palette's %u objects\n", n);
        return;
    }
    FOR_LOOP(t, W3_PLACE_TABLES) FOR_LOOP(i, ed_place_tables.count[t]) {
        w3PlaceRow_t const *row = &ed_place_tables.rows[t][i];
        edObject_t *o = &edd.objects[ARRAY_COUNT(edd.objects)++];
        char name[ED_MAX_STRING], suffix[ED_MAX_STRING] = "";
        o->row = row, o->table = (w3PlaceTable_t)t;
        if (row->name) Ed_Resolve(strings, row->name, name);
        else snprintf(name, sizeof(name), "%.4s", (char const *)&row->id),
             fprintf(stderr, "editor: %.4s has no Name; the Doodad palette shows its id\n", name);
        if (row->suffix && strcmp(row->suffix, "_")) Ed_Resolve(strings, row->suffix, suffix);
        snprintf(o->name, sizeof(o->name), "%s%s%s", name, suffix[0] ? " " : "", suffix);
    }
}

/* The palette empty, nothing chosen, the terrain palette shown. */
void Ed_FreeObjects(void) {
    free(edd.objects), free(edd.listed);
    W3_FreePlaceTables(&ed_place_tables);
    edd = (edDoodads_t){ .palette = PALETTE_TERRAIN, .object = -1 };
}

static int Ed_ByName(void const *a, void const *b) {
    uint32_t const i = *(uint32_t const *)a, j = *(uint32_t const *)b;
    int const c = strcasecmp(edd.objects[i].name, edd.objects[j].name);
    return c ? c : (i > j) - (i < j);
}

/* A tileset's objects by name for the open map: those of the tileset and the map's edition, The Frozen Throne's where
 * its war3map.doo is version 8. Nothing is chosen. TODO: World Editor 1.29.2 sorts by the names as its list control
 * does; byte order ignoring ASCII case is not compared. */
void Ed_DoodadList(uint8_t tileset) {
    dooFile_t const *doo = ed.doc.place[LAYER_DOODADS];
    bool const tft = doo && doo->version >= 8;
    uint32_t *listed = ARRAY_COUNT(edd.objects) ? malloc(ARRAY_COUNT(edd.objects) * sizeof(*listed)) : NULL;
    free(edd.listed), edd.listed = listed, ARRAY_COUNT(edd.listed) = 0;
    edd.object = -1, edd.width = 0, edd.tileset = tileset, edd.rng = (ed.time * 2654435761u) | 1;
    if (ARRAY_COUNT(edd.objects) && !listed) fprintf(stderr, "editor: out of memory for the Doodad palette's list\n");
    FOR_LOOP(i, listed ? ARRAY_COUNT(edd.objects) : 0)
        if (W3_PlaceListed(edd.objects[i].row, (char)tileset, tft)) listed[ARRAY_COUNT(edd.listed)++] = i;
    if (listed) qsort(listed, ARRAY_COUNT(edd.listed), sizeof(*listed), Ed_ByName);
}

/* The open map's own objects listed: at its opening and again when Modify Tileset changes the tileset. */
void Ed_DoodadOpen(void) { Ed_FilterReset(), Ed_DoodadList(ed.doc.w3e->tileset); }

/* Where the chosen object would go in the open map. */
static w3Site_t Ed_Site(edObject_t const *o) {
    dooFile_t const *doo = ed.doc.place[LAYER_DOODADS];
    w3PathTables_t *tables = Ed_PathTables();
    return (w3Site_t){ .row = o->row, .table = o->table, .w3e = ed.doc.w3e,
                       .water = W3_TilesetWater(tables, ed.doc.w3e->tileset, NULL),
                       .foot = W3_PathTexture(tables, o->row->id), .version = doo ? doo->version : 0 };
}

bool Ed_DoodadSite(uint32_t id, w3Site_t *site) {
    FOR_EACH_ARRAY(edObject_t, o, edd.objects) if (o->row->id == id) return *site = Ed_Site(o), true;
    return false;
}

/* The chosen object placed at x, y as one edit: World Editor's defaults, drawn from the palette's generator, and the
 * creation number after the highest war3map.doo holds. TODO: whether World Editor counts on from the highest number
 * or keeps a counter of its own the maps cannot tell; they leave the numbers of deleted objects unused (148 of 187).
 * turn is a script's facing for it (ed_place, radians) over the row's, NULL as a click places. */
bool Ed_PlaceTurned(float x, float y, float const *turn) {
    edList_t const *list = Ed_List(LAYER_DOODADS);
    if (edd.object < 0 || !list) return false;
    w3Site_t site = Ed_Site(&edd.objects[edd.object]);
    site.turn = turn;
    dooDoodad_t d = W3_NewPlacement(&site, (float[]){ x, y }, &edd.rng);
    Ed_VariationApply(site.row, &d);
    dooDoodad_t const *recs = (dooDoodad_t const *)list->recs;
    FOR_LOOP(i, ARRAY_COUNT(list->recs)) d.editorId = MAX(d.editorId, recs[i].editorId + 1);
    return Ed_Place(LAYER_DOODADS, &d);
}

bool Ed_PlaceAt(float x, float y) { return Ed_PlaceTurned(x, y, NULL); }

/* The placement a click at the pointer would make, without making it: false while no object is chosen, the pointer is
 * off the map or Paint Mode is on (a press strews instead, and its circle is the preview: ed_paint.c). The viewport
 * draws its model there (ed_models.c), an outline and the placement ghost (ed_ghost.c). */
bool Ed_Placing(dooDoodad_t *d) {
    vec3_t hit;
    if (edd.object < 0 || edpaint.on || !ed.over_map || ed.drag != DRAG_NONE) return false;
    if (!Ed_Trace(ed.pointer.x, ed.pointer.y, &hit)) return false;
    uint32_t seed = edd.rng; /* the draws the click will make, without making them */
    w3Site_t const site = Ed_Site(&edd.objects[edd.object]);
    *d = W3_NewPlacement(&site, (float[]){ hit.x, hit.y }, &seed);
    Ed_VariationApply(site.row, d);
    return true;
}

/* Where a click would place the chosen object: an outline at the spot, put on the grid as the placement would be. */
void Ed_DrawPlacing(struct nk_command_buffer *out) {
    dooDoodad_t d;
    if (Ed_Placing(&d)) Ed_DrawOutline(out, d.pos);
}

/* The placing preview of either palette: an outline where a placement at pos would stand. */
void Ed_DrawOutline(struct nk_command_buffer *out, float const pos[3]) {
    struct nk_vec2 p;
    if (!Ed_Project(pos[0], pos[1], pos[2], &p)) return;
    nk_stroke_rect(out, nk_rect(p.x - ED_PREVIEW, p.y - ED_PREVIEW, 2 * ED_PREVIEW, 2 * ED_PREVIEW), 0, ED_PREVIEW_LINE,
                   ed_preview);
}

/* Whether an object is in a category: its table's, and its category column the category's letter. */
static bool Ed_InCategory(edObject_t const *o, edCategory_t const *c) {
    char const letter[2] = { (char)c->b.value, '\0' };
    return o->table == c->table && o->row->category && !strcmp(o->row->category, letter);
}

/* The object of an id chosen, as clicks do it (a script's ed_choose, ed_choose.c): the Layer menu's Doodads, which
 * puts the terrain brush down (and the Unit palette's object, the caller's to put down: ed_unit.h is above this
 * file), the category menu on the object's category, the click on its name. False, and nothing changed, when the open
 * map's palette does not list the id (another tileset's, The Frozen Throne's in a Reign of Chaos map) or no category
 * shows it. */
bool Ed_DoodadChoose(uint32_t id) {
    FOR_EACH_ARRAY(uint32_t, i, edd.listed) FOR_LOOP(c, edd.objects[*i].row->id == id ? edd.num_cats : 0) {
        if (!Ed_InCategory(&edd.objects[*i], &edd.cats[c])) continue;
        edd.palette = PALETTE_DOODADS, ed.brush.tool = -1;
        edd.cat = c, edd.object = (int32_t)*i, ed.sel.index = -1;
        return true;
    }
    return false;
}

/* The Doodad palette in the palette window's place, at least min_w wide and as wide as the longest name: the category
 * as a drop-down of [DoodadCategories] and [DestructibleCategories] with their icons, under it the open map's objects
 * of that category by name. A click on an object chooses it, on the chosen one (or Escape) puts it down; while one is
 * chosen a click on the map places it. TODO: World Editor 1.29.2's palette is a dialog resource of its own, not in its
 * data; this arrangement is not compared. */
void Ed_DoodadPalette(float min_w) {
    struct nk_context *nk = ed.nk;
    struct nk_style_window const *s = &nk->style.window;
    struct nk_user_font const *font = nk->style.font;
    float const b = (float)ed.button, lab = (float)ed.lay[LAY_LABEL].height;
    float const full_list = ED_OBJECT_ROWS * (lab + s->spacing.y) + 2 * s->group_padding.y + 2 * s->group_border;
    float const list = MAX(4 * (lab + s->spacing.y), full_list - EDP_ROW_H - s->spacing.y);
    edCategory_t const *cat = edd.cat < edd.num_cats ? &edd.cats[edd.cat] : NULL;
    if (!edd.width) FOR_EACH_ARRAY(uint32_t, i, edd.listed) {
        cstring_t const name = edd.objects[*i].name;
        edd.width = MAX(edd.width, font->width(font->userdata, font->height, name, (int)strlen(name)));
    }
    float const inner = edd.width + 2 * (s->group_padding.x + s->group_border) + s->scrollbar_size.x +
                        2 * nk->style.selectable.padding.x;
    float const w = MAX(min_w, inner + 2 * s->padding.x + 2 * s->border);
    float const h = Ed_TitleH() + 2 * s->padding.y + 2 * s->border + b + EDP_ROW_H + list + 4 * s->spacing.y +
                    Ed_VariationHeight() + Ed_DoodadSetHeight() + Ed_PaintHeight();
    struct nk_rect const r = Ed_WorkspacePaletteRect(w, h);
    /* the list gives up what the dock lacks, down to four lines, so the rows under it stay on screen (the window does
     * not scroll) */
    float const shown = MAX(4 * (lab + s->spacing.y), list - MAX(0.0f, h - r.h));
    nk_flags const flags = NK_WINDOW_TITLE | Ed_BarFlags(); /* the dock's panel, flush, no frame of its own */
    if (nk_begin_titled(nk, "doodads", Ed_Text(S_PALETTE_DOODADS), r, flags)) {
        struct nk_vec2 const drop = nk_vec2(w - 2 * s->padding.x, edd.num_cats * (b + s->spacing.y) + 2 * s->padding.y);
        Ed_DoodadSetRow(drop.x);
        nk_layout_row_dynamic(nk, b, 1);
        if (nk_combo_begin_image_label(nk, cat ? cat->b.text : "", nk_image_id(cat ? (int)cat->b.gl : 0), drop)) {
            Ed_EscapePopup();
            nk_layout_row_dynamic(nk, b, 1);
            FOR_LOOP(i, edd.num_cats)
                if (nk_combo_item_image_label(nk, nk_image_id((int)edd.cats[i].b.gl), edd.cats[i].b.text, NK_TEXT_LEFT))
                    edd.cat = i;
            nk_combo_end(nk);
        }
        Ed_FilterBox(ED_FILTER_DOODAD);
        bool const filtering = Ed_FilterActive(ED_FILTER_DOODAD);
        nk_layout_row_dynamic(nk, shown, 1);
        if (nk_group_begin(nk, "objects", NK_WINDOW_BORDER)) {
            nk_layout_row_dynamic(nk, lab, 1);
            FOR_EACH_ARRAY(uint32_t, i, edd.listed) {
                edObject_t const *o = &edd.objects[*i];
                bool const chosen = edd.object == (int32_t)*i;
                if (filtering ? !Ed_FilterMatch(ED_FILTER_DOODAD, o->name, o->row->id) : (!cat || !Ed_InCategory(o, cat)))
                    continue;
                if (nk_select_label(nk, o->name, NK_TEXT_LEFT, chosen) != chosen)
                    edd.object = chosen ? -1 : (int32_t)*i, ed.sel.index = -1;
            }
            nk_group_end(nk);
        }
        Ed_VariationRows(edd.object >= 0 ? edd.objects[edd.object].row : NULL);
        Ed_PaintRows();
    }
    nk_end(nk);
}
