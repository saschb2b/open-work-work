/*
 * ed_newmap.h - File > New Map (ed_newmap.c, docs/editor/new-map.md): World Editor's Create New Map dialog from its own
 * data, and the map OK makes (games/warcraft-3/common/w3_newmap.c) opened as an untitled document. ed_we.c has it read
 * its data with the strings, ed_ui.c puts it in the File menu and the toolbar, asks the save-changes question before
 * it and draws it.
 */
#ifndef ed_newmap_h
#define ed_newmap_h

#include "ed_local.h"
#include "games/warcraft-3/common/w3_newmap.h"

/* The dialog's parts: [NewMapDialog]'s keys with _Pos and _Size after them (ed_newmap.c's ed_nm_parts). */
typedef enum {
    NM_DLG, NM_SIZE_LABEL, NM_SIZEX_LABEL, NM_SIZEX, NM_SIZEY_LABEL, NM_SIZEY,
    NM_PLAY_LABEL, NM_PLAYX_LABEL, NM_PLAYX, NM_PLAYY_LABEL, NM_PLAYY, NM_DESC_LABEL, NM_DESC,
    NM_TILE_LABEL, NM_TILE_PAL, NM_TILESET, NM_TILE_NAME, NM_CLIFF_LABEL, NM_CLIFF, NM_WATER_LABEL, NM_WATER_NAME,
    NM_WATER_PAL, NM_RANDOM,
    NM_COUNT
} edNewPart_t;

/* The dialog's strings and the texts a new map starts with: one key of World Editor's strings each (ed_nm_keys). */
typedef enum {
    N_TITLE, N_SIZE, N_SIZEX, N_SIZEY, N_PLAYSIZE, N_PLAYSIZEX, N_PLAYSIZEY, N_SIZEDESC, N_DEFTILE, N_DEFCLIFF,
    N_DEFWATER, N_RANDOM, N_NONE, N_SHALLOW, N_DEEP, N_UNTITLED,
    N_MAPNAME, N_MAPSUGGESTED, N_MAPDESC, N_MAPAUTHOR, N_PLAYER, N_FORCE,
    N_COUNT
} edNewString_t;

/* What World Editor's data gives New Map, read with the strings: the parts, the strings, and UI\WorldEditData.txt's
 * [WorldEditMisc] DefaultMapSize (width, height), MinimumMapSize and MaximumMapSize in tiles, and DefaultTileset. */
typedef struct {
    edRect_t parts[NM_COUNT];
    char text[N_COUNT][ED_MAX_STRING];
    uint32_t size[2], min, max;
    uint8_t tileset;
} edNewData_t;

extern edNewData_t ednm;

void Ed_LoadNewMap(stbIniCache_t const *strings);
void Ed_CmdNewMap(void);
void Ed_NewMapDialog(void);
void Ed_NewMapFrame(void);
void Ed_NewMapStart(void); /* ed_main.c: the editor started without a map */
bool Ed_NewMapCreate(uint32_t w, uint32_t h, uint8_t tileset, uint32_t layer, w3Water_t water);
/* ed_tileset.c: a tile's palette button, its texture loaded the first time a dialog shows it; NULL when
 * TerrainArt\Terrain.slk lacks the tile */
edButton_t *Ed_TileButton(uint32_t id);
/* ed_path.c: the tables a new map's pathing and shadows are built from, NULL for a set the game data lacks a table
 * of (logged when the editor started) */
void Ed_PathSets(w3PathTables_t **path, w3ShadowTables_t **shades);
/* ed_doc.c: open the map a disk file holds as the map at a game path, its bytes as written rather than whatever the
 * data's search finds first at that path: New Map opens the map OK has just written this way. */
bool Ed_OpenFile(cstring_t path, cstring_t disk);

#endif
