/*
 * ed_region.c - World Editor's Region palette (docs/editor/regions-and-cameras.md): [RegionBrushes]' Add draws a region
 * by dragging on the map, its edges on the 32-unit grid (w3_regions.c); with none chosen a press selects a region and
 * drags it, or a side of the selected one to resize it; each is one edit, as Delete is. RegionPropsDialog edits the
 * name, edges, colour (ColorDialog), weather effect (TerrainArt\Weather.slk, as Map Properties lists it) and ambient
 * sound (the map's war3map.w3s); the palettes' lists, their menus, the rename dialog and the dialogs' data are shared
 * with the Camera palette (ed_camera.c). The game's script names its regions gg_rct_* after them when the map is saved
 * in World Editor: a rename here does not change war3map.j.
 */
#include "ed_region.h"
#include "ed_doodad.h"
#include "ed_escape.h"
#include "ed_props.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

/* What the palettes' lists and the rename dialog do by layer: regions', cameras'. */
typedef struct {
    edLayer_t layer;
    size_t name;                   /* offset of the record's name */
    edRegionString_t menu[4];      /* the list's context menu: edit, view, rename, delete */
    edRegionString_t enter, exists, spaces; /* the rename dialog's message; the warnings a name gets */
} edObjectKind_t;

/* RegionPropsDialog's weather or sound row for Ed_CheckMenu: its checkbox and drop-down, the choices and the one
 * shown (-1: the region's own, which the list lacks, shown after it). */
typedef struct {
    edRegionPart_t check, menu;
    edRegionString_t text;   /* the checkbox's label */
    bool *on, can;           /* the checkbox; whether it can be checked at all (the list has choices) */
    cstring_t const *names;  /* count choices, and one more for at -1 */
    uint32_t count;
    int32_t at;
} edCheckMenu_t;

static edObjectKind_t const ed_kinds[2] = {
    { LAYER_REGIONS, offsetof(w3rRegion_t, name), { R_REGION_EDIT, R_REGION_VIEW, R_REGION_RENAME, R_REGION_DELETE },
      R_ENTERREGION, R_REGIONEXISTS, R_REGIONSPACES },
    { LAYER_CAMERAS, offsetof(w3cCamera_t, name), { R_CAMERA_EDIT, R_CAMERA_VIEW, R_CAMERA_RENAME, R_CAMERA_DELETE },
      R_ENTERCAMERA, R_CAMERAEXISTS, R_CAMERASPACES },
};

static cstring_t const ed_region_keys[R_COUNT] = {
    [R_REGION] = "WESTRING_REGION",
    [R_CAMERA] = "WESTRING_CAMERA",
    [R_REGIONPROPS] = "WESTRING_REGIONPROPS",
    [R_MINX] = "WESTRING_REGIONPROPS_MINX",
    [R_MAXX] = "WESTRING_REGIONPROPS_MAXX",
    [R_MINY] = "WESTRING_REGIONPROPS_MINY",
    [R_MAXY] = "WESTRING_REGIONPROPS_MAXY",
    [R_EDITCOLOR] = "WESTRING_REGIONPROPS_EDITCOLOR",
    [R_HASWEATHER] = "WESTRING_REGIONPROPS_HASWEATHER",
    [R_HASSOUND] = "WESTRING_REGIONPROPS_HASSOUND",
    [R_NOSOUNDS] = "WESTRING_REGIONPROPS_NOSOUNDS",
    [R_REGION_EDIT] = "WESTRING_REGION_CM_EDITPROPS",
    [R_REGION_VIEW] = "WESTRING_REGION_CM_VIEW",
    [R_REGION_RENAME] = "WESTRING_REGION_CM_RENAME",
    [R_REGION_DELETE] = "WESTRING_REGION_CM_DELETE",
    [R_ENTERREGION] = "WESTRING_ENTERREGIONNAME",
    [R_REGIONEXISTS] = "WESTRING_WARNING_REGIONEXISTS",
    [R_REGIONSPACES] = "WESTRING_WARNING_REGIONNAMEALLSPACES",
    [R_CAMERA_CREATE] = "WESTRING_CAMERA_CREATE",
    [R_CAMERA_MOVETO] = "WESTRING_CAMERA_MOVETO",
    [R_CAMERA_COPY] = "WESTRING_CAMERA_COPY",
    [R_CAMERAPROPS] = "WESTRING_CAMERAPROPS",
    [R_CAMERA_NAME] = "WESTRING_CAMERAPROPS_NAME",
    [R_CAMERA_VALUES] = "WESTRING_CAMERAPROPS_VALUES",
    [R_CAMERA_PREVIEW] = "WESTRING_CAMERAPROPS_PREVIEWVALS",
    [R_TARGX] = "WESTRING_CAMVAL_TARGX",
    [R_TARGY] = "WESTRING_CAMVAL_TARGY",
    [R_ZOFF] = "WESTRING_CAMVAL_ZOFF",
    [R_DIR] = "WESTRING_CAMVAL_DIR",
    [R_AOA] = "WESTRING_CAMVAL_AOA",
    [R_DIST] = "WESTRING_CAMVAL_DIST",
    [R_ROLL] = "WESTRING_CAMVAL_ROLL",
    [R_FOV] = "WESTRING_CAMVAL_FOV",
    [R_FARZ] = "WESTRING_CAMVAL_FARZ",
    [R_CAMERA_EDIT] = "WESTRING_CAMERA_CM_EDITPROPS",
    [R_CAMERA_VIEW] = "WESTRING_CAMERA_CM_VIEW",
    [R_CAMERA_RENAME] = "WESTRING_CAMERA_CM_RENAME",
    [R_CAMERA_DELETE] = "WESTRING_CAMERA_CM_DELETE",
    [R_ENTERCAMERA] = "WESTRING_ENTERCAMERANAME",
    [R_CAMERAEXISTS] = "WESTRING_WARNING_CAMERAEXISTS",
    [R_CAMERASPACES] = "WESTRING_WARNING_CAMERANAMEALLSPACES",
    [R_CHOOSECOLOR] = "WESTRING_CHOOSECOLOR",
    [R_RED] = "WESTRING_COLOR_RED",
    [R_GREEN] = "WESTRING_COLOR_GREEN",
    [R_BLUE] = "WESTRING_COLOR_BLUE",
};

