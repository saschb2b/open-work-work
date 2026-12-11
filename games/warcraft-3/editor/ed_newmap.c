/*
 * ed_newmap.c - File > New Map (docs/editor/new-map.md): World Editor's Create New Map dialog as
 * UI\WorldEditLayout.txt's [NewMapDialog] places it and its strings name it. The map's width and height go from
 * [WorldEditMisc]'s smallest size to its largest; the playable area inside the camera margins and its [MapSizes] name
 * follow them; the tileset's menu
 * and its tiles choose the initial tile, then the initial cliff level, the water over it and the random height field.
 * OK builds the map (w3_newmap.c), writes it as Maps\Test\<WESTRING_UNTITLED> in the user's folder, where the renderer
 * reads it, and opens it as an untitled document: its history is empty, it is unchanged, and Save asks for a name.
 * File > New Map asks the save-changes question first when the open map has changed (ed_ui.c's Ed_Ask).
 */
#include "ed_newmap.h"
#include "ed_props.h"
#include "ed_minimap.h"
#include "ed_mapscript.h"
#include "ed_unit.h"
#include <stdlib.h>

#define ED_NM_SIZES 32  // entries a size menu holds at most: 1.29.2's 32 to 480 by 32 are 15
#define ED_NM_NUMBER 12 // bytes; a number as the dialog shows it, in decimal
#define ED_NM_LAYER 2   // cliff layer Initial Cliff Level starts at: ground zero, the margins' layer in 45 of the 187
                        // maps, the most common. TODO: World Editor's default and its menu's range are in its code
_Static_assert(ED_CELL_IDS == W3_CELL_IDS, "[TerrainCellRarity] has one weight per cell id");

static cstring_t const ed_nm_parts[NM_COUNT] = {
    [NM_DLG] = "Dlg",
    [NM_SIZE_LABEL] = "SizeLabel",
    [NM_SIZEX_LABEL] = "SizeXLabel",
    [NM_SIZEX] = "SizeXMenu",
    [NM_SIZEY_LABEL] = "SizeYLabel",
    [NM_SIZEY] = "SizeYMenu",
    [NM_PLAY_LABEL] = "PlaySizeLabel",
    [NM_PLAYX_LABEL] = "PlaySizeXLabel",
    [NM_PLAYX] = "PlaySizeX",
    [NM_PLAYY_LABEL] = "PlaySizeYLabel",
    [NM_PLAYY] = "PlaySizeY",
    [NM_DESC_LABEL] = "SizeDescLabel",
    [NM_DESC] = "SizeDesc",
    [NM_TILE_LABEL] = "TileSetLabel",
    [NM_TILE_PAL] = "TileSetPal",
    [NM_TILESET] = "TileSetMenu",
    [NM_TILE_NAME] = "TexName",
    [NM_CLIFF_LABEL] = "CliffLabel",
    [NM_CLIFF] = "CliffMenu",
    [NM_WATER_LABEL] = "WaterLabel",
    [NM_WATER_NAME] = "WaterName",
    [NM_WATER_PAL] = "WaterPal",
    [NM_RANDOM] = "RandHeight",
};

