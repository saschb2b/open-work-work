/*
 * ed_scen_data.c - what World Editor's data gives the Scenario dialog (ed_scen.c, docs/editor.md#scenario): its parts
 * and numbers from UI\WorldEditLayout.txt's [ScenarioDialog], [SD_Players], [SD_AllyPri], [SD_Forces], [SD_Techtree]
 * (which the Abilities page uses too) and [SD_Upgrades], its texts from UI\WorldEditStrings.txt, the abilities of
 * Units\AbilityData.slk and the upgrades of Units\UpgradeData.slk named from their profile files. Read once with the
 * strings (ed_we.c).
 */
#include "ed_scen.h"
#include <stdlib.h>

/* Where a part's position counts from: the dialog's client area, the page ([ScenarioDialog] Pane_Pos), or a row of
 * the page's list or slots ("Relative to slot", "Relative to row"), which the page adds as it draws. */
typedef enum { ORG_DIALOG, ORG_PAGE, ORG_ROW } edScenOrigin_t;

/* Units\AbilityData.slk's and Units\UpgradeData.slk's columns the pages read. */
typedef struct {
    uint32_t id, version, useInEditor, hero, item;
    char *race;
} edAbilityRow_t;

typedef struct {
    uint32_t id, levels, version;
    char *race;
} edUpgradeRow_t;

static slkField_t const ed_ability_schema[] = {
    { "", offsetof(edAbilityRow_t, id), STB_SLK_FOURCC },
    { "version", offsetof(edAbilityRow_t, version), STB_SLK_INT },
    { "useInEditor", offsetof(edAbilityRow_t, useInEditor), STB_SLK_INT },
    { "hero", offsetof(edAbilityRow_t, hero), STB_SLK_INT },
    { "item", offsetof(edAbilityRow_t, item), STB_SLK_INT },
    { "race", offsetof(edAbilityRow_t, race), STB_SLK_STR },
    { NULL, 0, 0 },
};

static slkField_t const ed_upgrade_schema[] = {
    { "", offsetof(edUpgradeRow_t, id), STB_SLK_FOURCC },
    { "maxlevel", offsetof(edUpgradeRow_t, levels), STB_SLK_INT },
    { "version", offsetof(edUpgradeRow_t, version), STB_SLK_INT },
    { "race", offsetof(edUpgradeRow_t, race), STB_SLK_STR },
    { NULL, 0, 0 },
};

/* The profile files the abilities' and the upgrades' names and icons come from. */
static cstring_t const ed_ability_files[] = {
    "Units\\HumanAbilityFunc.txt",
    "Units\\HumanAbilityStrings.txt",
    "Units\\OrcAbilityFunc.txt",
    "Units\\OrcAbilityStrings.txt",
    "Units\\UndeadAbilityFunc.txt",
    "Units\\UndeadAbilityStrings.txt",
    "Units\\NightElfAbilityFunc.txt",
    "Units\\NightElfAbilityStrings.txt",
    "Units\\NeutralAbilityFunc.txt",
    "Units\\NeutralAbilityStrings.txt",
    "Units\\CampaignAbilityFunc.txt",
    "Units\\CampaignAbilityStrings.txt",
    "Units\\CommonAbilityFunc.txt",
    "Units\\CommonAbilityStrings.txt",
    "Units\\ItemAbilityFunc.txt",
    "Units\\ItemAbilityStrings.txt",
};

static cstring_t const ed_upgrade_files[] = {
    "Units\\HumanUpgradeFunc.txt",
    "Units\\HumanUpgradeStrings.txt",
    "Units\\OrcUpgradeFunc.txt",
    "Units\\OrcUpgradeStrings.txt",
    "Units\\UndeadUpgradeFunc.txt",
    "Units\\UndeadUpgradeStrings.txt",
    "Units\\NightElfUpgradeFunc.txt",
    "Units\\NightElfUpgradeStrings.txt",
    "Units\\NeutralUpgradeFunc.txt",
    "Units\\NeutralUpgradeStrings.txt",
    "Units\\CampaignUpgradeFunc.txt",
    "Units\\CampaignUpgradeStrings.txt",
};