/* Each part's position key and size key (NULL: none); a size of one number is a field's width, [StandardEditBox]
 * high. */
static struct {
    cstring_t section, pos, size;
} const ed_region_parts[RP_COUNT] = {
    [RP_DLG] = { "RegionPropsDialog", NULL, "Dlg_Size" },
    [RP_ICON] = { "RegionPropsDialog", "Icon_Pos", "Icon_Size" },
    [RP_NAME] = { "RegionPropsDialog", "NameEdit_Pos", "NameEdit_Size" },
    [RP_MINX_LABEL] = { "RegionPropsDialog", "MinXLabel_Pos", "MinXLabel_Size" },
    [RP_MINX] = { "RegionPropsDialog", "MinXEdit_Pos", "MinXEditWidth" },
    [RP_MAXX_LABEL] = { "RegionPropsDialog", "MaxXLabel_Pos", "MaxXLabel_Size" },
    [RP_MAXX] = { "RegionPropsDialog", "MaxXEdit_Pos", "MaxXEditWidth" },
    [RP_MINY_LABEL] = { "RegionPropsDialog", "MinYLabel_Pos", "MinYLabel_Size" },
    [RP_MINY] = { "RegionPropsDialog", "MinYEdit_Pos", "MinYEditWidth" },
    [RP_MAXY_LABEL] = { "RegionPropsDialog", "MaxYLabel_Pos", "MaxYLabel_Size" },
    [RP_MAXY] = { "RegionPropsDialog", "MaxYEdit_Pos", "MaxYEditWidth" },
    [RP_COLOR_BUTTON] = { "RegionPropsDialog", "ColorButton_Pos", "ColorButton_Size" },
    [RP_COLOR_IMAGE] = { "RegionPropsDialog", "ColorImage_Pos", "ColorImage_Size" },
    [RP_WEATHER_CHECK] = { "RegionPropsDialog", "WeatherCheck_Pos", NULL },
    [RP_WEATHER_MENU] = { "RegionPropsDialog", "WeatherMenu_Pos", "WeatherMenu_Size" },
    [RP_SOUND_CHECK] = { "RegionPropsDialog", "SoundCheck_Pos", NULL },
    [RP_SOUND_MENU] = { "RegionPropsDialog", "SoundMenu_Pos", "SoundMenu_Size" },
    [CP_DLG] = { "CameraPropsDialog", NULL, "Dlg_Size" },
    [CP_NAME_LABEL] = { "CameraPropsDialog", "NameLabel_Pos", "NameLabel_Size" },
    [CP_NAME] = { "CameraPropsDialog", "NameEdit_Pos", "NameEdit_Size" },
    [CP_VALS_LABEL] = { "CameraPropsDialog", "ValsLabel_Pos", "ValsLabel_Size" },
    [CP_ROW] = { "CameraPropsDialog", "CamValRowStart_Pos", NULL },
    [CP_LABEL] = { "CameraPropsDialog", "CamValLabel_Pos", "CamValLabel_Size" },
    [CP_EDIT] = { "CameraPropsDialog", "CamValEdit_Pos", "CamValEdit_Size" },
    [CP_SNAP] = { "CameraPropsDialog", "SnapCheck_Pos", NULL },
    [CD_DLG] = { "ColorDialog", NULL, "Dlg_Size" },
    [CD_BOX] = { "ColorDialog", "ColorBox_Pos", "ColorBox_Size" },
    [CD_RED_LABEL] = { "ColorDialog", "RedLabel_Pos", "RedLabel_Size" },
    [CD_RED] = { "ColorDialog", "RedEdit_Pos", "ColorEditWidth" },
    [CD_GREEN_LABEL] = { "ColorDialog", "GreenLabel_Pos", "GreenLabel_Size" },
    [CD_GREEN] = { "ColorDialog", "GreenEdit_Pos", "ColorEditWidth" },
    [CD_BLUE_LABEL] = { "ColorDialog", "BlueLabel_Pos", "BlueLabel_Size" },
    [CD_BLUE] = { "ColorDialog", "BlueEdit_Pos", "ColorEditWidth" },
};

static struct {
    cstring_t section, key;
} const ed_region_values[RV_COUNT] = {
    [RV_EDIT_H] = { "StandardEditBox", "Height" },
    [RV_ROW_H] = { "CameraPropsDialog", "CamValRowHeight" },
};

/* RegionPropsDialog's edges in its order (left, right, bottom, top), each with the index of war3map.w3r's rect. */
static struct {
    edRegionPart_t label, edit;
    edRegionString_t text;
    uint32_t side;
} const ed_region_edges[4] = {
    { RP_MINX_LABEL, RP_MINX, R_MINX, 0 },
    { RP_MAXX_LABEL, RP_MAXX, R_MAXX, 2 },
    { RP_MINY_LABEL, RP_MINY, R_MINY, 1 },
    { RP_MAXY_LABEL, RP_MAXY, R_MAXY, 3 },
};

/* ColorDialog's channels: its labels and fields, and the byte of war3map.w3r's colour each sets. */
static struct {
    edRegionPart_t label, edit;
    edRegionString_t text;
    uint32_t byte;
} const ed_channels[3] = {
    { CD_RED_LABEL, CD_RED, R_RED, 2 },
    { CD_GREEN_LABEL, CD_GREEN, R_GREEN, 1 },
    { CD_BLUE_LABEL, CD_BLUE, R_BLUE, 0 },
};

edRegions_t edr;

