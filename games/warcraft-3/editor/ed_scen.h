/*
 * ed_scen.h - the Scenario dialog (ed_scen.c, ed_scen_tech.c, docs/editor/scenario.md): World Editor 1.29.2's Player,
 * Force, Ally Priority, Techtree, Ability and Upgrade Properties on war3map.w3i, its pages from
 * UI\WorldEditLayout.txt's [ScenarioDialog] and [SD_*] sections, its texts from UI\WorldEditStrings.txt, its lists from
 * the unit tables (the Unit palette's, ed_unit.h), Units\AbilityData.slk and Units\UpgradeData.slk with their profile
 * files. Its edit is the Map Properties dialog's (ed_props.h): copies of the map's files, war3map.j's World Editor
 * parts rewritten on OK. ed_ui.c draws it and puts its items in the Scenario menu, ed_we.c has it read its data
 * (ed_scen_data.c).
 */
#ifndef ed_scen_h
#define ed_scen_h

#include "ed_props.h"
#include "ed_unit.h"

#define ED_SCEN_RACES 5     // the race menus of Techtree, Abilities and Upgrades: Human, Orc, Undead, Night Elf and
                            // Neutral, which lists every other race of the tables
#define ED_PLAYER_RACES 5   // the Players page's race menu: Selectable, Human, Orc, Undead, Night Elf (w3i's 0-4)
#define ED_CONTROLS 5       // the controller menu: User, Computer, Neutral, Rescuable (war3map.w3i's 1 to 4) and None
#define ED_FORCE_FLAGS 5    // the Forces page's columns: allied, allied victory, shared vision, units, advanced units
#define ED_PRIORITIES 3     // an ally priority's menu: None, Low, High
#define ED_TECH_TYPES 5     // Techtree's type menu: unit, hero, building, special, item (WESTRING_TECHTYPE_*)
#define ED_ABIL_TYPES 3     // Abilities' type menu: unit, hero, item (WESTRING_ABILTYPE_*)
#define ED_UPGRADE_STATES 3 // an upgrade level's menu: unavailable, available, researched, war3map.w3i's 0, 1 and 2

/* The dialog's pages, in its tabs' order (WorldEditStrings.txt's WESTRING_SCENTAB_* order; TODO: World Editor's tab
 * order is its dialog resource's, not compared). */
typedef enum {
    SPAGE_PLAYERS, SPAGE_FORCES, SPAGE_TECHTREE, SPAGE_ABILITIES, SPAGE_UPGRADES, SPAGE_ALLYPRI, SPAGE_COUNT
} edScenPage_t;

/* The dialog's parts, each a key of a WorldEditLayout.txt section with _Pos and _Size after it (ed_scen_data.c's
 * ed_sc_parts): the dialog's, each page's, and those that count from a row of a list (_ROW parts, their origin left
 * to the row). */
typedef enum {
    SC_DLG, SC_TABS, SC_RESET, SC_PANE,
    SC_PL_BASE,
    SC_AP_LABEL, SC_AP_LIST, SC_AP_CUSTOM, SC_AP_BASE, SC_AP_COLOR, SC_AP_NAME, SC_AP_ICON, SC_AP_MENU,
    SC_FO_CUSTOM, SC_FO_FIXED, SC_FO_TREE, SC_FO_ADD, SC_FO_REMOVE, SC_FO_RENAME, SC_FO_GROUP, SC_FO_NAME,
    SC_TT_CUSTOM, SC_TT_LABEL, SC_TT_LIST, SC_TT_ALL, SC_TT_RACE_LABEL, SC_TT_RACE, SC_TT_TYPE_LABEL, SC_TT_TYPE,
    SC_TT_CAMPAIGN, SC_TT_NAME_LABEL, SC_TT_AVAIL_LABEL, SC_TT_GROUP, SC_TT_IMAGE, SC_TT_NAME, SC_TT_CHECK,
    SC_UP_CUSTOM, SC_UP_LABEL, SC_UP_LIST, SC_UP_ALL, SC_UP_RACE_LABEL, SC_UP_RACE, SC_UP_GROUP, SC_UP_IMAGE,
    SC_UP_NAME, SC_UP_MENU,
    SC_COUNT
} edScenPart_t;

/* The numbers of WorldEditLayout.txt the pages read that are no part: [SD_Players]' columns (each one's width, then
 * each one's offset down its slot, then the heights), its slots, [SD_AllyPri]'s, [SD_Forces]' flag columns and rows,
 * the lists' line heights and an upgrade level's indent. */
typedef enum {
    SCV_NUMBER_W, SCV_NAME_W, SCV_COLOR_W, SCV_RACE_W, SCV_CONTROL_W, SCV_FIXED_W,
    SCV_NUMBER_Y, SCV_NAME_Y, SCV_COLOR_Y, SCV_RACE_Y, SCV_CONTROL_Y, SCV_FIXED_Y,
    SCV_NAME_H, SCV_COLOR_H, SCV_RACE_H, SCV_CONTROL_H, SCV_FIXED_X, SCV_SLOT_Y, SCV_SLOT_H, SCV_SEP,
    SCV_AP_SLOT_H, SCV_FO_LABEL_X, SCV_FO_LABEL_Y, SCV_FO_LABEL_W, SCV_FO_LABEL_H, SCV_FO_LINE_H, SCV_FO_CHECK_X,
    SCV_FO_CHECK_Y, SCV_TT_LINE_H, SCV_UP_LINE_H, SCV_UP_INDENT,
    SCV_COUNT
} edScenValue_t;

/* The dialog's strings: one key of UI\WorldEditStrings.txt each (ed_scen_data.c's ed_sc_keys), each menu's entries
 * in a row. */