static cstring_t const ed_nm_keys[N_COUNT] = {
    [N_TITLE] = "WESTRING_CREATENEWLEVEL",
    [N_SIZE] = "WESTRING_NEWMAP_SIZE",
    [N_SIZEX] = "WESTRING_NEWMAP_SIZEX",
    [N_SIZEY] = "WESTRING_NEWMAP_SIZEY",
    [N_PLAYSIZE] = "WESTRING_NEWMAP_PLAYSIZE",
    [N_PLAYSIZEX] = "WESTRING_NEWMAP_PLAYSIZEX",
    [N_PLAYSIZEY] = "WESTRING_NEWMAP_PLAYSIZEY",
    [N_SIZEDESC] = "WESTRING_NEWMAP_SIZEDESC",
    [N_DEFTILE] = "WESTRING_NEWMAP_DEFTILE",
    [N_DEFCLIFF] = "WESTRING_NEWMAP_DEFCLIFF",
    [N_DEFWATER] = "WESTRING_NEWMAP_DEFWATER",
    [N_RANDOM] = "WESTRING_RANDOMHEIGHT",
    [N_NONE] = "WESTRING_NONE",
    [N_SHALLOW] = "WESTRING_SHALLOWWATER",
    [N_DEEP] = "WESTRING_DEEPWATER",
    [N_UNTITLED] = "WESTRING_UNTITLED",
    [N_MAPNAME] = "WESTRING_DEFAULT_MAPNAME",
    [N_MAPSUGGESTED] = "WESTRING_DEFAULT_MAPSUGGESTEDPLAYERS",
    [N_MAPDESC] = "WESTRING_DEFAULT_MAPDESC",
    [N_MAPAUTHOR] = "WESTRING_DEFAULT_MAPAUTHOR",
    [N_PLAYER] = "WESTRING_PLAYER",
    [N_FORCE] = "WESTRING_FORCE",
};

/* The water choices' names and the Apply Cliff buttons ([MiscBrushes] ShallowWater, DeepWater) that show them. */
static struct { edNewString_t name; edBrush_t brush; } const ed_nm_water[W3_WATER_COUNT] = {
    [W3_WATER_NONE] = { N_NONE, BRUSH_COUNT },
    [W3_WATER_SHALLOW] = { N_SHALLOW, BRUSH_SHALLOW_WATER },
    [W3_WATER_DEEP] = { N_DEEP, BRUSH_DEEP_WATER },
};

edNewData_t ednm;

/* The dialog's choices while it is up: the size in tiles, the [TileSets] row and the tile of its list, the cliff
 * level, the water and the random height field. */
static struct {
    uint32_t w, h, set, tile, layer;
    w3Water_t water;
    bool random;
} ed_nm;

/* [WorldEditMisc]'s sizes and tileset; what the file lacks is logged and stays 0, which leaves the menus empty. */
static void Ed_NewMapMisc(stbIniCache_t const *ini) {
    cstring_t const size = Stb_IniCacheFind(ini, "WorldEditMisc", "DefaultMapSize");
    cstring_t const min = Stb_IniCacheFind(ini, "WorldEditMisc", "MinimumMapSize");
    cstring_t const max = Stb_IniCacheFind(ini, "WorldEditMisc", "MaximumMapSize");
    cstring_t const set = Stb_IniCacheFind(ini, "WorldEditMisc", "DefaultTileset");
    if (!size || sscanf(size, "%u , %u", &ednm.size[0], &ednm.size[1]) != 2 || !min || !max || !set || !set[0])
        fprintf(stderr, "editor: UI\\WorldEditData.txt's [WorldEditMisc] lacks DefaultMapSize W,H, MinimumMapSize, "
                "MaximumMapSize or DefaultTileset\n");
    ednm.min = min ? (uint32_t)atoi(min) : 0, ednm.max = max ? (uint32_t)atoi(max) : 0;
    ednm.tileset = set ? (uint8_t)set[0] : 0;
}

/* Everything the dialog shows from World Editor's data; called with the strings open (ed_we.c's Ed_LoadStrings). */
void Ed_LoadNewMap(stbIniCache_t const *strings) {
    char *layout = Ed_ReadText("UI\\WorldEditLayout.txt"), *data = Ed_ReadText("UI\\WorldEditData.txt");
    stbIniCache_t ini = { 0 };
    memset(&ednm, 0, sizeof(ednm));
    FOR_LOOP(s, N_COUNT) Ed_Resolve(strings, ed_nm_keys[s], ednm.text[s]);
    if (layout && Stb_IniCacheLoadBuffer(&ini, layout)) {
        FOR_LOOP(p, NM_COUNT) Ed_ReadPart(&ini, "NewMapDialog", ed_nm_parts[p], &ednm.parts[p]);
        Stb_IniCacheFree(&ini);
    }
    if (data && Stb_IniCacheLoadBuffer(&ini, data)) Ed_NewMapMisc(&ini), Stb_IniCacheFree(&ini);
    free(layout), free(data);
}