static edObjectKind_t const *Ed_Kind(edLayer_t layer) { return &ed_kinds[layer == LAYER_CAMERAS]; }
static w3rFile_t *Ed_Regions(void) { return ed.doc.place[LAYER_REGIONS]; }
static w3rRegion_t *Ed_Region(int32_t i) { return &Ed_Regions()->regions[i]; }
static char **Ed_Name(edLayer_t layer, uint32_t i) {
    return (char **)(Ed_List(layer)->recs + i * ed_places[layer].size + Ed_Kind(layer)->name);
}
static cstring_t Ed_Str(cstring_t s) { return s ? s : ""; }
static struct nk_rect Ed_Rect(edRegionPart_t p) {
    edRect_t const r = edr.parts[p];
    return nk_rect((float)r.x, (float)r.y, (float)r.w, (float)r.h);
}
static struct nk_rect Ed_Screen(edRegionPart_t p) { return nk_layout_space_rect_to_screen(ed.nk, Ed_Rect(p)); }

/* A text file of the data as an ini; false, logged by Ed_ReadText, when it has none. */
static bool Ed_Ini(cstring_t name, stbIniCache_t *ini, char **text) {
    *ini = (stbIniCache_t){ 0 }, *text = Ed_ReadText(name);
    if (*text && Stb_IniCacheLoadBuffer(ini, *text)) return true;
    return free(*text), *text = NULL, false;
}

/* The dialogs' parts and numbers from UI\WorldEditLayout.txt; a key the file lacks is logged and stays 0. */
static void Ed_LoadRegionLayout(stbIniCache_t const *ini) {
    FOR_LOOP(v, RV_COUNT) {
        cstring_t const value = Stb_IniCacheFind(ini, ed_region_values[v].section, ed_region_values[v].key);
        edr.values[v] = value ? atoi(value) : 0;
        if (!value)
            fprintf(stderr, "editor: UI\\WorldEditLayout.txt has no %s in [%s]\n", ed_region_values[v].key, ed_region_values[v].section);
    }
    FOR_LOOP(p, RP_COUNT) {
        edRect_t *r = &edr.parts[p];
        cstring_t const sec = ed_region_parts[p].section, pk = ed_region_parts[p].pos, sk = ed_region_parts[p].size;
        cstring_t const pos = pk ? Stb_IniCacheFind(ini, sec, pk) : "0,0";
        cstring_t const size = sk ? Stb_IniCacheFind(ini, sec, sk) : "";
        int const n = size ? sscanf(size, "%d , %d", &r->w, &r->h) : 0;
        if (!pos || sscanf(pos, "%d , %d", &r->x, &r->y) != 2 || !size || (sk && n < 1))
            fprintf(stderr, "editor: UI\\WorldEditLayout.txt has no %s or %s in [%s]\n", Ed_Str(pk), Ed_Str(sk), sec);
        if (n == 1) r->h = edr.values[RV_EDIT_H];
    }
}

/* Everything the Region and Camera palettes show from World Editor's data; called with the strings open (ed_we.c's
 * Ed_LoadStrings). */
void Ed_LoadRegions(stbIniCache_t const *strings) {
    stbIniCache_t ini;
    char *text;
    memset(&edr, 0, sizeof(edr)), edr.edit = edr.menu = -1;
    FOR_LOOP(s, R_COUNT) Ed_Resolve(strings, ed_region_keys[s], edr.text[s]);
    if (Ed_Ini("UI\\WorldEditLayout.txt", &ini, &text)) Ed_LoadRegionLayout(&ini), Stb_IniCacheFree(&ini), free(text);
    if (!Ed_Ini("UI\\WorldEditData.txt", &ini, &text)) return;
    cstring_t const icon = Stb_IniCacheFind(&ini, "WorldEditArt", "RegionIcon");
    if (icon) snprintf(edr.icon, sizeof(edr.icon), "%s", icon);
    else fprintf(stderr, "editor: UI\\WorldEditData.txt has no RegionIcon in [WorldEditArt]\n");
    Stb_IniCacheFree(&ini), free(text);
}

/* ------------------------------------------------------------------------------------------------ the palettes */

/* Whether a name may be given to record index of the layer (-1: a new one): not only spaces and no other's. False puts
 * World Editor's warning on the status bar. TODO: whether World Editor compares names ignoring case is not known. */
bool Ed_NameOk(edLayer_t layer, int32_t index, cstring_t name) {
    edObjectKind_t const *k = Ed_Kind(layer);
    edList_t const *list = Ed_List(layer);
    edRegionString_t warn = R_COUNT;
    if (strspn(name, " ") == strlen(name)) warn = k->spaces;
    FOR_LOOP(i, warn == R_COUNT && list ? ARRAY_COUNT(list->recs) : 0)
        if ((int32_t)i != index && !strcmp(Ed_Str(*Ed_Name(layer, i)), name)) warn = k->exists;
    if (warn != R_COUNT) snprintf(ed.status, sizeof(ed.status), "%s", edr.text[warn]);
    return warn == R_COUNT;
}

/* The view centred on a region. */
static void Ed_ViewRegion(uint32_t i) {
    float const *r = Ed_Region((int32_t)i)->rect;
    ed.cam.pos = (vec2_t){ (r[0] + r[2]) * 0.5f, (r[1] + r[3]) * 0.5f };
}

/* RegionPropsDialog for region i: its fields as the region has them. A weather effect Weather.slk does not list and a
 * sound the map's war3map.w3s does not hold are logged and kept until another is chosen. */