typedef enum {
    C_TAB_PLAYERS, C_TAB_FORCES, C_TAB_TECHTREE, C_TAB_ABILITIES, C_TAB_UPGRADES, C_TAB_ALLYPRI, C_RESET,
    C_NUMBER, C_NAME, C_COLOR, C_RACE, C_CONTROL, C_FIXEDLOC,
    C_RACE_SELECTABLE, C_RACE_HUMAN, C_RACE_ORC, C_RACE_UNDEAD, C_RACE_NIGHTELF, C_RACE_NEUTRAL,
    C_CTRL_USER, C_CTRL_COMPUTER, C_CTRL_NEUTRAL, C_CTRL_RESCUE, C_CTRL_NONE, C_PLAYER, C_FORCE,
    C_CUSTOMFORCES, C_CUSTOMPLAYERS, C_FORCE_ADD, C_FORCE_REMOVE, C_FORCE_RENAME,
    C_ALLIED, C_ALLIEDVICTORY, C_SHAREVISION, C_SHARECONTROL, C_SHARECONTROLADV,
    C_ALLYPRI_CUSTOM, C_PLAYERS, C_PRI_NONE, C_PRI_LOW, C_PRI_HIGH,
    C_CUSTOMTECHTREE, C_CUSTOMABILITIES, C_CUSTOMUPGRADES, C_SELECTALL, C_TECHRACE, C_TECHTYPE,
    C_TECH_UNIT, C_TECH_HERO, C_TECH_BUILDING, C_TECH_SPECIAL, C_TECH_ITEM, C_ABIL_UNIT, C_ABIL_HERO, C_ABIL_ITEM,
    C_MELEE, C_CAMPAIGN, C_TECHNAME, C_ABILNAME, C_AVAILABLE,
    C_UPGRADESRACE, C_UP_UNAVAILABLE, C_UP_AVAILABLE, C_UP_RESEARCHED,
    C_COUNT
} edScenString_t;

/* An ability or upgrade the pages list: its name (Name and EditorSuffix of the profile files) and icon (Art), its
 * race menu entry, an ability's type menu entry, an upgrade's levels and names, one a level (Name, comma-separated,
 * owned). */
typedef struct {
    edButton_t b;     /* value: the id */
    uint32_t race, type, levels;
    bool tft;         /* version 1: The Frozen Throne's, listed only in its maps */
    bool shown;       /* an ability's useInEditor: the page lists it; every row is an ability to the script */
    char *names;
} edTechRow_t;

/* What World Editor's data gives the dialog, read with the strings (ed_scen_data.c's Ed_LoadScen); each part's
 * rectangle in the dialog's client area, its page's origin added. */
typedef struct {
    edRect_t parts[SC_COUNT];
    int32_t values[SCV_COUNT];
    char text[C_COUNT][ED_MAX_STRING];
    ARRAY(edTechRow_t, abilities); /* AbilityData.slk's rows by id */
    ARRAY(edTechRow_t, upgrades);  /* UpgradeData.slk's rows */
} edScenData_t;

/* The dialog while it is up: its copies of the map's files (edCopies_t), the player names as edited and as they opened,
 * the force being renamed and its name, and each page's choices. */
typedef struct {
    edScenPage_t page;
    edCopies_t work;
    char names[MAP_WIDE_PLAYER_SLOTS][ED_MAX_STRING], shown[MAP_WIDE_PLAYER_SLOTS][ED_MAX_STRING];
    char force_name[ED_MAX_STRING];
    int32_t renaming;  /* Forces: the force whose name is being edited; -1 none */
    int32_t force;     /* Forces: the chosen force; -1 none */
    int32_t moving;    /* Forces: the player chosen in the tree, whom a click on a force moves there; -1 none */
    uint32_t ally;     /* Ally Priorities: the chosen player's number */
    uint32_t players;  /* Techtree, Abilities, Upgrades: the chosen players, a bit per number */
    uint32_t race, type, campaign; /* their menus' choices */
} edScen_t;

extern edScenData_t eds;
extern edScen_t ed_sc;

static inline float Ed_SCV(edScenValue_t v) { return (float)eds.values[v]; }
/* A list row's text: an empty name (a player's or force's war3map.wts entry may be) shows blank, as World Editor's
 * lists show it; Nuklear's selectable rows take no empty text. */
static inline cstring_t Ed_SCRow(cstring_t name) { return *name ? name : " "; }

/* ed_scen_data.c */
void Ed_LoadScen(stbIniCache_t const *strings);
void Ed_FreeScen(void);
bool Ed_IsAbility(uint32_t id);
/* ed_scen.c */
void Ed_CmdPlayers(void);
void Ed_CmdForces(void);
void Ed_CmdAllyPriorities(void);
void Ed_CmdTechtree(void);
void Ed_CmdAbilities(void);
void Ed_CmdUpgrades(void);
void Ed_ScenFrame(void);
struct nk_rect Ed_SC(edScenPart_t p);
void Ed_SCLabel(struct nk_rect r, cstring_t text);
bool Ed_SCCheck(struct nk_rect r, cstring_t text, uint32_t *flags, uint32_t flag, bool can);
bool Ed_SCButton(struct nk_rect r, cstring_t text, bool can);
int32_t Ed_SCMenu(struct nk_rect r, cstring_t const *names, uint32_t count, uint32_t chosen, bool can);
/* ed_scen_tech.c: a row's icon at r (ed_tables.c's rows show it too); the pages that make players' objects
 * unavailable or researched */
void Ed_SCIcon(edButton_t *b, struct nk_rect r);
void Ed_PageTech(w3iFile_t *w, bool abilities);
void Ed_PageUpgrades(w3iFile_t *w);

#endif