static uint32_t Ed_NewMapRow(uint8_t id) {
    FOR_LOOP(i, ed.num_tilesets) if (ed.tilesets[i].id == id) return i;
    fprintf(stderr, "editor: [TileSets] has no tileset %c, [WorldEditMisc]'s DefaultTileset\n", id ? id : '?');
    return 0;
}

/* The dialog with World Editor's choices: [WorldEditMisc]'s size and tileset, its first tile, ground zero, no water,
 * no random heights. TODO: World Editor 1.29.2 is not compared for the tile it starts on, nor for whether it keeps
 * the last map's choices. */
void Ed_NewMapDialog(void) {
    ed_nm.w = ednm.size[0], ed_nm.h = ednm.size[1], ed_nm.set = Ed_NewMapRow(ednm.tileset), ed_nm.tile = 0;
    ed_nm.layer = ED_NM_LAYER, ed_nm.water = W3_WATER_NONE, ed_nm.random = false;
    ed.dialog = DLG_NEWMAP;
}

/* File > New Map and its toolbar button: the save-changes question, then the dialog. */
void Ed_CmdNewMap(void) { Ed_Ask(AFTER_NEW); }

static struct nk_rect Ed_NmRect(edNewPart_t p) {
    edRect_t const *r = &ednm.parts[p];
    return nk_rect((float)r->x, (float)r->y, (float)r->w, (float)r->h);
}

static void Ed_NmLabel(edNewPart_t p, cstring_t text) {
    struct nk_rect const r = Ed_NmRect(p);
    Ed_Put(r.x, r.y, r.w, r.h);
    nk_label(ed.nk, text, NK_TEXT_LEFT);
}

/* The cliff type the initial tile stands on: the first of the tileset's whose CliffTypes.slk groundTile is the tile, as
 * the margins of 104 of the 187 maps hold it; the list's first for a tile no cliff type lays. TODO: World Editor's
 * choice for such a tile (Lgrd, Ygsb) is not compared. */
static uint32_t Ed_NewMapCliff(edWork_t const *list, uint32_t tile) {
    FOR_LOOP(i, list->num_cliffs) FOR_EACH_ARRAY(edButton_t, c, ed.cliffs)
        if (c->value == list->cliffs[i] && c->ground == tile) return i;
    return 0;
}

/* OK: the map, written where the renderer reads it and opened untitled. What fails is World Editor's error on the
 * status bar and the dialog stays. */