static void Ed_OpenRegion(uint32_t i) {
    w3rRegion_t const *r = Ed_Region((int32_t)i);
    w3MapFile_t const *f = W3Map_Find(&ed.doc.map, "war3map.w3s");
    w3sFile_t const *w3s = f ? f->data : NULL;
    snprintf(ed.name, sizeof(ed.name), "%s", Ed_Str(r->name));
    FOR_LOOP(k, 4) snprintf(edr.vals[k], ED_FIELD, "%.2f", r->rect[k]), memcpy(edr.shown[k], edr.vals[k], ED_FIELD);
    memcpy(edr.color, r->color, sizeof(edr.color));
    edr.weather = r->weather != 0, edr.sound = r->sound && r->sound[0];
    edr.weather_at = edr.weather ? -1 : 0, edr.sound_at = edr.sound ? -1 : 0;
    FOR_LOOP(w, edp.num_weather) if (edr.weather && edp.weather[w].value == r->weather) edr.weather_at = (int32_t)w;
    FOR_LOOP(s, edr.sound && w3s ? ARRAY_COUNT(w3s->sounds) : 0)
        if (!strcmp(Ed_Str(w3s->sounds[s].name), r->sound)) edr.sound_at = (int32_t)s;
    char const *weather = (char const *)&r->weather;
    if (edr.weather_at < 0) fprintf(stderr, "editor: Weather.slk has no %.4s, region %s's\n", weather, ed.name);
    if (edr.sound_at < 0) fprintf(stderr, "editor: war3map.w3s has no %s, region %s's\n", r->sound, ed.name);
    edr.layer = LAYER_REGIONS, edr.edit = (int32_t)i, ed.dialog = DLG_REGION;
}

/* A record's properties dialog. */
void Ed_OpenObject(edLayer_t layer, uint32_t index) {
    if (layer == LAYER_CAMERAS) Ed_OpenCamera(index);
    else Ed_OpenRegion(index);
}

/* One of a list's context menu items on record i: edit its properties, view it, rename it, delete it. */
static void Ed_ObjectAction(edLayer_t layer, uint32_t i, uint32_t action) {
    ed.sel = (edPick_t){ layer, (int32_t)i };
    if (action == 0) Ed_OpenObject(layer, i);
    else if (action == 1 && layer == LAYER_CAMERAS) Ed_ViewCameraAt(i);
    else if (action == 1) Ed_ViewRegion(i);
    else if (action == 2) {
        snprintf(ed.name, sizeof(ed.name), "%s", Ed_Str(*Ed_Name(layer, i)));
        edr.layer = layer, edr.edit = (int32_t)i, ed.dialog = DLG_RENAME, ed.focus = true;
    } else Ed_Delete(layer, i);
}

/* The height of Ed_ObjectList's list: as many [StandardLabel] lines as the Doodad palette's list shows. */
float Ed_ObjectListH(void) {
    struct nk_style_window const *s = &ed.nk->style.window;
    float const line = (float)ed.lay[LAY_LABEL].height + s->spacing.y;
    return ED_OBJECT_ROWS * line + 2 * (s->group_padding.y + s->group_border);
}

/* A list's context menu over area after a right press on it, as wide as its longest item: World Editor's edit, view,
 * rename and delete of kind k when the press hit a row (row), else none. The item chosen, else -1. */
static int32_t Ed_ObjectMenu(edObjectKind_t const *k, struct nk_rect area, bool row) {
    struct nk_context *nk = ed.nk;
    struct nk_style_window const *s = &nk->style.window;
    struct nk_style_button const *b = &nk->style.contextual_button;
    struct nk_vec2 const at = nk->input.mouse.pos;
    float const lab = (float)ed.lay[LAY_LABEL].height;
    float const h = 4 * (lab + s->spacing.y) + 2 * (s->contextual_padding.y + s->contextual_border);
    float w = 0;
    int32_t hit = -1;
    FOR_LOOP(m, 4) w = MAX(w, Ed_TextWidth(edr.text[k->menu[m]]));
    w += 2 * (s->contextual_padding.x + s->contextual_border + b->padding.x + b->border + s->spacing.x);
    /* HACK: Windows opens a context menu leftward when it would run off the window; nk_contextual_begin opens it at the
     * pointer and has no place to pass, so the pointer is moved inside area for the call. */
    nk->input.mouse.pos.x = MAX(area.x, MIN(at.x, (float)ed.window.width - w));
    bool const open = nk_contextual_begin(nk, 0, nk_vec2(w, h), area);
    nk->input.mouse.pos = at;
    if (!open) return -1;
    Ed_EscapePopup();
    nk_layout_row_dynamic(nk, lab, 1);
    FOR_LOOP(m, row ? 4 : 0) if (nk_contextual_item_label(nk, edr.text[k->menu[m]], NK_TEXT_LEFT)) hit = (int32_t)m;
    if (!row) nk_contextual_close(nk);
    nk_contextual_end(nk);
    return hit;
}

/* A palette's list of the map's regions or cameras by name, the selected one marked: a click selects, a double click
 * opens its properties, the right button World Editor's context menu (edit, view, rename, delete). TODO: the menu's
 * Sort by Name and the cameras' Duplicate are not made yet. */
void Ed_ObjectList(edLayer_t layer) {
    struct nk_context *nk = ed.nk;
    edList_t const *list = Ed_List(layer);
    edObjectKind_t const *k = Ed_Kind(layer);
    float const lab = (float)ed.lay[LAY_LABEL].height;
    uint32_t const count = list ? ARRAY_COUNT(list->recs) : 0;
    int32_t act = -1, on = -1;
    /* Nuklear focuses a window on a left press only and opens a context menu only in the focused one, never in a
     * group (whose stand-in window is never the focused one): a right press on the palette focuses it, the row it hit
     * is kept, and the menu is the window's, over the list. */
    struct nk_window *win = nk->current;
    if (nk_input_mouse_clicked(&nk->input, NK_BUTTON_RIGHT, win->bounds)) nk_window_set_focus(nk, win->name_string);
    nk_layout_row_dynamic(nk, Ed_ObjectListH(), 1);
    struct nk_rect const area = nk_widget_bounds(nk);
    if (nk_input_mouse_clicked(&nk->input, NK_BUTTON_RIGHT, area)) edr.menu = -1; /* a row under it sets it */
    if (!nk_group_begin(nk, ed_places[layer].file, NK_WINDOW_BORDER)) return;
    nk_layout_row_dynamic(nk, lab, 1);
    FOR_LOOP(i, count) {
        bool const sel = ed.sel.layer == layer && ed.sel.index == (int32_t)i;
        struct nk_rect const r = nk_widget_bounds(nk);
        if (nk_input_is_mouse_click_in_rect(&nk->input, NK_BUTTON_DOUBLE, r)) act = 0, on = (int32_t)i;
        if (nk_input_mouse_clicked(&nk->input, NK_BUTTON_RIGHT, r)) edr.menu = (int32_t)i;
        if (nk_select_label(nk, Ed_Str(*Ed_Name(layer, i)), NK_TEXT_LEFT, sel) != sel)
            ed.sel = (edPick_t){ layer, (int32_t)i }, edr.add = false;
    }
    nk_group_end(nk);
    int32_t const item = Ed_ObjectMenu(k, area, edr.menu >= 0 && edr.menu < (int32_t)count);
    if (item >= 0) act = item, on = edr.menu;
    if (act >= 0) Ed_ObjectAction(layer, (uint32_t)on, (uint32_t)act);
}