/* The race menus' tables' races, by entry; the last, Neutral, takes every race the others do not (creeps, other,
 * naga, demon). TODO: World Editor 1.29.2's race menus are its code's; not compared. */
static cstring_t const ed_sc_races[ED_SCEN_RACES] = { "human", "orc", "undead", "nightelf", NULL };

static struct {
    cstring_t section, key;
    edScenOrigin_t org;
} const ed_sc_parts[SC_COUNT] = {
    [SC_DLG] = { "ScenarioDialog", "Dlg", ORG_DIALOG },
    [SC_TABS] = { "ScenarioDialog", "Tabs", ORG_DIALOG },
    [SC_RESET] = { "ScenarioDialog", "Reset", ORG_DIALOG },
    [SC_PANE] = { "ScenarioDialog", "Pane", ORG_DIALOG },
    [SC_PL_BASE] = { "SD_Players", "Base", ORG_PAGE },
    [SC_AP_LABEL] = { "SD_AllyPri", "PlayerLabel", ORG_PAGE },
    [SC_AP_LIST] = { "SD_AllyPri", "PlayerList", ORG_PAGE },
    [SC_AP_CUSTOM] = { "SD_AllyPri", "CustomCheck", ORG_PAGE },
    [SC_AP_BASE] = { "SD_AllyPri", "PlayerBase", ORG_PAGE },
    [SC_AP_COLOR] = { "SD_AllyPri", "ColorBox", ORG_ROW },
    [SC_AP_NAME] = { "SD_AllyPri", "Name", ORG_ROW },
    [SC_AP_ICON] = { "SD_AllyPri", "Icon", ORG_ROW },
    [SC_AP_MENU] = { "SD_AllyPri", "Menu", ORG_ROW },
    [SC_FO_CUSTOM] = { "SD_Forces", "CustomCheck", ORG_PAGE },
    [SC_FO_FIXED] = { "SD_Forces", "PlayerCheck", ORG_PAGE },
    [SC_FO_TREE] = { "SD_Forces", "ForceTree", ORG_PAGE },
    [SC_FO_ADD] = { "SD_Forces", "AddButton", ORG_PAGE },
    [SC_FO_REMOVE] = { "SD_Forces", "RemoveButton", ORG_PAGE },
    [SC_FO_RENAME] = { "SD_Forces", "RenameButton", ORG_PAGE },
    [SC_FO_GROUP] = { "SD_Forces", "Group", ORG_PAGE },
    [SC_FO_NAME] = { "SD_Forces", "ForceName", ORG_ROW },
    [SC_TT_CUSTOM] = { "SD_Techtree", "CustomCheck", ORG_PAGE },
    [SC_TT_LABEL] = { "SD_Techtree", "PlayerLabel", ORG_PAGE },
    [SC_TT_LIST] = { "SD_Techtree", "PlayerList", ORG_PAGE },
    [SC_TT_ALL] = { "SD_Techtree", "PlayerButton", ORG_PAGE },
    [SC_TT_RACE_LABEL] = { "SD_Techtree", "RaceLabel", ORG_PAGE },
    [SC_TT_RACE] = { "SD_Techtree", "RaceMenu", ORG_PAGE },
    [SC_TT_TYPE_LABEL] = { "SD_Techtree", "TypeLabel", ORG_PAGE },
    [SC_TT_TYPE] = { "SD_Techtree", "TypeMenu", ORG_PAGE },
    [SC_TT_CAMPAIGN] = { "SD_Techtree", "CampaignMenu", ORG_PAGE },
    [SC_TT_NAME_LABEL] = { "SD_Techtree", "NameLabel", ORG_PAGE },
    [SC_TT_AVAIL_LABEL] = { "SD_Techtree", "AvailLabel", ORG_PAGE },
    [SC_TT_GROUP] = { "SD_Techtree", "TechGroup", ORG_PAGE },
    [SC_TT_IMAGE] = { "SD_Techtree", "Image", ORG_ROW },
    [SC_TT_NAME] = { "SD_Techtree", "Name", ORG_ROW },
    [SC_TT_CHECK] = { "SD_Techtree", "Check", ORG_ROW },
    [SC_UP_CUSTOM] = { "SD_Upgrades", "CustomCheck", ORG_PAGE },
    [SC_UP_LABEL] = { "SD_Upgrades", "PlayerLabel", ORG_PAGE },
    [SC_UP_LIST] = { "SD_Upgrades", "PlayerList", ORG_PAGE },
    [SC_UP_ALL] = { "SD_Upgrades", "PlayerButton", ORG_PAGE },
    [SC_UP_RACE_LABEL] = { "SD_Upgrades", "RaceLabel", ORG_PAGE },
    [SC_UP_RACE] = { "SD_Upgrades", "RaceMenu", ORG_PAGE },
    [SC_UP_GROUP] = { "SD_Upgrades", "Group", ORG_PAGE },
    [SC_UP_IMAGE] = { "SD_Upgrades", "Image", ORG_ROW },
    [SC_UP_NAME] = { "SD_Upgrades", "Name", ORG_ROW },
    [SC_UP_MENU] = { "SD_Upgrades", "Menu", ORG_ROW },
};