static void Ed_NewMapOK(edWork_t const *list) {
    bool const tft = atoi(ed.ei.CvarString("fs_expansion", "0"));
    cstring_t const ext = tft ? "w3x" : "w3m";
    w3PathTables_t *path;
    w3ShadowTables_t *shades;
    w3MinimapTables_t *mini = Ed_MinimapTables();
    w3MapDoc_t map;
    PATHSTR game, disk;
    char err[160] = "";
    Ed_PathSets(&path, &shades);
    snprintf(game, sizeof(game), "Maps\\Test\\%s.%s", ednm.text[N_UNTITLED], ext);
    if (!path || !shades || !mini) {
        Ed_Fail(S_ERROR_SYSTEM, game, "the game data lacks a table its pathing, shadows or minimap is built from");
        return;
    }
    w3NewMap_t in = { .width = ed_nm.w, .height = ed_nm.h, .tileset = list->tileset, .grounds = list->grounds,
                      .cliffs = list->cliffs, .tile = ed_nm.tile, .layer = ed_nm.layer, .water = ed_nm.water,
                      .random = ed_nm.random, .tft = tft, .seed = ed.time, .rarity = ed.rarity, .path = path,
                      .shadows = shades, .minimap = mini,
                      .texts = { ednm.text[N_MAPNAME], ednm.text[N_MAPSUGGESTED], ednm.text[N_MAPDESC],
                                 ednm.text[N_MAPAUTHOR], ednm.text[N_PLAYER], ednm.text[N_FORCE] } };
    ARRAY_COUNT(in.grounds) = MIN(list->num_grounds, ED_MAX_TILES), ARRAY_COUNT(in.cliffs) = list->num_cliffs;
    in.cliff = Ed_NewMapCliff(list, list->grounds[ed_nm.tile]);
    memcpy(in.margins, w3_new_margins, sizeof(in.margins));
    w3Triggers_t triggers; /* World Editor's default triggers; without its data the map gets none, logged */
    if (Ed_MapScriptTriggers(tft, &triggers)) in.triggers = &triggers;
    w3UnitSite_t site = { 0 }; /* player 1's start location; without its data the map has none, logged */
    if (W3_UnitSiteOf(&edu.tables, W3_START_LOCATION, &site)) in.start = &site;
    else fprintf(stderr, "editor: the unit tables lack the start location; the new map's player 1 gets none\n");
    bool const made = W3_NewMap(&in, &map, err, sizeof(err));
    W3_FreeTriggers(&triggers);
    if (!made) {
        Ed_Fail(S_ERROR_SYSTEM, game, "%s", err);
        return;
    }
    bool const ok = ed.ei.FS_UserMapPath(game, disk, sizeof(disk)) && W3Map_Save(&map, disk, err, sizeof(err));
    W3Map_Free(&map);
    if (!ok) {
        Ed_Fail(S_ERROR_CANTSAVE, game, "%s", err[0] ? err : "no folder of the user's for it");
        return;
    }
    ed.dialog = DLG_NONE;
    if (!Ed_OpenFile(game, disk)) return;
    snprintf(ed.doc.path, sizeof(ed.doc.path), "Maps\\%s.%s", ednm.text[N_UNTITLED], ext), ed.doc.disk[0] = '\0';
}

/* The tileset's menu at the palette's top, the chosen tile's name below it, then the tile buttons, as many to a line
 * as fit. TODO: World Editor 1.29.2's palette is not compared; TileSetMenu and TexName have no _Pos and are read as
 * stacked at the palette's top left. */
static void Ed_NewMapTiles(edWork_t const *list, cstring_t const *sets) {
    struct nk_rect const pal = Ed_NmRect(NM_TILE_PAL), menu = Ed_NmRect(NM_TILESET), name = Ed_NmRect(NM_TILE_NAME);
    float const b = (float)ed.button, top = pal.y + menu.h + name.h;
    uint32_t const per = b > 0 ? MAX(1, (uint32_t)(pal.w / b)) : 1;
    int32_t const set = Ed_Combo(nk_rect(pal.x, pal.y, menu.w, menu.h), sets, ed.num_tilesets, ed_nm.set);
    edButton_t const *tile = Ed_TileButton(list->grounds[ed_nm.tile]);
    Ed_Put(pal.x, pal.y + menu.h, name.w, name.h);
    nk_label(ed.nk, tile ? tile->text : "", NK_TEXT_LEFT);
    FOR_LOOP(i, MIN(list->num_grounds, ED_MAX_TILES)) {
        edButton_t const *row = Ed_TileButton(list->grounds[i]), none = { 0 };
        Ed_Put(pal.x + (float)(i % per) * b, top + (float)(i / per) * b, b, b);
        if (Ed_PalButton(row ? row : &none, i == ed_nm.tile)) ed_nm.tile = i;
    }
    if (set >= 0 && (uint32_t)set != ed_nm.set) ed_nm.set = (uint32_t)set, ed_nm.tile = 0;
}

/* The water's name and its palette: Shallow Water and Deep Water as Apply Cliff shows them; a click on the chosen one
 * goes back to none. TODO: World Editor 1.29.2's water palette is not compared: whether None is a button of its own. */