/* The Region palette in the palette window's place, min_w wide: [RegionBrushes]' Add (chosen, a drag on the map draws
 * a region, until it is clicked again or Escape), under it the map's regions by name. TODO: World Editor 1.29.2's
 * palette is a dialog resource of its own, not in its data; this arrangement is not compared. */
void Ed_RegionPalette(float min_w) {
    struct nk_context *nk = ed.nk;
    struct nk_style_window const *s = &nk->style.window;
    float const b = (float)ed.button;
    float const h = Ed_TitleH() + 2 * s->padding.y + 2 * s->border + b + Ed_ObjectListH() + 3 * s->spacing.y;
    edPalette_t const *pal = &ed.pal[PAL_REGION];
    struct nk_rect const r = nk_rect((float)ed.window.width - min_w, ED_MENU_H + ED_TOOLBAR_H, min_w, h);
    nk_flags const flags = NK_WINDOW_BORDER | NK_WINDOW_TITLE | Ed_BarFlags();
    if (nk_begin_titled(nk, "regions", Ed_Text(S_PALETTE_REGIONS), r, flags)) {
        nk_layout_row_static(nk, b, (int)b, 1);
        if (pal->count && Ed_PalButton(&pal->rows[0], edr.add)) edr.add = !edr.add, ed.sel.index = -1;
        Ed_ObjectList(LAYER_REGIONS);
    }
    nk_end(nk);
}

/* ------------------------------------------------------------------------------------------------ the mouse */

/* The last region drawn over a point of the map: the one on top. -1: none, or the layer is hidden. */
static int32_t Ed_RegionAt(float x, float y) {
    w3rFile_t const *w3r = Ed_Regions();
    for (uint32_t i = w3r && ed.layers[LAYER_REGIONS] ? ARRAY_COUNT(w3r->regions) : 0; i-- > 0;) {
        float const *r = w3r->regions[i].rect;
        if (x >= r[0] && x <= r[2] && y >= r[1] && y <= r[3]) return (int32_t)i;
    }
    return -1;
}

/* How far a window point is from a segment, in pixels. */
static float Ed_SegmentDist(float px, float py, float const a[2], float const b[2]) {
    float const dx = b[0] - a[0], dy = b[1] - a[1], len = dx * dx + dy * dy;
    float const t = len > 0 ? MAX(0.0f, MIN(1.0f, ((px - a[0]) * dx + (py - a[1]) * dy) / len)) : 0;
    return hypotf(px - a[0] - t * dx, py - a[1] - t * dy);
}

/* The sides of the selected region within ED_EDGE_GRAB of a window point, a bit per index of its rect: a corner
 * grabs two. Ed_GroundRect's corners run south-west, south-east, north-east, north-west. */
static uint32_t Ed_Edges(float x, float y) {
    static uint32_t const sides[4][2] = { { 3, 0 }, { 0, 1 }, { 1, 2 }, { 2, 3 } }; /* left, bottom, right, top */
    float pts[8];
    uint32_t mask = 0;
    if (ed.sel.layer != LAYER_REGIONS || ed.sel.index < 0) return 0;
    if (!Ed_GroundRect(Ed_Region(ed.sel.index)->rect, pts)) return 0;
    FOR_LOOP(k, 4) {
        float const d = Ed_SegmentDist(x, y, &pts[sides[k][0] * 2], &pts[sides[k][1] * 2]);
        mask |= d <= ED_EDGE_GRAB ? 1u << k : 0;
    }
    return mask;
}

/* The dragged region's rect from where the drag began and where the pointer is: moved by whole grid steps, or its
 * grabbed sides on the grid line nearest the pointer, at least a step from the side across. */
static void Ed_DragRect(float rect[4]) {
    FOR_LOOP(k, 4) {
        float const v = W3_RegionSnap(edr.to[k % 2]), g = W3_REGION_GRID;
        if (edr.grab == GRAB_MOVE) rect[k] = edr.from[k] + W3_RegionSnap(edr.to[k % 2] - edr.at[k % 2]);
        else if (edr.edges & 1u << k) rect[k] = k < 2 ? MIN(v, rect[k + 2] - g) : MAX(v, rect[k - 2] + g);
    }
}

/* The mouse on the map with the Region palette shown: with Add chosen a left press starts a region; without, a press on
 * a side of the selected region resizes it, one in a region selects it and moves it, one elsewhere pans. The drag ends
 * in Ed_ObjectEnd. */