static struct {
    cstring_t section, key;
} const ed_sc_values[SCV_COUNT] = {
    [SCV_NUMBER_W] = { "SD_Players", "NumberW" },
    [SCV_NAME_W] = { "SD_Players", "NameW" },
    [SCV_COLOR_W] = { "SD_Players", "ColorW" },
    [SCV_RACE_W] = { "SD_Players", "RaceW" },
    [SCV_CONTROL_W] = { "SD_Players", "ControlW" },
    [SCV_FIXED_W] = { "SD_Players", "FixedLocW" },
    [SCV_NUMBER_Y] = { "SD_Players", "NumberY" },
    [SCV_NAME_Y] = { "SD_Players", "NameY" },
    [SCV_COLOR_Y] = { "SD_Players", "ColorY" },
    [SCV_RACE_Y] = { "SD_Players", "RaceY" },
    [SCV_CONTROL_Y] = { "SD_Players", "ControlY" },
    [SCV_FIXED_Y] = { "SD_Players", "FixedLocY" },
    [SCV_NAME_H] = { "SD_Players", "NameH" },
    [SCV_COLOR_H] = { "SD_Players", "ColorH" },
    [SCV_RACE_H] = { "SD_Players", "RaceH" },
    [SCV_CONTROL_H] = { "SD_Players", "ControlH" },
    [SCV_FIXED_X] = { "SD_Players", "FixedLocX" },
    [SCV_SLOT_Y] = { "SD_Players", "SlotStartY" },
    [SCV_SLOT_H] = { "SD_Players", "SlotHeight" },
    [SCV_SEP] = { "SD_Players", "SeparationX" },
    [SCV_AP_SLOT_H] = { "SD_AllyPri", "PlayerSlotH" },
    [SCV_FO_LABEL_X] = { "SD_Forces", "LabelX" },
    [SCV_FO_LABEL_Y] = { "SD_Forces", "LabelY" },
    [SCV_FO_LABEL_W] = { "SD_Forces", "LabelW" },
    [SCV_FO_LABEL_H] = { "SD_Forces", "LabelH" },
    [SCV_FO_LINE_H] = { "SD_Forces", "GroupLineH" },
    [SCV_FO_CHECK_X] = { "SD_Forces", "CheckX" },
    [SCV_FO_CHECK_Y] = { "SD_Forces", "CheckY" },
    [SCV_TT_LINE_H] = { "SD_Techtree", "TechGroupLineH" },
    [SCV_UP_LINE_H] = { "SD_Upgrades", "GroupLineH" },
    [SCV_UP_INDENT] = { "SD_Upgrades", "LevelIndent" },
};