static void Ed_NewMapWater(void) {
    struct nk_rect const at = Ed_NmRect(NM_WATER_PAL);
    float const b = (float)ed.button;
    uint32_t n = 0;
    Ed_NmLabel(NM_WATER_NAME, ednm.text[ed_nm_water[ed_nm.water].name]);
    FOR_LOOP(w, W3_WATER_COUNT) FOR_LOOP(i, ed.pal[PAL_CLIFF].count) {
        if (ed.pal[PAL_CLIFF].rows[i].value != (uint32_t)ed_nm_water[w].brush) continue;
        Ed_Put(at.x + (float)n++ * b, at.y, b, b);
        if (Ed_PalButton(&ed.pal[PAL_CLIFF].rows[i], ed_nm.water == w))
            ed_nm.water = ed_nm.water == w ? W3_WATER_NONE : (w3Water_t)w;
    }
}

/* A size menu: the sizes from [WorldEditMisc]'s smallest to its largest, by the smallest (every 1.29.2 map's sides
 * are whole 32s; TODO: World Editor's own steps are not compared). */
static void Ed_NewMapSize(edNewPart_t p, uint32_t *value) {
    char text[ED_NM_SIZES][ED_NM_NUMBER];
    cstring_t names[ED_NM_SIZES];
    uint32_t const n = ednm.min ? MIN(ednm.max / ednm.min, ED_NM_SIZES) : 0;
    FOR_LOOP(i, n) snprintf(text[i], sizeof(text[i]), "%u", (i + 1) * ednm.min), names[i] = text[i];
    int32_t const hit = Ed_Combo(Ed_NmRect(p), names, n, ednm.min ? *value / ednm.min - 1 : 0);
    if (hit >= 0) *value = ((uint32_t)hit + 1) * ednm.min;
}

/* The editor started without a map: New Map's map of World Editor's choices without its dialog, as World Editor starts
 * on one while its preference says so (WESTRING_NEWMAPONSTARTUP, "Create a new map on start-up"); here the cvar
 * ed_new_map_on_start, which the shipped config.cfg sets. What fails is on the status bar, the editor without a map. */
void Ed_NewMapStart(void) {
    edWork_t list;
    if (!atoi(ed.ei.CvarString("ed_new_map_on_start", "0"))) return;
    Ed_NewMapDialog();
    Ed_Standard(ed_nm.set < ed.num_tilesets ? ed.tilesets[ed_nm.set].id : 0, &list);
    ed.dialog = DLG_NONE;
    if (list.num_grounds) Ed_NewMapOK(&list);
    else Ed_Fail(S_ERROR_SYSTEM, "[TileSets]", "the tables give the default tileset no ground tiles");
}

/* Programmatic new map creation (ed_ai_terrain.c's ed_newmap): validates bounds and tileset, then runs Ed_NewMapOK. */
bool Ed_NewMapCreate(uint32_t w, uint32_t h, uint8_t tileset, uint32_t layer, w3Water_t water) {
    edWork_t list;
    if (!ednm.min || w < ednm.min || w > ednm.max || h < ednm.min || h > ednm.max || w % ednm.min || h % ednm.min)
        return false;
    uint32_t row = ed.num_tilesets;
    FOR_LOOP(i, ed.num_tilesets) if (ed.tilesets[i].id == tileset) row = i;
    if (row >= ed.num_tilesets || layer > ED_MAX_LAYER || water >= W3_WATER_COUNT) return false;
    Ed_Standard(tileset, &list);
    if (!list.num_grounds) return false;
    ed_nm.w = w, ed_nm.h = h, ed_nm.set = row, ed_nm.tile = 0, ed_nm.layer = layer, ed_nm.water = water;
    ed_nm.random = false;
    Ed_NewMapOK(&list);
    return ed.doc.open;
}

