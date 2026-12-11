/*
 * test_editor_newmap.c - File > New Map (games/warcraft-3/editor/ed_newmap.c, games/warcraft-3/common/w3_newmap.c,
 * docs/editor/new-map.md) with test_editor.h's hand. The fixture data (resources-src/EditorData) gives Reign of Chaos
 * [WorldEditMisc] DefaultMapSize 64,32 with sizes 32 to 128 and tileset L, the second [TileSets] row, and The Frozen
 * Throne 32,64 with sizes 32 to 96 and tileset N; [NewMapDialog] numbers of each edition's own; New Map's toolbar icon
 * Editor-Toolbar-NewMap-R and -X. Terrain.slk lists L's tiles Ldrt, Lgrs and Lrok and N's Ndrt and Nsnw; CliffTypes.slk
 * CLdi on Ldrt, CLgr on Lgrs (the other way round in The Frozen Throne) and CNdi on Ndrt. The Frozen Throne's
 * [MiscBrushes] has no ShallowWater, so its water palette is Deep Water alone.
 */
#include <stdlib.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/common/war3map_vertices.h"
#include "games/warcraft-3/common/w3_props.h"
#include "games/warcraft-3/editor/ed_newmap.h"

#define TN_TEXTS 4 // edition texts TN_T keeps at once: a step names at most this many

/* The edition a test runs in: its fs_expansion, the letter its strings end in, a new map's extension; the tile the
 * mouse test picks (its icon, its index in the tileset's list, its name) and the cliff type that comes with it. */
static struct {
    cstring_t expansion;
    char tag;
    cstring_t ext, icon;
    uint32_t tile, cliff, flags;
    cstring_t tile_name, first_name; /* the picked tile's name, the tileset's first tile's */
} const tn_editions[] = {
    { "0", 'R', "w3m", "Lords_Grass", 1, 1, 0x8814, "Gras-R", "Erde-R" },         /* Lgrs: CLgr lays it */
    { "1", 'X', "w3x", "North_Snow", 1, 0, 0xC814, "Schnee-X", "Dunkle Erde-X" }, /* Nsnw: none lays it, CNdi */
};

static uint32_t tn_ed; /* the edition of the running mouse test */

/* A fixture text of the running edition: text with each # the edition's letter. */
static cstring_t TN_T(cstring_t text) {
    static char out[TN_TEXTS][ED_MAX_STRING];
    static uint32_t next;
    char *s = out[next++ % TN_TEXTS], *at = s;
    snprintf(s, ED_MAX_STRING, "%s", text);
    while ((at = strchr(at, '#'))) *at = tn_editions[tn_ed].tag;
    return s;
}

/* A new map's game path below Maps (or Maps\Test, where OK writes it): WESTRING_UNTITLED and the edition's
 * extension. */
static cstring_t TN_Path(cstring_t dir) {
    static char path[2][MAX_PATHLEN];
    static uint32_t next;
    char *s = path[next++ % 2];
    snprintf(s, MAX_PATHLEN, "%s\\Unbezeichnet-%c.%s", dir, tn_editions[tn_ed].tag, tn_editions[tn_ed].ext);
    return s;
}

/* What World Editor's data gives New Map in each edition: [NewMapDialog]'s parts (TileSetMenu has a size only,
 * WaterPal a position only), its strings with their mnemonics taken out and a key naming another followed
 * (WESTRING_DEFAULT_MAPAUTHOR is WESTRING_UNKNOWN), [WorldEditMisc]'s sizes and tileset, the File menu's and the
 * toolbar's strings. */