static cstring_t const ed_sc_keys[C_COUNT] = {
    [C_TAB_PLAYERS] = "WESTRING_SCENTAB_PLAYERS",
    [C_TAB_FORCES] = "WESTRING_SCENTAB_FORCES",
    [C_TAB_TECHTREE] = "WESTRING_SCENTAB_TECHTREE",
    [C_TAB_ABILITIES] = "WESTRING_SCENTAB_ABILITIES",
    [C_TAB_UPGRADES] = "WESTRING_SCENTAB_UPGRADES",
    [C_TAB_ALLYPRI] = "WESTRING_SCENTAB_ALLYPRIORITIES",
    [C_RESET] = "WESTRING_SCENARIO_RESET",
    [C_NUMBER] = "WESTRING_PLAYERNUMBER",
    [C_NAME] = "WESTRING_PLAYERNAME",
    [C_COLOR] = "WESTRING_PLAYERCOLOR",
    [C_RACE] = "WESTRING_PLAYERRACE",
    [C_CONTROL] = "WESTRING_PLAYERCONTROL",
    [C_FIXEDLOC] = "WESTRING_PLAYERFIXEDLOC",
    [C_RACE_SELECTABLE] = "WESTRING_RACE_SELECTABLE",
    [C_RACE_HUMAN] = "WESTRING_RACE_HUMAN",
    [C_RACE_ORC] = "WESTRING_RACE_ORC",
    [C_RACE_UNDEAD] = "WESTRING_RACE_UNDEAD",
    [C_RACE_NIGHTELF] = "WESTRING_RACE_NIGHTELF",
    [C_RACE_NEUTRAL] = "WESTRING_RACE_NEUTRAL",
    [C_CTRL_USER] = "WESTRING_PLAYER_HUMAN",
    [C_CTRL_COMPUTER] = "WESTRING_PLAYER_COMPUTER",
    [C_CTRL_NEUTRAL] = "WESTRING_PLAYER_NEUTRAL",
    [C_CTRL_RESCUE] = "WESTRING_PLAYER_RESCUE",
    [C_CTRL_NONE] = "WESTRING_NONE",
    [C_PLAYER] = "WESTRING_PLAYER",
    [C_FORCE] = "WESTRING_ICON_FORCE",
    [C_CUSTOMFORCES] = "WESTRING_USECUSTOMFORCES",
    [C_CUSTOMPLAYERS] = "WESTRING_USECUSTOMPLAYERS",
    [C_FORCE_ADD] = "WESTRING_FORCEPROPS_ADD",
    [C_FORCE_REMOVE] = "WESTRING_FORCEPROPS_REMOVE",
    [C_FORCE_RENAME] = "WESTRING_FORCEPROPS_RENAME",
    [C_ALLIED] = "WESTRING_ALLIED",
    [C_ALLIEDVICTORY] = "WESTRING_ALLIEDVICTORY",
    [C_SHAREVISION] = "WESTRING_SHAREVISION",
    [C_SHARECONTROL] = "WESTRING_SHARECONTROL",
    [C_SHARECONTROLADV] = "WESTRING_SHARECONTROLADV",
    [C_ALLYPRI_CUSTOM] = "WESTRING_ALLYPRI_CUSTOM",
    [C_PLAYERS] = "WESTRING_PLAYERS",
    [C_PRI_NONE] = "WESTRING_ALLYPRI_PRIORITYNONE",
    [C_PRI_LOW] = "WESTRING_ALLYPRI_PRIORITYLOW",
    [C_PRI_HIGH] = "WESTRING_ALLYPRI_PRIORITYHIGH",
    [C_CUSTOMTECHTREE] = "WESTRING_USECUSTOMTECHTREE",
    [C_CUSTOMABILITIES] = "WESTRING_USECUSTOMABILITIES",
    [C_CUSTOMUPGRADES] = "WESTRING_USECUSTOMUPGRADES",
    [C_SELECTALL] = "WESTRING_SELECTALLPLAYERS",
    [C_TECHRACE] = "WESTRING_TECHTREERACE",
    [C_TECHTYPE] = "WESTRING_TECHTREETYPE",
    [C_TECH_UNIT] = "WESTRING_TECHTYPE_NORMAL",
    [C_TECH_HERO] = "WESTRING_TECHTYPE_HERO",
    [C_TECH_BUILDING] = "WESTRING_TECHTYPE_BUILDING",
    [C_TECH_SPECIAL] = "WESTRING_TECHTYPE_SPECIAL",
    [C_TECH_ITEM] = "WESTRING_TECHTYPE_ITEM",
    [C_ABIL_UNIT] = "WESTRING_ABILTYPE_UNIT",
    [C_ABIL_HERO] = "WESTRING_ABILTYPE_HERO",
    [C_ABIL_ITEM] = "WESTRING_ABILTYPE_ITEM",
    [C_MELEE] = "WESTRING_MELEE",
    [C_CAMPAIGN] = "WESTRING_CAMPAIGN",
    [C_TECHNAME] = "WESTRING_TECHTREENAMELABEL",
    [C_ABILNAME] = "WESTRING_ABILITYNAMELABEL",
    [C_AVAILABLE] = "WESTRING_TECHTREEAVAILABLELABEL",
    [C_UPGRADESRACE] = "WESTRING_UPGRADESRACE",
    [C_UP_UNAVAILABLE] = "WESTRING_UPGRADE_UNAVAILABLE",
    [C_UP_AVAILABLE] = "WESTRING_UPGRADE_AVAILABLE",
    [C_UP_RESEARCHED] = "WESTRING_UPGRADE_RESEARCHED",
};