static bool Ed_RegionEvent(SDL_Event const *e) {
    vec3_t hit;
    bool const drag = e->type == SDL_MOUSEMOTION && ed.drag == DRAG_OBJECT;
    if (drag && ed.re->TraceLocation(&ed.view, e->motion.x, e->motion.y, &hit)) {
        edr.to[0] = hit.x, edr.to[1] = hit.y;
        if (edr.grab != GRAB_NEW) Ed_DragRect(Ed_Region(ed.sel.index)->rect);
    }
    if (e->type != SDL_MOUSEBUTTONDOWN || e->button.button != SDL_BUTTON_LEFT) return false;
    if (!ed.re->TraceLocation(&ed.view, e->button.x, e->button.y, &hit)) return true;
    edr.at[0] = edr.to[0] = hit.x, edr.at[1] = edr.to[1] = hit.y;
    edr.edges = edr.add ? 0 : Ed_Edges(e->button.x, e->button.y);
    if (edr.add) edr.grab = GRAB_NEW, ed.sel.index = -1;
    else if (edr.edges) edr.grab = GRAB_EDGES;
    else if ((ed.sel = (edPick_t){ LAYER_REGIONS, Ed_RegionAt(hit.x, hit.y) }).index >= 0) edr.grab = GRAB_MOVE;
    else return ed.drag = DRAG_PAN, true;
    /* A double click in a region opens its properties, as one on a unit does, and starts no drag: the dialog takes
     * the release. It opened nothing before. TODO: from memory of World Editor, not measured in 1.29.2. */
    if (edr.grab == GRAB_MOVE && e->button.clicks >= 2) return edr.grab = GRAB_NONE, Ed_OpenRegion((uint32_t)ed.sel.index), true;
    if (edr.grab != GRAB_NEW) memcpy(edr.from, Ed_Region(ed.sel.index)->rect, sizeof(edr.from));
    ed.drag = DRAG_OBJECT;
    return true;
}

bool Ed_ObjectEvent(SDL_Event const *e) {
    if (edd.palette == PALETTE_REGIONS) return Ed_RegionEvent(e);
    return edd.palette == PALETTE_CAMERAS && Ed_CameraEvent(e);
}

/* A drag ended (ed_view.c's Ed_EndDrag): a drawn region is placed, one edit with World Editor's name, index and colour
 * (W3_NewRegion); a moved or resized one goes back where it was and the edit puts it where it is now. */
void Ed_ObjectEnd(void) {
    edGrab_t const grab = edr.grab;
    w3rRegion_t r;
    float rect[4];
    edr.grab = GRAB_NONE;
    if (grab == GRAB_CAMERA) return Ed_CameraEnd();
    if (grab == GRAB_NEW) {
        W3_RegionRect(edr.at, edr.to, rect);
        if (!W3_NewRegion(Ed_Regions(), edr.text[R_REGION], rect, &r))
            Ed_Fail(S_ERROR_SYSTEM, ed.doc.path, "out of memory for a region's name");
        else if (!Ed_Place(LAYER_REGIONS, &r)) W3_ReleaseRecord(W3F_W3R, &r);
        return;
    }
    w3rRegion_t *cur = Ed_Region(ed.sel.index);
    if (!memcmp(cur->rect, edr.from, sizeof(edr.from))) return;
    bool const ok = W3_CopyRegion(cur, &r);
    memcpy(cur->rect, edr.from, sizeof(edr.from));
    if (ok) Ed_Modify(LAYER_REGIONS, (uint32_t)ed.sel.index, &r);
    else Ed_Fail(S_ERROR_SYSTEM, ed.doc.path, "out of memory");
}

/* The region a drag with Add draws, outlined on the ground as it will be placed; the cameras' lines. */
void Ed_DrawObjects(struct nk_command_buffer *out) {
    uint8_t const *c = w3_region_color;
    float rect[4], pts[8];
    Ed_DrawCameras(out);
    if (ed.drag != DRAG_OBJECT || edr.grab != GRAB_NEW) return;
    W3_RegionRect(edr.at, edr.to, rect);
    if (Ed_GroundRect(rect, pts)) nk_stroke_polygon(out, pts, 4, ED_CAMERA_LINE, nk_rgba(c[2], c[1], c[0], 255));
}

/* ------------------------------------------------------------------------------------------------ the dialogs */

/* The next dialog part at p, lower by dy. */
void Ed_RegionPart(edRegionPart_t p, float dy) {
    struct nk_rect const r = Ed_Rect(p);
    Ed_Put(r.x, r.y + dy, r.w, r.h);
}

/* A label at part p, lower by dy, at least its text wide (World Editor's widths are for its narrower font) and a label
 * high when the part has no size. */
void Ed_RegionLabel(edRegionPart_t p, float dy, cstring_t text) {
    struct nk_rect const r = Ed_Rect(p);
    Ed_Put(r.x, r.y + dy, MAX(r.w, Ed_TextWidth(text)), r.h ? r.h : (float)ed.lay[LAY_LABEL].height);
    nk_label(ed.nk, text, NK_TEXT_LEFT);
}

/* Field i's number: the value it had when the field still shows what it first showed, so a value the text rounds keeps
 * its bits; else the number typed, or the old value, logged, when the text is none. */
float Ed_Number(uint32_t i, float old) {
    float v;
    if (!strcmp(edr.vals[i], edr.shown[i])) return old;
    if (sscanf(edr.vals[i], "%f", &v) == 1) return v;
    fprintf(stderr, "editor: \"%s\" is no number; the field keeps %g\n", edr.vals[i], old);
    return old;
}

/* A checkbox reaching to the right of the drop-down beside it, the drop-down greyed unless checked and it can be; the
 * row picked, else -1. */
static int32_t Ed_CheckMenu(edCheckMenu_t const *c) {
    struct nk_rect const r = Ed_Rect(c->check), m = Ed_Rect(c->menu);
    float const w = MAX(m.x + m.w - r.x, Ed_TextWidth(edr.text[c->text]) + ED_CHECK_W);
    nk_bool box = *c->on;
    if (!c->can) Ed_Grey(true);
    Ed_Put(r.x, r.y, w, (float)ed.lay[LAY_LABEL].height);
    if (nk_checkbox_label(ed.nk, edr.text[c->text], &box) && c->can) *c->on = box;
    if (c->can && !*c->on) Ed_Grey(true);
    int32_t const hit = Ed_Combo(m, c->names, c->count + (c->at < 0), c->at < 0 ? c->count : (uint32_t)c->at);
    if (!c->can || !*c->on) Ed_Grey(false);
    return c->can && *c->on && hit >= 0 && hit < (int32_t)c->count ? hit : -1;
}