TEST(editor, new_map_data_follows_the_edition) {
    TE_Begin(NULL);
    editorExport_t const ex = GetEditorAPI(&te_import);
    T_ASSERT(ex.Init(NULL));
    T_ASSERT(ednm.parts[NM_DLG].w == 404 && ednm.parts[NM_DLG].h == 305);
    T_ASSERT(ednm.parts[NM_SIZEX].x == 55 && ednm.parts[NM_SIZEX].y == 24 && ednm.parts[NM_SIZEX].w == 47);
    T_ASSERT(ednm.parts[NM_TILESET].w == 152 && ednm.parts[NM_TILESET].h == 19 && ednm.parts[NM_TILESET].x == 0);
    T_ASSERT(ednm.parts[NM_WATER_PAL].x == 203 && ednm.parts[NM_WATER_PAL].y == 168 && !ednm.parts[NM_WATER_PAL].w);
    T_ASSERT(ednm.parts[NM_RANDOM].y == 210 && ednm.parts[NM_TILE_PAL].h == 152);
    T_STREQ(ednm.text[N_TITLE], "Neue Karte erzeugen-R");
    T_STREQ(ednm.text[N_SIZEX], "Breite-R");
    T_STREQ(ednm.text[N_DEFCLIFF], "Start-Klippenstufe-R");
    T_STREQ(ednm.text[N_MAPAUTHOR], "Unbekannt-R");
    T_STREQ(ednm.text[N_MAPNAME], "Noch eine Testkarte-R");
    T_STREQ(ednm.text[N_FORCE], "Streitmacht-R");
    T_STREQ(ednm.text[N_UNTITLED], "Unbezeichnet-R");
    T_ASSERT(ednm.size[0] == 64 && ednm.size[1] == 32 && ednm.min == 32 && ednm.max == 128 && ednm.tileset == 'L');
    T_STREQ(Ed_Text(S_MENU_NEW), "Neue Karte-R ...");
    T_STREQ(Ed_Text(S_TOOLBAR_NEW), "Neue Karte-R");
    ex.Shutdown();

    Cvar_Set("fs_expansion", "1");
    T_ASSERT(ex.Init(NULL));
    T_ASSERT(ednm.parts[NM_DLG].w == 412 && ednm.parts[NM_DLG].h == 309 && ednm.parts[NM_SIZEX].w == 49);
    T_ASSERT(ednm.parts[NM_RANDOM].x == 207 && ednm.parts[NM_RANDOM].y == 214);
    T_STREQ(ednm.text[N_TITLE], "Neue Karte erzeugen-X");
    T_STREQ(ednm.text[N_MAPAUTHOR], "Unbekannt-X");
    T_ASSERT(ednm.size[0] == 32 && ednm.size[1] == 64 && ednm.min == 32 && ednm.max == 96 && ednm.tileset == 'N');
    ex.Shutdown();
    Cvar_Set("fs_expansion", "0");
}

/* The map OK makes, as w3_newmap.c builds it: its files in World Editor's order; a terrain one vertex larger than its
 * tiles, centred on the world's origin, each vertex on the chosen tile, cliff type and layer, under water two layers
 * up (Deep Water) or one (Shallow), with its cell drawn by [TerrainCellRarity], the map edge flag on each tile's lower
 * left corner outside the playable area; war3map.w3i at format 25 with the flags, margins, playable area and camera
 * bounds a size of that kind has in World Editor, one player and one force whose names are war3map.wts's texts 5 and 6;
 * empty placement, region and camera files. Every file reads back to its bytes through the codecs, and a size with no
 * playable area or a tile the list lacks is refused with a message. */