edScenData_t eds;

/* A table's race as a race menu entry: Neutral for every race the others do not name. */
static uint32_t Ed_ScenRace(cstring_t race) {
    FOR_LOOP(r, ED_SCEN_RACES - 1) if (race && !strcmp(race, ed_sc_races[r])) return r;
    return ED_SCEN_RACES - 1;
}

/* The dialog's parts and numbers from UI\WorldEditLayout.txt, each page part's origin added; one the file lacks is
 * logged and stays 0. */
static void Ed_LoadScenLayout(void) {
    char *text = Ed_ReadText("UI\\WorldEditLayout.txt");
    stbIniCache_t ini = { 0 };
    if (!text || !Stb_IniCacheLoadBuffer(&ini, text)) return free(text);
    FOR_LOOP(p, SC_COUNT) {
        char key[ED_MAX_STRING];
        edRect_t *r = &eds.parts[p];
        snprintf(key, sizeof(key), "%s_Pos", ed_sc_parts[p].key);
        cstring_t const pos = Stb_IniCacheFind(&ini, ed_sc_parts[p].section, key);
        snprintf(key, sizeof(key), "%s_Size", ed_sc_parts[p].key);
        cstring_t const size = Stb_IniCacheFind(&ini, ed_sc_parts[p].section, key);
        if (pos) sscanf(pos, "%d , %d", &r->x, &r->y);
        if (size) sscanf(size, "%d , %d", &r->w, &r->h);
        if (!pos && !size)
            fprintf(stderr, "editor: UI\\WorldEditLayout.txt has no %s_Pos or _Size in [%s]\n", ed_sc_parts[p].key,
                    ed_sc_parts[p].section);
    }
    FOR_LOOP(v, SCV_COUNT) {
        cstring_t const value = Stb_IniCacheFind(&ini, ed_sc_values[v].section, ed_sc_values[v].key);
        eds.values[v] = value ? atoi(value) : 0;
        if (!value)
            fprintf(stderr, "editor: UI\\WorldEditLayout.txt has no %s in [%s]\n", ed_sc_values[v].key,
                    ed_sc_values[v].section);
    }
    edRect_t const pane = eds.parts[SC_PANE];
    FOR_LOOP(p, SC_COUNT) if (ed_sc_parts[p].org == ORG_PAGE) eds.parts[p].x += pane.x, eds.parts[p].y += pane.y;
    Stb_IniCacheFree(&ini);
    free(text);
}

/* The abilities of Units\AbilityData.slk by id, named from their profile files; the page lists those useInEditor
 * marks, by AbilityData.slk's hero and item columns. */