/* The region the dialog's fields make of region r, its strings its own; false when they do not fit in memory. A typed
 * edge goes to the grid line nearest it, and left stays left of right. TODO: what World Editor 1.29.2 does with an edge
 * typed off the grid is not compared; every edge of the 1.29.2 maps' regions is on it. */
static bool Ed_RegionFields(w3rRegion_t const *r, w3sFile_t const *w3s, w3rRegion_t *n) {
    *n = *r;
    FOR_LOOP(k, 4) {
        float const v = Ed_Number(k, r->rect[k]);
        n->rect[k] = v == r->rect[k] ? v : W3_RegionSnap(v);
    }
    FOR_LOOP(k, 2) {
        float const lo = MIN(n->rect[k], n->rect[k + 2]), hi = MAX(n->rect[k], n->rect[k + 2]);
        if (memcmp(n->rect, r->rect, sizeof(n->rect))) n->rect[k] = lo, n->rect[k + 2] = MAX(hi, lo + W3_REGION_GRID);
    }
    memcpy(n->color, edr.color, sizeof(n->color));
    n->weather = !edr.weather ? 0 : edr.weather_at >= 0 ? edp.weather[edr.weather_at].value : r->weather;
    n->name = W3_StrDup(ed.name);
    n->sound = W3_StrDup(!edr.sound ? "" : edr.sound_at >= 0 ? w3s->sounds[edr.sound_at].name : r->sound);
    return n->name && n->sound;
}

static bool Ed_SameRegion(w3rRegion_t const *a, w3rRegion_t const *b) {
    return !memcmp(a->rect, b->rect, sizeof(a->rect)) && a->weather == b->weather && !memcmp(a->color, b->color, 4) &&
           !strcmp(Ed_Str(a->name), Ed_Str(b->name)) && !strcmp(Ed_Str(a->sound), Ed_Str(b->sound));
}

/* RegionPropsDialog's OK: a name another region has, or of spaces only, keeps the dialog up with World Editor's
 * warning; otherwise the fields are one edit, none when nothing changed. */
static void Ed_RegionOk(w3sFile_t const *w3s) {
    w3rRegion_t const *r = Ed_Region(edr.edit);
    w3rRegion_t n;
    if (!Ed_NameOk(LAYER_REGIONS, edr.edit, ed.name)) return;
    ed.dialog = DLG_NONE;
    if (!Ed_RegionFields(r, w3s, &n))
        return W3_ReleaseRecord(W3F_W3R, &n), Ed_Fail(S_ERROR_SYSTEM, ed.doc.path, "out of memory");
    if (Ed_SameRegion(&n, r)) return W3_ReleaseRecord(W3F_W3R, &n);
    Ed_Modify(LAYER_REGIONS, (uint32_t)edr.edit, &n);
}

/* RegionPropsDialog as WorldEditLayout.txt places it: RegionIcon, the name, the four edges, Edit Color with the colour
 * beside it (ColorDialog), the weather effect and the ambient sound, each a checkbox over its drop-down (the sound's
 * greyed, NOSOUNDS in it, when the map has none), then OK and Cancel. */
static void Ed_RegionDialog(void) {
    struct nk_context *nk = ed.nk;
    edRect_t const d = edr.parts[RP_DLG];
    w3MapFile_t const *f = W3Map_Find(&ed.doc.map, "war3map.w3s");
    w3sFile_t const *w3s = f ? f->data : NULL;
    uint32_t const ns = w3s ? ARRAY_COUNT(w3s->sounds) : 0;
    w3rRegion_t const *r = Ed_Region(edr.edit);
    cstring_t *names = malloc((MAX(ns, edp.num_weather) + 1) * sizeof(*names));
    char id[5] = "";
    if (!names) return Ed_Fail(S_ERROR_SYSTEM, ed.doc.path, "out of memory"), (void)(ed.dialog = DLG_NONE);
    bool const shown = Ed_DialogBegin("region", edr.text[R_REGIONPROPS], (float)d.w, (float)d.h);
    if (shown) {
        Ed_RegionPart(RP_ICON, 0), nk_image(nk, nk_image_id((int)edr.icon_gl));
        Ed_RegionPart(RP_NAME, 0), nk_edit_string_zero_terminated(nk, NK_EDIT_FIELD, ed.name, sizeof(ed.name), NULL);
        FOR_LOOP(i, 4) {
            Ed_RegionLabel(ed_region_edges[i].label, 0, edr.text[ed_region_edges[i].text]);
            Ed_RegionPart(ed_region_edges[i].edit, 0);
            char *val = edr.vals[ed_region_edges[i].side];
            nk_edit_string_zero_terminated(nk, NK_EDIT_FIELD, val, ED_FIELD, nk_filter_float);
        }
        Ed_RegionPart(RP_COLOR_BUTTON, 0);
        if (nk_button_label(nk, edr.text[R_EDITCOLOR])) {
            FOR_LOOP(c, 3) snprintf(edr.rgb[c], ED_FIELD, "%u", edr.color[ed_channels[c].byte]);
            ed.dialog = DLG_COLOR;
        }
        struct nk_color const color = nk_rgba(edr.color[2], edr.color[1], edr.color[0], 255);
        nk_fill_rect(nk_window_get_canvas(nk), Ed_Screen(RP_COLOR_IMAGE), 0, color);
        FOR_LOOP(w, edp.num_weather) names[w] = edp.weather[w].name;
        snprintf(id, sizeof(id), "%.4s", (char const *)&r->weather), names[edp.num_weather] = id;
        edCheckMenu_t const weather = { .check = RP_WEATHER_CHECK, .menu = RP_WEATHER_MENU, .text = R_HASWEATHER,
            .on = &edr.weather, .can = edp.num_weather > 0, .names = names, .count = edp.num_weather,
            .at = edr.weather_at };
        int32_t hit = Ed_CheckMenu(&weather);
        if (hit >= 0) edr.weather_at = hit;
        FOR_LOOP(s, ns) names[s] = Ed_Str(w3s->sounds[s].name);
        names[ns] = ns ? Ed_Str(r->sound) : edr.text[R_NOSOUNDS];
        edCheckMenu_t const sound = { .check = RP_SOUND_CHECK, .menu = RP_SOUND_MENU, .text = R_HASSOUND,
            .on = &edr.sound, .can = ns > 0, .names = names, .count = ns, .at = ns ? edr.sound_at : -1 };
        hit = Ed_CheckMenu(&sound);
        if (hit >= 0) edr.sound_at = hit;
        hit = Ed_Buttons((float)d.w, (float)d.h, (edString_t[]){ S_OK, S_CANCEL }, 2);
        if (hit == 1) ed.dialog = DLG_NONE;
        else if (hit == 0) Ed_RegionOk(w3s);
    }
    Ed_DialogEnd(shown);
    free(names);
}