TEST(editor, new_map_builds_a_world_editor_map) {
    static uint32_t const grounds[] = { MAKEFOURCC('L', 'd', 'r', 't'), MAKEFOURCC('L', 'g', 'r', 's') };
    static uint32_t const cliffs[] = { MAKEFOURCC('C', 'L', 'd', 'i'), MAKEFOURCC('C', 'L', 'g', 'r') };
    static uint32_t rarity[W3_CELL_IDS] = { [3] = 1 };
    static cstring_t const names[] = { "war3map.w3e", "war3map.w3i", "war3map.wts", "war3map.doo", "war3mapUnits.doo",
                                       "war3map.w3r", "war3map.w3c" };
    w3NewMap_t in = { .width = 32, .height = 64, .tileset = 'L', .grounds = grounds, .cliffs = cliffs, .tile = 1,
                      .cliff = 1, .layer = 4, .water = W3_WATER_DEEP, .tft = true, .seed = 7, .rarity = rarity,
                      .texts = { "Name", "Any", "Desc", "Me", "Spieler", "Streitmacht" } };
    w3MapDoc_t map;
    char err[160] = "";
    ARRAY_COUNT(in.grounds) = 2, ARRAY_COUNT(in.cliffs) = 2;
    memcpy(in.margins, w3_new_margins, sizeof(in.margins));
    T_ASSERT(W3_NewMap(&in, &map, err, sizeof(err)));
    T_EQ(ARRAY_COUNT(map.files), 7u); /* no tables: no pathing, shadows or minimap */
    FOR_LOOP(i, 7) {
        T_STREQ(map.files[i].name, names[i]);
        T_ASSERT(map.files[i].data && W3Map_RoundTrips(&map.files[i]));
    }
    w3eFile_t const *e = map.files[0].data;
    w3iFile_t const *w = map.files[1].data;
    wtsFile_t const *wts = map.files[2].data;
    T_ASSERT(e->version == 11 && e->tileset == 'L' && e->width == 33 && e->height == 65);
    T_ASSERT(e->center[0] == -2048.0f && e->center[1] == -4096.0f);
    uint32_t edges = 0;
    FOR_LOOP(i, e->width * e->height) {
        war3mapVertex_t v;
        W3E_DecodeVertex((uint8_t const *)&e->verts[i], 11, &v);
        uint32_t const x = i % e->width, y = i / e->width;
        bool const out = x < 32 && y < 64 && (x < 6 || x >= 26 || y < 4 || y >= 56);
        T_ASSERT(v.accurate_height == 0x2000 && v.ground == 1 && v.cliff == 1 && v.level == 4 && v.water);
        T_ASSERT(v.waterlevel == 0x2000 + 4 * 0x200 && v.groundVariation == 3 && v.cliffVariation < 3);
        T_ASSERT(!v.ramp && !v.blight && !v.boundary);
        T_EQ(v.mapedge, (uint8_t)out);
        edges += v.mapedge;
    }
    T_EQ(edges, 32u * 64 - 20 * 52);
    T_ASSERT(w->format == 25 && w->editor == 6060 && w->flags == 0xC814 && w->ground == 'L');
    T_ASSERT(w->width == 20 && w->height == 52 && w->margins[0] == 6 && w->margins[3] == 8);
    T_ASSERT(W3_CameraFits(w, e)); /* the camera bounds follow the margins as World Editor writes them */
    T_ASSERT(ARRAY_COUNT(w->playerList) == 1 && w->playerList[0].type == 1 && ARRAY_COUNT(w->forces) == 1);
    T_EQ(w->forces[0].players, 0xFFFFFFFFu);
    T_STREQ(w->name, "TRIGSTR_001");
    T_STREQ(W3_TextOf(wts, w->playerList[0].name), "Spieler 1");
    T_STREQ(W3_TextOf(wts, w->forces[0].name), "Streitmacht 1");
    T_STREQ(W3_TextOf(wts, w->author), "Me");
    T_ASSERT(map.files[2].bytes[ARRAY_COUNT(map.files[2].bytes) - 1] == '\n');
    T_ASSERT(((dooFile_t *)map.files[3].data)->version == 8 && ((dooFile_t *)map.files[3].data)->subver == 11);
    T_EQ(((w3rFile_t *)map.files[5].data)->version, 5u);
    uint32_t magic;
    memcpy(&magic, map.prefix, 4);
    T_ASSERT(ARRAY_COUNT(map.prefix) == 512 && magic == MAKEFOURCC('H', 'M', '3', 'W'));
    T_STREQ((char const *)map.prefix + 8, "Name"); /* the HM3W header's name, then its NUL */
    W3Map_Free(&map);

    in.water = W3_WATER_SHALLOW, in.tft = false;
    T_ASSERT(W3_NewMap(&in, &map, err, sizeof(err)));
    T_EQ(((w3iFile_t *)map.files[1].data)->flags, 0x8814u);
    T_EQ(W3_NewWater(W3_WATER_SHALLOW, 4), (uint16_t)(0x2000 + 3 * 0x200));
    T_EQ(W3_NewWater(W3_WATER_NONE, 4), (uint16_t)0x2000);
    W3Map_Free(&map);

    in.width = 12;
    T_ASSERT(!W3_NewMap(&in, &map, err, sizeof(err)) && strstr(err, "no playable area"));
    in.width = 32, in.tile = 2;
    T_ASSERT(!W3_NewMap(&in, &map, err, sizeof(err)) && strstr(err, "not the tileset's"));
}