static void Ed_LoadAbilities(stbIniCache_t const *strings) {
    edAbilityRow_t *rows = NULL;
    stbIniCache_t profile = { 0 };
    uint32_t const n = Ed_LoadSlk("Units\\AbilityData.slk", ed_ability_schema, (void **)&rows, sizeof(*rows));
    char *text = n ? Ed_ReadProfile(ed_ability_files, sizeof(ed_ability_files) / sizeof(*ed_ability_files)) : NULL;
    if (text && !Stb_IniCacheLoadBuffer(&profile, text)) fprintf(stderr, "editor: the ability profiles do not parse\n");
    if (n && !(eds.abilities = calloc(n, sizeof(*eds.abilities))))
        fprintf(stderr, "editor: out of memory for Units\\AbilityData.slk's %u abilities\n", n);
    FOR_LOOP(i, eds.abilities ? n : 0) {
        edTechRow_t *a = &eds.abilities[ARRAY_COUNT(eds.abilities)++];
        Ed_ProfileButton(strings, &profile, rows[i].id, &a->b);
        a->race = Ed_ScenRace(rows[i].race), a->type = rows[i].item ? 2 : rows[i].hero ? 1 : 0;
        a->tft = rows[i].version >= 1, a->shown = rows[i].useInEditor;
    }
    FS_SLKFreeRows(ed_ability_schema, rows, n, sizeof(*rows));
    Stb_IniCacheFree(&profile), free(text);
}

/* The upgrades of Units\UpgradeData.slk, each with its levels' names (the profile's Name, one a level) and its
 * first level's icon. TODO: World Editor shows each level's own icon (Art lists one a level); the editor shows the
 * first for all. */
static void Ed_LoadUpgrades(stbIniCache_t const *strings) {
    edUpgradeRow_t *rows = NULL;
    stbIniCache_t profile = { 0 };
    uint32_t const n = Ed_LoadSlk("Units\\UpgradeData.slk", ed_upgrade_schema, (void **)&rows, sizeof(*rows));
    char *text = n ? Ed_ReadProfile(ed_upgrade_files, sizeof(ed_upgrade_files) / sizeof(*ed_upgrade_files)) : NULL;
    if (text && !Stb_IniCacheLoadBuffer(&profile, text)) fprintf(stderr, "editor: the upgrade profiles do not parse\n");
    if (n && !(eds.upgrades = calloc(n, sizeof(*eds.upgrades))))
        fprintf(stderr, "editor: out of memory for Units\\UpgradeData.slk's %u upgrades\n", n);
    FOR_LOOP(i, eds.upgrades ? n : 0) {
        char sec[5];
        edTechRow_t *u = &eds.upgrades[ARRAY_COUNT(eds.upgrades)++];
        snprintf(sec, sizeof(sec), "%.4s", (char const *)&rows[i].id);
        cstring_t const names = Stb_IniCacheFind(&profile, sec, "Name");
        Ed_ProfileButton(strings, &profile, rows[i].id, &u->b);
        u->race = Ed_ScenRace(rows[i].race), u->levels = MAX(rows[i].levels, 1), u->tft = rows[i].version >= 1;
        u->shown = true, u->names = strdup(names ? names : sec);
        if (!u->names) fprintf(stderr, "editor: out of memory for %s's names\n", sec), u->shown = false;
    }
    FS_SLKFreeRows(ed_upgrade_schema, rows, n, sizeof(*rows));
    Stb_IniCacheFree(&profile), free(text);
}

bool Ed_IsAbility(uint32_t id) {
    FOR_EACH_ARRAY(edTechRow_t, a, eds.abilities) if (a->b.value == id) return true;
    return false;
}

void Ed_FreeScen(void) {
    FOR_EACH_ARRAY(edTechRow_t, u, eds.upgrades) free(u->names);
    free(eds.abilities), free(eds.upgrades);
    memset(&eds, 0, sizeof(eds));
}

/* Everything the dialog shows from World Editor's data; called with the strings open (ed_we.c's Ed_LoadStrings). */
void Ed_LoadScen(stbIniCache_t const *strings) {
    Ed_FreeScen();
    FOR_LOOP(s, C_COUNT) Ed_Resolve(strings, ed_sc_keys[s], eds.text[s]);
    Ed_LoadScenLayout();
    Ed_LoadAbilities(strings);
    Ed_LoadUpgrades(strings);
}
