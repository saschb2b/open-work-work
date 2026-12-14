/*
 * ed_unit.h - the Unit palette's state (ed_unit.c, docs/editor/units-and-items.md): the units of Units\UnitData.slk,
 * UnitUI.slk and UnitBalance.slk, the items of ItemData.slk and the start location, with their names and icons from
 * the profile files; the owners the open map offers; the menus' choices and the object a click on the map places
 * (ed_view.c), owned by the chosen player.
 */
#ifndef ed_unit_h
#define ed_unit_h

#include "ed_doodad.h"
#include "games/warcraft-3/common/w3_units.h"

#define ED_MAX_OWNERS (MAP_WIDE_PLAYER_SLOTS + 2) // the Unit palette's players: war3map.w3i lists at most 24, then
                                                  // Neutral Hostile and Neutral Passive
/* TODO: World Editor 1.29.2's Unit palette is its own dialog resource; WorldEditLayout.txt's [UnitItemPalette] sizes
 * its menus but not its list of icons, whose height is the editor's own. */
#define ED_UNIT_ROWS 9 // lines of ButtonSize_Medium icons the Unit palette's list shows before it scrolls
#define ED_CLASSES 8   // the item class menu's entries: Any Class and ItemData.slk's seven classes (ed_unit.c's
                       // ed_classes)

/* The race menu's entries (ed_unit.c's ed_races): a player race's units, the neutrals by UnitUI.slk's hostilePal,
 * the Naga, and the items. */
typedef enum {
    RACE_HUMAN, RACE_ORC, RACE_UNDEAD, RACE_NIGHTELF, RACE_HOSTILE, RACE_PASSIVE, RACE_NAGA, RACE_ITEMS, ED_RACES
} edRace_t;

/* The groups the list shows a race's objects under (ed_unit.c's ed_groups); items have none. */
typedef enum { GROUP_UNITS, GROUP_BUILDINGS, GROUP_HEROES, GROUP_SPECIAL, ED_GROUPS } edGroup_t;

/* The texts of the Unit palette's menus, keys of UI\WorldEditStrings.txt (ed_unit.c's ed_unit_keys). */
typedef enum { U_MELEE, U_CAMPAIGN, U_ANYLEVEL, U_LEVEL, U_PLAYER_NA, U_PLAYER_NP, U_START, U_TEXTS } edUnitText_t;

/* An object the Unit palette places: a unit, building or hero, an item or the start location; its name (Name and
 * EditorSuffix of the profile files) as its tooltip and its Art as its icon, loaded when first drawn. */
typedef struct {
    edButton_t b;        /* value: the id */
    w3UnitKind_t kind;
    edRace_t race;
    edGroup_t group;
    bool campaign;       /* UnitUI.slk's campaign: the Campaign entry of the melee menu lists it */
    bool tft;            /* version 1: The Frozen Throne's, listed only in its maps */
    bool shown;          /* inEditor 1 and hiddenInEditor 0: the palette lists it */
    bool changed;        /* a table's object the open map's object data changes: its name and icon are the map's */
    uint32_t base;       /* a custom unit or item of the map's object data: its base; 0 for a table's object */
    uint32_t level, cls; /* an item's Level or a unit's UnitBalance.slk level, an item's class as an index of
                          * ed_classes (0: none matched) */
} edUnitObj_t;

/* The Unit palette, ed_unit.c's; empty and nothing chosen until World Editor's data loads. The map's custom units
 * and items follow the tables' objects (Ed_UnitCustoms). */
typedef struct {
    w3UnitTables_t tables;
    ARRAY(edUnitObj_t, objects);  /* every unit, every item, then the start location */
    ARRAY(uint32_t, listed);      /* the objects the open map's palette offers (its edition), by name */
    edButton_t owners[ED_MAX_OWNERS]; /* the open map's war3map.w3i players, Neutral Hostile, Neutral Passive; value
                                       * the player number */
    uint32_t num_owners, owner;   /* owner: the chosen one, an index of owners */
    uint32_t race, melee, level, cls; /* the menus: race (edRace_t), Melee (0) or Campaign (1), the items' level (0
                                       * any, else the level + 1) and class (0 any, else an index of ed_classes) */
    uint32_t levels;              /* the items' highest level + 1: the level menu's entries after Any Level */
    uint32_t clevels;             /* the creeps' (ed_creeplevel.c) highest level + 1: their level menu's entries */
    int32_t object;               /* the object a click places, an index of objects; -1: none */
    uint32_t rng;                 /* the placements' generator (W3_Rand) */
    char text[U_TEXTS][ED_MAX_STRING];
    char races[ED_RACES][ED_MAX_STRING], groups[ED_GROUPS][ED_MAX_STRING], classes[ED_CLASSES][ED_MAX_STRING];
    char players[MAP_WIDE_PLAYER_SLOTS][ED_MAX_STRING]; /* WESTRING_PLAYER_00 on; empty where the strings lack it */
} edUnits_t;

extern edUnits_t edu;

/* ed_we.c: a file of the game data as text, NUL-terminated, malloc'ed; NULL, logged, when the data lacks it. */
char *Ed_ReadText(cstring_t name);
void Ed_LoadUnits(stbIniCache_t const *strings, stbIniCache_t const *data);
/* Profile files from a list ending with NULL as one INI text (malloc'ed; NULL when the data has none of them); an
 * object's tooltip (Name, then EditorSuffix), icon (Art's first image) and value (its id) from such a text, its id as
 * its name where it has none. */
char *Ed_ReadProfile(cstring_t const *files);
void Ed_ProfileButton(stbIniCache_t const *strings, stbIniCache_t const *profile, uint32_t id, edButton_t *b);
/* The objects Ed_ProfileButton found without a Name or an Art since the last call, logged as one line each for the
 * table named (a loader calls it after its last object); ED_GAP_IDS ids of them, then "...". */
#define ED_GAP_IDS 160 // ids one gap line names: 1.29.2's 100 abilities without Art fit, the line stays under 1 KB
typedef struct { uint32_t count; char ids[ED_GAP_IDS * 5]; } edGaps_t;
void Ed_ProfileGaps(cstring_t table);
void Ed_FreeUnits(void);
void Ed_UnitOpen(void);
bool Ed_UnitPlaceAt(float x, float y);
bool Ed_UnitPlaceTurned(float x, float y, float const *turn);
bool Ed_UnitChoose(uint32_t id, uint32_t owner);
void Ed_UnitPalette(float min_w);
bool Ed_UnitPlacing(dooUnit_t *u);
bool Ed_ChosenSite(w3UnitSite_t *site);
void Ed_DrawUnitPlacing(struct nk_command_buffer *out);
void Ed_StartApply(edCmd_t *cmd, bool forward);
/* Whether a unit record keeps its facing when mirrored or turned (a symmetry's copy, a turned paste): a building, item
 * or start location, as the Unit palette knows the id (a custom object by its base), faces BuildingAngle in World
 * Editor and the game draws a building at it, so a mirrored or turned facing (270 made 90) is one no placement has. An
 * id the palette lacks turns. */
bool Ed_UnitFixedFacing(uint32_t id);

#endif