/* By mouse in each edition, with no map open: File > New Map shows World Editor's dialog with [WorldEditMisc]'s size
 * and tileset, the playable area inside the camera margins and its [MapSizes] name; the menus wait for it. Choosing a
 * side of 32 makes the area 20 by 20, a Medium map; then a tile, Deep Water, cliff level 3 and the random height field,
 * and OK. The map opens untitled and unchanged with an empty history, the renderer showing the copy OK wrote below
 * Maps\Test; Ctrl+S asks for a name, suggesting the untitled one below Maps, and saves those files with the script
 * World Editor writes at a save (docs/editor/map-script.md, test_editor_mapscript.c). */
static bool TN_SavedAsMade(uint8_t *saved, uint32_t a, uint8_t *made, uint32_t b) {
    w3MapDoc_t s, m;
    char err[160] = "";
    if (!saved || !made || !W3Map_Open(&s, saved, a, err, sizeof(err))) return false;
    bool same = W3Map_Open(&m, made, b, err, sizeof(err));
    if (!same) return W3Map_Free(&s), false;
    same = ARRAY_COUNT(s.files) == ARRAY_COUNT(m.files) + 1 && W3Map_Find(&s, "war3map.j") && !W3Map_Find(&m, "war3map.j");
    FOR_EACH_ARRAY(w3MapFile_t, f, m.files) { /* every file OK made, byte for byte */
        w3MapFile_t const *g = W3Map_Find(&s, f->name);
        same = same && g && ARRAY_COUNT(g->bytes) == ARRAY_COUNT(f->bytes) && !memcmp(g->bytes, f->bytes, ARRAY_COUNT(f->bytes));
    }
    return W3Map_Free(&s), W3Map_Free(&m), same;
}

static void TN_StepMouse(void) {
    float x, y;
    switch (te.stage) {
    case 0: if (!ed.doc.open && TE_Click(TN_T("Datei-#"))) te.stage++; break;
    case 1: if (TE_Click(TN_T("Neue Karte-# ..."))) te.stage++; break;
    case 2:
        if (!TE_Find(TN_T("Neue Karte erzeugen-#"))) break;
        T_ASSERT(TE_Find(TN_T("Kartenmaße-#")) && TE_Find(TN_T("Breite-#")) && TE_Find(TN_T("Höhe-#")));
        T_ASSERT(TE_Find(TN_T("Spielfeld Größe-#")) && TE_Find(TN_T("Weite-#")) && TE_Find(TN_T("Länge-#")));
        T_ASSERT(TE_Find(TN_T("Größenbeschreibung-#")) && TE_Find(TN_T("Start-Klippenstufe-#")));
        T_ASSERT(TE_Find(TN_T("Start-Wasserspiegel-#")) && TE_Find(TN_T("Nichts-#")) && TE_Find("2"));
        T_ASSERT(TE_Find("64") && TE_Find("32") && TE_Find("52") && TE_Find("20") && TE_Find(TN_T("Legendär-#")));
        T_ASSERT(TE_Find(TN_T(tn_ed ? "Nordend-#" : "Lordaeron-Sommer-#")) && TE_Find(tn_editions[tn_ed].first_name));
        T_ASSERT(TE_Grey(TN_T("Datei-#"))); /* the menus wait for the dialog */
        if (TE_Click("64")) te.stage++; /* Reign of Chaos's width, The Frozen Throne's height */
        break;
    case 3: if (TE_Click("32")) te.stage++; break; /* the open drop-down's, drawn over the other side's */
    case 4:
        if (!TE_Find(TN_T("Mittel-#"))) break;
        T_ASSERT(!TE_Find("52") && !TE_Find("64"));
        if (TE_Icon(tn_editions[tn_ed].icon, &x, &y)) TE_Down(x, y), te.release = true, te.stage++;
        break;
    case 5:
        if (!TE_Find(tn_editions[tn_ed].tile_name) || !TE_Icon(TN_T("TestDeep-#"), &x, &y)) break;
        TE_Down(x, y), te.release = true, te.stage++;
        break;
    case 6: if (TE_Find(TN_T("Tiefes Wasser-#")) && TE_Click("2")) te.stage++; break;
    case 7: if (TE_Click("3")) te.stage++; break;
    case 8: if (TE_Find("3") && !TE_Find("15") && TE_Click(TN_T("Höhenfeld mit Zufallswert-#"))) te.stage++; break;
    case 9: if (TE_Click(TN_T("OK-#"))) te.stage++; break;
    case 10: {
        if (!ed.doc.open || ed.dialog != DLG_NONE) break;
        uint32_t lifted = 0;
        T_STREQ(ed.doc.path, TN_Path("Maps"));
        T_STREQ(te.map, TN_Path("Maps\\Test"));
        T_ASSERT(!ed.doc.disk[0] && !Ed_Dirty() && !Ed_CanUndo() && !Ed_CanRedo() && ed.doc.count == 0);
        T_ASSERT(ed.doc.w3e->width == 33 && ed.doc.w3e->height == 33 && ed.doc.w3e->tileset == (tn_ed ? 'N' : 'L'));
        T_EQ(ARRAY_COUNT(ed.doc.w3e->grounds), tn_ed ? 2u : 3u);
        FOR_LOOP(vy, 33) FOR_LOOP(vx, 33) {
            war3mapVertex_t const v = Ed_Vertex(vx, vy);
            T_ASSERT(v.ground == tn_editions[tn_ed].tile && v.cliff == tn_editions[tn_ed].cliff && v.level == 3);
            T_ASSERT(v.water && v.waterlevel == 0x2000 + 3 * 0x200);
            lifted += v.accurate_height != 0x2000;
        }
        T_ASSERT(lifted > 0); /* the random height field */
        T_ASSERT(ed.doc.w3i && ed.doc.w3i->flags == tn_editions[tn_ed].flags && ed.doc.w3i->width == 20);
        T_ASSERT(W3Map_Find(&ed.doc.map, "war3map.wpm") && W3Map_Find(&ed.doc.map, "war3mapMap.blp"));
        T_ASSERT(TE_Drawn(TN_Path("Maps")));
        TE_Key(SDLK_s, KMOD_LCTRL), te.stage++;
        break;
    }
    case 11:
        if (TE_Find(TN_Path("Maps")) && TE_Find(TN_T("Karte speichern unter-#")) && TE_Click(TN_T("OK-#"))) te.stage++;
        break;
    case 12: if (ed.doc.disk[0] && ed.dialog == DLG_NONE) TE_Close(), te.stage++; break;
    }
}

