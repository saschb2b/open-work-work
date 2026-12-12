/*
 * ed_tileset.h - the map's tile lists (ed_tileset.c, docs/editor/tileset.md): the parts of World Editor's
 * tileset dialogs as UI\WorldEditLayout.txt places them, a tileset as war3map.w3e's header names it, and the Advanced
 * menu's commands. ed_local.h includes it; ed_we.c reads the parts and the tables, ed_doc.c keeps a tileset edit.
 */
#ifndef ed_tileset_h
#define ed_tileset_h

#include "common/shared.h"
#include "games/warcraft-3/common/w3_pathing.h"

#define ED_MAX_TILESETS 26   // [TileSets] rows read: one per letter at most; 1.29.2 has 18
#define ED_CONVERTS 20       // ids a TerrainArt\Terrain.slk convertTo cell gives: 1.29.2's longest lists 16
#define ED_CHECK_W 24.0f     // pixels; a checkbox's box and the gap before its text, for a part WorldEditLayout.txt
                             // gives no size (UseCustom, SwapCheck, Map Properties' checkboxes)

/* The parts of World Editor's tileset dialogs, each a key of UI\WorldEditLayout.txt's section with _Pos and _Size
 * after it (ed_we.c's ed_parts): Modify Tileset ([TilesetDialog]), Replace Tiles ([ReplaceTilesDialog]) and Replace
 * Cliff Type ([ReplaceCliffTypeDialog]), whose rows are alike: the dialog, old label, old menu, new label, new menu,
 * swap; the Unit palette's menus; the Object Editor ([ObjectEditor]) and its new object dialog ([NewObjectDialog])
 * and Find dialog ([FindDialog]). */
typedef enum {
    PART_TS_DLG, PART_TS_DLG_NOEXTRA,
    PART_TS_BASE_BORDER, PART_TS_BASE_LABEL, PART_TS_BASE_MENU, PART_TS_BASE_BUTTONS, PART_TS_BASE_TITLE,
    PART_TS_BASE_PAL, PART_TS_SHIFT_LEFT, PART_TS_SHIFT_RIGHT, PART_TS_REMOVE,
    PART_TS_USED_LABEL, PART_TS_LEFT_LABEL, PART_TS_USED_TEXT, PART_TS_LEFT_TEXT, PART_TS_CLIFF_NOTE,
    PART_TS_USE_CUSTOM, PART_TS_EXTRA_BORDER, PART_TS_EXTRA_LABEL, PART_TS_EXTRA_BUTTONS, PART_TS_EXTRA_TITLE,
    PART_TS_EXTRA_PAL, PART_TS_ADD, PART_TS_REPLACE,
    PART_RT_DLG, PART_RT_OLD_LABEL, PART_RT_OLD_MENU, PART_RT_NEW_LABEL, PART_RT_NEW_MENU, PART_RT_SWAP,
    PART_RC_DLG, PART_RC_OLD_LABEL, PART_RC_OLD_MENU, PART_RC_NEW_LABEL, PART_RC_NEW_MENU, PART_RC_SWAP,
    PART_UP_RACE, PART_UP_CAMPAIGN, PART_UP_LEVEL, PART_UP_CLASS,
    PART_OE_DLG, PART_OE_TABS, PART_OE_RESET, PART_OE_PANE,
    PART_NO_DLG, PART_NO_NAME_LABEL, PART_NO_NAME, PART_NO_PAL_LABEL, PART_NO_PAL,
    PART_FD_DLG, PART_FD_LABEL, PART_FD_EDIT, PART_FD_CASE,
    PART_COUNT
} edPart_t;

/* A dialog part in pixels from the client area's top left; 0 where the section lacks the key (a part with no _Size
 * takes its text's size, a dialog with none is logged). */
typedef struct { int32_t x, y, w, h; } edRect_t;

/* A tileset as war3map.w3e's header names it: the base tileset's letter (war3map.w3i's too), whether it is a custom
 * one, its ground tiles and its cliff types. Whoever holds one owns its lists. */
typedef struct {
    uint8_t tileset;
    uint32_t custom;
    ARRAY(uint32_t, grounds);
    ARRAY(uint32_t, cliffs);
} edTileset_t;

/* Modify Tileset's lists as they will be, and a base tileset's own (Ed_Standard, which New Map's palette shows): the
 * tileset's letter, the ground tiles and the cliff types. A map lists at most W3_MAX_GROUNDS of either. */
typedef struct {
    uint8_t tileset;
    uint32_t grounds[W3_MAX_GROUNDS], num_grounds;
    uint32_t cliffs[W3_MAX_GROUNDS], num_cliffs;
} edWork_t;

void Ed_Standard(uint8_t tileset, edWork_t *w);
void Ed_CmdModifyTileset(void);
/* ed_tileset add (add) and remove (!add) of the AI bridge (ed_ai_tileset.c): Modify Tileset's Add Tile or Remove Tile
 * of ground tile id with Use custom tileset on, then OK, one edit. NULL when made, else why not (nothing changed). */
cstring_t Ed_TilesetTile(uint32_t id, bool add);
void Ed_CmdReplaceTiles(void);
void Ed_CmdReplaceCliffs(void);
/* Advanced > Reset Texture Variations (ed_terrain.c, docs/editor/tileset.md): every vertex draws its ground variation
 * anew, one terrain edit. */
void Ed_CmdResetVariations(void);
void Ed_TilesetFrame(void);
bool Ed_SetTileset(edTileset_t const *set);
bool Ed_CopyTileset(edTileset_t *out, edTileset_t const *in);
void Ed_FreeTileset(edTileset_t *set);

#endif