/* ColorDialog over RegionPropsDialog: the colour in ColorBox, red, green and blue fields from 0 to 255; OK takes them
 * into the dialog's colour, either button goes back to it. TODO: its Menu of named colours is not made yet, and
 * whether World Editor 1.29.2's Edit Color opens this dialog or Windows' colour chooser is not compared. */
static void Ed_ColorDialog(void) {
    struct nk_context *nk = ed.nk;
    edRect_t const d = edr.parts[CD_DLG];
    uint8_t rgb[3];
    bool const shown = Ed_DialogBegin("color", edr.text[R_CHOOSECOLOR], (float)d.w, (float)d.h);
    if (shown) {
        FOR_LOOP(c, 3) {
            Ed_RegionLabel(ed_channels[c].label, 0, edr.text[ed_channels[c].text]);
            Ed_RegionPart(ed_channels[c].edit, 0);
            nk_edit_string_zero_terminated(nk, NK_EDIT_FIELD, edr.rgb[c], ED_FIELD, nk_filter_decimal);
            rgb[c] = (uint8_t)MAX(0, MIN(255, atoi(edr.rgb[c])));
        }
        nk_fill_rect(nk_window_get_canvas(nk), Ed_Screen(CD_BOX), 0, nk_rgba(rgb[0], rgb[1], rgb[2], 255));
        int const hit = Ed_Buttons((float)d.w, (float)d.h, (edString_t[]){ S_OK, S_CANCEL }, 2);
        FOR_LOOP(c, hit == 0 ? 3 : 0) edr.color[ed_channels[c].byte] = rgb[c];
        if (hit >= 0) ed.dialog = DLG_REGION;
    }
    Ed_DialogEnd(shown);
}

/* The rename: a copy of the record with the new name, one edit; none when the name is the same. */
static void Ed_Rename(void) {
    union { w3rRegion_t region; w3cCamera_t camera; } n;
    edLayer_t const layer = edr.layer;
    uint8_t const *rec = Ed_List(layer)->recs + (uint32_t)edr.edit * ed_places[layer].size;
    char **name = (char **)((uint8_t *)&n + Ed_Kind(layer)->name);
    ed.dialog = DLG_NONE;
    if (!strcmp(Ed_Str(*Ed_Name(layer, (uint32_t)edr.edit)), ed.name)) return;
    bool ok = layer == LAYER_CAMERAS ? W3_CopyCamera((w3cCamera_t const *)rec, &n.camera)
                                     : W3_CopyRegion((w3rRegion_t const *)rec, &n.region);
    if (ok) free(*name), ok = (*name = W3_StrDup(ed.name)) != NULL;
    if (ok) return Ed_Modify(layer, (uint32_t)edr.edit, &n);
    W3_ReleaseRecord(ed_places[layer].kind, &n);
    Ed_Fail(S_ERROR_SYSTEM, ed.doc.path, "out of memory");
}

/* World Editor's rename: [StringDialog] with ENTERREGIONNAME or ENTERCAMERANAME over the name, then OK and Cancel; a
 * name another region (camera) has, or of spaces only, keeps it up with World Editor's warning on the status bar. */
static void Ed_RenameDialog(void) {
    edLayout_t const *s = &ed.lay[LAY_STRING];
    edObjectKind_t const *k = Ed_Kind(edr.layer);
    float const w = (float)s->dlg[0], h = (float)(s->dlg[1] + s->msg_inc);
    bool const shown = Ed_DialogBegin("rename", edr.text[k->menu[2]], w, h);
    if (shown) {
        Ed_Put((float)s->msg_pos[0], (float)s->msg_pos[1], (float)s->msg_size[0], (float)s->msg_size[1]);
        nk_label(ed.nk, edr.text[k->enter], NK_TEXT_LEFT);
        bool const enter = Ed_NameField((float)s->msg_inc);
        int const hit = Ed_Buttons(w, h, (edString_t[]){ S_OK, S_CANCEL }, 2);
        if (hit == 1) ed.dialog = DLG_NONE;
        else if ((enter || hit == 0) && Ed_NameOk(edr.layer, edr.edit, ed.name)) Ed_Rename();
    }
    Ed_DialogEnd(shown);
}

/* The dialog that is up, one of the palettes' (ed_ui.c's Ed_UIFrame). */
void Ed_ObjectFrame(void) {
    if (ed.dialog == DLG_REGION) Ed_RegionDialog();
    else if (ed.dialog == DLG_CAMERA) Ed_CameraDialog();
    else if (ed.dialog == DLG_COLOR) Ed_ColorDialog();
    else if (ed.dialog == DLG_RENAME) Ed_RenameDialog();
}