TEST(editor, new_map_by_mouse_opens_an_untitled_map) {
    FOR_LOOP(e, 2) {
        tn_ed = e;
        TE_Begin(TN_StepMouse);
        Cvar_Set("fs_expansion", tn_editions[e].expansion);
        TE_RemoveSaved(TN_Path("Maps")), TE_RemoveSaved(TN_Path("Maps\\Test"));
        TE_Run(NULL);
        T_EQ(te.stage, 13u);
        uint32_t a = 0, b = 0;
        uint8_t *saved = TE_ReadSaved(TN_Path("Maps"), &a), *made = TE_ReadSaved(TN_Path("Maps\\Test"), &b);
        T_ASSERT(TN_SavedAsMade(saved, a, made, b));
        free(saved), free(made);
    }
    Cvar_Set("fs_expansion", "0");
}

/* By keys and the toolbar in each edition, with a map changed: Ctrl+N asks the save-changes question first, and its
 * Cancel leaves everything as it was; the toolbar's New Map asks again, No shows the dialog, whose Cancel keeps the
 * changed map open; Ctrl+N, No and OK replace it with an untitled map at World Editor's choices: [WorldEditMisc]'s size
 * and tileset, the tileset's first tile and the cliff type on it, ground zero, dry, flat. */
static void TN_StepKeys(void) {
    float x, y;
    switch (te.stage) {
    case 0:
        if (!ed.doc.open) break;
        ed.brush.tool = BRUSH_BOUNDARY, ed.brush.shape = 0, ed.brush.size = 0;
        T_ASSERT(Ed_BrushBegin(TE_V(3), TE_V(2)));
        ed.drag = DRAG_BRUSH, Ed_EndDrag();
        T_ASSERT(Ed_Dirty());
        TE_Key(SDLK_n, KMOD_LCTRL), te.stage++;
        break;
    case 1:
        if (!TE_Drawn(TN_T("Änderungen speichern in-#")) || !TE_Find(TN_T("Ja-#"))) break;
        if (TE_Click(TN_T("Abbrechen-#"))) te.stage++;
        break;
    case 2:
        if (ed.dialog != DLG_NONE) break;
        T_ASSERT(Ed_Dirty() && !strcmp(ed.doc.path, TE_PATHING) && !TE_Find(TN_T("Neue Karte erzeugen-#")));
        if (TE_Icon(TN_T("Editor-Toolbar-NewMap-#.blp"), &x, &y)) TE_Down(x, y), te.release = true, te.stage++;
        break;
    case 3: if (TE_Find(TN_T("Ja-#")) && TE_Click(TN_T("Nein-#"))) te.stage++; break;
    case 4:
        if (!TE_Find(TN_T("Neue Karte erzeugen-#"))) break;
        T_ASSERT(Ed_Dirty() && !strcmp(ed.doc.path, TE_PATHING)); /* nothing happens before OK */
        if (TE_Click(TN_T("Abbrechen-#"))) te.stage++;
        break;
    case 5:
        if (ed.dialog != DLG_NONE) break;
        T_ASSERT(Ed_Dirty() && !strcmp(ed.doc.path, TE_PATHING) && !strcmp(te.map, TE_PATHING));
        TE_Key(SDLK_n, KMOD_LCTRL), te.stage++;
        break;
    case 6: if (TE_Find(TN_T("Ja-#")) && TE_Click(TN_T("Nein-#"))) te.stage++; break;
    case 7: if (TE_Find(TN_T("Neue Karte erzeugen-#")) && TE_Click(TN_T("OK-#"))) te.stage++; break;
    case 8: {
        if (!ed.doc.open || ed.dialog != DLG_NONE) break;
        war3mapVertex_t const v = Ed_Vertex(5, 5);
        T_STREQ(ed.doc.path, TN_Path("Maps"));
        T_ASSERT(!Ed_Dirty() && !Ed_CanUndo());
        T_ASSERT(ed.doc.w3e->width == (tn_ed ? 33u : 65u) && ed.doc.w3e->height == (tn_ed ? 65u : 33u));
        T_ASSERT(ed.doc.w3e->tileset == (tn_ed ? 'N' : 'L') && v.ground == 0 && v.cliff == 0 && v.level == 2);
        T_ASSERT(!v.water && v.waterlevel == 0x2000 && v.accurate_height == 0x2000);
        TE_Key(SDLK_q, KMOD_LCTRL), te.stage++;
        break;
    }
    }
}