void Ed_NewMapFrame(void) {
    struct nk_context *nk = ed.nk;
    edRect_t const *d = &ednm.parts[NM_DLG];
    float const w = (float)d->w, h = (float)d->h;
    int32_t const play[2] = { (int32_t)ed_nm.w - w3_new_margins[0] - w3_new_margins[1],
                              (int32_t)ed_nm.h - w3_new_margins[2] - w3_new_margins[3] };
    char px[ED_NM_NUMBER], py[ED_NM_NUMBER], levels[ED_MAX_LAYER + 1][ED_NM_NUMBER];
    cstring_t sets[ED_MAX_TILESETS], lv[ED_MAX_LAYER + 1];
    edWork_t list;
    Ed_Standard(ed_nm.set < ed.num_tilesets ? ed.tilesets[ed_nm.set].id : 0, &list);
    FOR_LOOP(i, ed.num_tilesets) sets[i] = ed.tilesets[i].name;
    FOR_LOOP(i, ED_MAX_LAYER + 1) snprintf(levels[i], sizeof(levels[i]), "%u", i), lv[i] = levels[i];
    snprintf(px, sizeof(px), "%d", play[0]), snprintf(py, sizeof(py), "%d", play[1]);
    bool const shown = Ed_DialogBegin("newmap", ednm.text[N_TITLE], w, h);
    if (shown) {
        Ed_NmLabel(NM_SIZE_LABEL, ednm.text[N_SIZE]);
        Ed_NmLabel(NM_SIZEX_LABEL, ednm.text[N_SIZEX]), Ed_NewMapSize(NM_SIZEX, &ed_nm.w);
        Ed_NmLabel(NM_SIZEY_LABEL, ednm.text[N_SIZEY]), Ed_NewMapSize(NM_SIZEY, &ed_nm.h);
        Ed_NmLabel(NM_PLAY_LABEL, ednm.text[N_PLAYSIZE]);
        Ed_NmLabel(NM_PLAYX_LABEL, ednm.text[N_PLAYSIZEX]), Ed_NmLabel(NM_PLAYX, px);
        Ed_NmLabel(NM_PLAYY_LABEL, ednm.text[N_PLAYSIZEY]), Ed_NmLabel(NM_PLAYY, py);
        Ed_NmLabel(NM_DESC_LABEL, ednm.text[N_SIZEDESC]);
        Ed_NmLabel(NM_DESC, Ed_SizeName((uint32_t)MAX(play[0], 0) * (uint32_t)MAX(play[1], 0)));
        Ed_NmLabel(NM_TILE_LABEL, ednm.text[N_DEFTILE]);
        if (list.num_grounds) Ed_NewMapTiles(&list, sets);
        Ed_NmLabel(NM_CLIFF_LABEL, ednm.text[N_DEFCLIFF]);
        int32_t const level = Ed_Combo(Ed_NmRect(NM_CLIFF), lv, ED_MAX_LAYER + 1, ed_nm.layer);
        if (level >= 0) ed_nm.layer = (uint32_t)level;
        Ed_NmLabel(NM_WATER_LABEL, ednm.text[N_DEFWATER]);
        Ed_NewMapWater();
        struct nk_rect const r = Ed_NmRect(NM_RANDOM);
        Ed_Put(r.x, r.y, Ed_TextWidth(ednm.text[N_RANDOM]) + ED_CHECK_W, (float)ed.lay[LAY_LABEL].height);
        nk_checkbox_label(nk, ednm.text[N_RANDOM], &ed_nm.random);
        int const hit = Ed_Buttons(w, h, (edString_t[]){ S_OK, S_CANCEL }, 2);
        if (hit == 0 && list.num_grounds) Ed_NewMapOK(&list);
        else if (hit == 0)
            Ed_Fail(S_ERROR_SYSTEM, ed_nm.set < ed.num_tilesets ? sets[ed_nm.set] : "[TileSets]",
                    "the tables give the tileset no ground tiles");
        else if (hit == 1) ed.dialog = DLG_NONE;
    }
    Ed_DialogEnd(shown);
}