/* The line the script test types at the start of a new custom-text trigger. */
static cstring_t const tn_line = "// typed into the trigger\n";
static cstring_t tn_typing; /* what is left of it to type */

/* A right click on the middle of the text drawn as label; false until it is drawn. */
static bool TN_RightClick(cstring_t label) {
    teText_t const *t = TE_Find(label);
    if (!t) return false;
    TE_Press(t->rect.x + t->rect.w / 2, t->rect.y + t->rect.h / 2, SDL_BUTTON_RIGHT, 1), te.release = true;
    return true;
}

/* The saved map's war3map.j: World Editor's whole script with the custom-text trigger in it, the typed line first in
 * the trigger's text, its InitTrig called. */
static bool TN_Scripted(w3MapDoc_t *map) {
    char init[ED_MAX_STRING];
    w3MapFile_t const *j = W3Map_Find(map, "war3map.j");
    blobFile_t const *b = j ? j->data : NULL;
    uint8_t const *bytes = b ? b->bytes : j ? j->bytes : NULL;
    uint32_t const n = b ? ARRAY_COUNT(b->bytes) : j ? ARRAY_COUNT(j->bytes) : 0;
    char *text = bytes && n ? calloc(1, n + 1) : NULL;
    if (!text) return false;
    memcpy(text, bytes, n);
    snprintf(init, sizeof(init), "call InitTrig_Namenloser_Trigger_%c_001(", tn_editions[tn_ed].tag);
    char const *typed = strstr(text, "// typed into the trigger\nfunction Trig_Namenloser_Trigger_");
    bool const ok = strstr(text, "Generated by the Warcraft III World Editor") && typed && strstr(typed, init) && strstr(text, "function InitCustomTriggers");
    free(text);
    return ok;
}

/* By keys and the mouse in each edition, with no map open: Ctrl+N and OK make a map without a script, whose Module >
 * Trigger Editor (F4) shows World Editor's default triggers and changes nothing. The tree's menu makes a trigger
 * beside the default one and converts it to custom text, two edits; a line typed at the text's start is a third.
 * Ctrl+S, asking for a name, writes war3map.j from the triggers, the custom text in it (docs/editor/triggers.md). */
static void TN_StepScript(void) {
    teText_t const *t;
    switch (te.stage) {
    case 0: if (!ed.doc.open && ed.dialog == DLG_NONE) TE_Key(SDLK_n, KMOD_LCTRL), te.stage++; break;
    case 1: if (TE_Find(TN_T("Neue Karte erzeugen-#")) && TE_Click(TN_T("OK-#"))) te.stage++; break;
    case 2:
        if (!ed.doc.open || ed.dialog != DLG_NONE) break;
        T_ASSERT(!W3Map_Find(&ed.doc.map, "war3map.j") && !Ed_HasScript() && Ed_ScriptMissing());
        TE_Key(SDLK_F4, 0), te.stage++;
        break;
    case 3:
        if (!TE_Find(TN_T("Nahkampf-Initialisierung-#"))) break;
        T_ASSERT(Ed_TrigShown() && !W3Map_Find(&ed.doc.map, "war3map.j") && !Ed_Dirty() && !Ed_CanUndo());
        te.stage += TN_RightClick(TN_T("Nahkampf-Initialisierung-#"));
        break;
    case 4: if (TE_Click(TN_T("Neuer Trigger-#"))) te.stage++; break;
    case 5:
        if (!TE_Find(TN_T("Namenloser Trigger-# 001"))) break;
        T_ASSERT(Ed_Dirty() && ed.doc.count == 1);
        te.stage += TN_RightClick(TN_T("Namenloser Trigger-# 001"));
        break;
    case 6: if (TE_Click(TN_T("In Text wandeln-#"))) te.stage++; break;
    case 7:
        if (ed.doc.count != 2 || !(t = TE_Find(TN_T("Trigger-Funktionen-#")))) break;
        TE_Down(t->rect.x + TE_WINDOW_W / 4, t->rect.y + t->rect.h + 40), te.release = true; /* into the text */
        te.stage++;
        break;
    case 8: TE_Key(SDLK_HOME, 0), tn_typing = tn_line, te.stage++; break;
    case 9: if (TE_TypeLines(&tn_typing)) te.stage++; break;
    case 10:
        T_ASSERT(ed.dialog == DLG_NONE && ed.doc.count == 3); /* no warning: the script is the triggers' */
        TE_Key(SDLK_s, KMOD_LCTRL), te.stage++;
        break;
    case 11: if (TE_Find(TN_T("Karte speichern unter-#")) && TE_Click(TN_T("OK-#"))) te.stage++; break;
    case 12: if (ed.doc.disk[0] && ed.dialog == DLG_NONE) TE_Close(), te.stage++; break;
    }
}

TEST(editor, new_map_takes_a_custom_text_trigger) {
    FOR_LOOP(e, 2) {
        w3MapDoc_t map;
        uint32_t size = 0;
        char err[160] = "";
        tn_ed = e;
        TE_Begin(TN_StepScript);
        Cvar_Set("fs_expansion", tn_editions[e].expansion);
        TE_RemoveSaved(TN_Path("Maps"));
        TE_Run(NULL);
        T_EQ(te.stage, 13u);
        uint8_t *saved = TE_ReadSaved(TN_Path("Maps"), &size);
        T_ASSERT(saved && W3Map_Open(&map, saved, size, err, sizeof(err)) && TN_Scripted(&map));
        if (saved) W3Map_Free(&map);
        free(saved);
    }
    Cvar_Set("fs_expansion", "0");
}

TEST(editor, new_map_asks_to_save_changes_first) {
    FOR_LOOP(e, 2) {
        tn_ed = e;
        TE_Begin(TN_StepKeys);
        Cvar_Set("fs_expansion", tn_editions[e].expansion);
        TE_Run(TE_PATHING);
        T_EQ(te.stage, 9u);
    }
    Cvar_Set("fs_expansion", "0");
}
