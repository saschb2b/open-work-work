#ifdef BZ_TESTS
/* Command-card hotkey sweep (issue #2761): custom w3u/w3t/w3a/w3q TRIGSTR_ and mod_char hotkeys,
 * cleared uhot overrides, multi-level hero ability hotkeys, Escape keycode (27/512) on Cancel buttons,
 * Hero Revive/Awaken hotkeys, and Quick Cast wrapper dispatch to upgrade/research/shop buttons. */
#include "t_utils.h"
#include "../units/stock.h"

#define CCH(a, b, c, d) MAKEFOURCC(a, b, c, d)

static char const cch_balance_slk[] =
    "C;Y1;X1;K\"unitBalanceID\"\nC;X2;K\"goldcost\"\nC;X3;K\"lumbercost\"\nC;X4;K\"fmade\"\n"
    "C;X5;K\"fused\"\nC;X6;K\"bldtm\"\nC;X7;K\"HP\"\nC;X8;K\"isbldg\"\nC;X9;K\"stockMax\"\n"
    "C;X10;K\"stockRegen\"\nC;X11;K\"stockStart\"\nC;X12;K\"STR\"\nC;X13;K\"AGI\"\nC;X14;K\"INT\"\n"
    "C;Y2;X1;K\"hwtw\"\nC;X2;K30\nC;X3;K0\nC;X4;K0\nC;X5;K0\nC;X6;K10\nC;X7;K300\nC;X8;K1\n"
    "C;Y3;X1;K\"hgtw\"\nC;X2;K80\nC;X3;K0\nC;X4;K0\nC;X5;K0\nC;X6;K20\nC;X7;K500\nC;X8;K1\n"
    "C;Y4;X1;K\"nmer\"\nC;X2;K0\nC;X3;K0\nC;X4;K0\nC;X5;K0\nC;X6;K1\nC;X7;K1000\nC;X8;K1\n"
    "C;Y5;X1;K\"hfoo\"\nC;X2;K50\nC;X3;K0\nC;X4;K0\nC;X5;K1\nC;X6;K10\nC;X7;K420\nC;X8;K0\nC;X9;K5\nC;X10;K10\nC;X11;K0\n"
    "C;Y6;X1;K\"hkni\"\nC;X2;K50\nC;X3;K0\nC;X4;K0\nC;X5;K1\nC;X6;K10\nC;X7;K800\nC;X8;K0\nC;X9;K5\nC;X10;K10\nC;X11;K0\n"
    "C;Y7;X1;K\"hpea\"\nC;X2;K75\nC;X3;K0\nC;X4;K0\nC;X5;K1\nC;X6;K10\nC;X7;K220\nC;X8;K0\n"
    "C;Y8;X1;K\"htow\"\nC;X2;K385\nC;X3;K0\nC;X4;K12\nC;X5;K0\nC;X6;K60\nC;X7;K1500\nC;X8;K1\n"
    "C;Y9;X1;K\"Hpal\"\nC;X2;K425\nC;X3;K0\nC;X4;K0\nC;X5;K5\nC;X6;K55\nC;X7;K650\nC;X8;K0\nC;X12;K22\nC;X13;K13\nC;X14;K17\nE\n";

static char const cch_ui_slk[] =
    "C;Y1;X1;K\"unitUIID\"\nC;X2;K\"file\"\n"
    "C;Y2;X1;K\"hwtw\"\nC;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\n"
    "C;Y3;X1;K\"hgtw\"\nC;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\n"
    "C;Y4;X1;K\"nmer\"\nC;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\n"
    "C;Y5;X1;K\"hfoo\"\nC;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\n"
    "C;Y6;X1;K\"hkni\"\nC;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\n"
    "C;Y7;X1;K\"hpea\"\nC;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\n"
    "C;Y8;X1;K\"htow\"\nC;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\n"
    "C;Y9;X1;K\"Hpal\"\nC;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\nE\n";

static char const cch_profile_slk[] =
    "C;Y1;X1;K\"id\"\nC;X2;K\"Art\"\nC;X3;K\"Hotkey\"\nC;X4;K\"Tip\"\nC;X5;K\"Upgrade\"\nC;X6;K\"Trains\"\nC;X7;K\"Revivetip\"\nC;X8;K\"Awakentip\"\n"
    "C;Y2;X1;K\"hwtw\"\nC;X2;K\"BTNHumanWatchTower.blp\"\nC;X3;K\"T\"\nC;X4;K\"Scout Tower\"\nC;X5;K\"hgtw\"\n"
    "C;Y3;X1;K\"hgtw\"\nC;X2;K\"BTNGuardTower.blp\"\nC;X3;K\"G\"\nC;X4;K\"Guard Tower\"\n"
    "C;Y4;X1;K\"nmer\"\nC;X2;K\"BTNMercenaryCamp.blp\"\nC;X4;K\"Mercenary Camp\"\n"
    "C;Y5;X1;K\"hfoo\"\nC;X2;K\"BTNFootman.blp\"\nC;X3;K\"F\"\nC;X4;K\"Footman\"\n"
    "C;Y6;X1;K\"hkni\"\nC;X2;K\"BTNKnight.blp\"\nC;X3;K\"K\"\nC;X4;K\"Knight\"\n"
    "C;Y7;X1;K\"hpea\"\nC;X2;K\"BTNPeasant.blp\"\nC;X3;K\"P\"\nC;X4;K\"Peasant\"\n"
    "C;Y8;X1;K\"htow\"\nC;X2;K\"BTNTownHall.blp\"\nC;X3;K\"H\"\nC;X4;K\"Town Hall\"\nC;X6;K\"hpea\"\n"
    "C;Y9;X1;K\"Hpal\"\nC;X2;K\"BTNHeroPaladin.blp\"\nC;X3;K\"L\"\nC;X4;K\"Paladin\"\nC;X7;K\"Revive Paladin\"\nC;X8;K\"Awaken Paladin\"\nE\n";

static char const cch_item_slk[] =
    "C;Y1;X1;K\"itemID\"\nC;X2;K\"file\"\nC;X3;K\"goldcost\"\nC;X4;K\"stockMax\"\nC;X5;K\"stockRegen\"\n"
    "C;Y2;X1;K\"phea\"\nC;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\nC;X3;K50\nC;X4;K5\nC;X5;K10\nE\n";

static char const cch_upgrade_slk[] =
    "C;Y1;X1;K\"upgradeid\"\nC;X2;K\"maxlevel\"\nC;X3;K\"goldbase\"\nC;X4;K\"timebase\"\n"
    "C;Y2;X1;K\"Rhme\"\nC;X2;K3\nC;X3;K100\nC;X4;K10\nE\n";

static char const cch_ability_slk[] =
    "C;Y1;X1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"hero\"\n"
    "C;Y2;X1;K\"AHds\"\nC;X2;K\"AHds\"\nC;X3;K3\nC;X4;K1\nE\n";

static char const cch_config_txt[] =
    "[hpea]\nArt=BTNPeasant.blp\nHotkey=P\nTip=Train Peasant\n"
    "[phea]\nArt=BTNPotionGreenSmall.blp\nHotkey=P\nTip=Healing Potion\nButtonpos=0,0\n"
    "[Rhme]\nArt=BTNSteelMelee.blp\nHotkey=S,S,S\nTip=Iron,Steel,Mithril\nButtonpos=0,0\n"
    "[AHds]\nArt=BTNDivineIntervention.blp\nResearchArt=BTNDivineIntervention.blp\n"
    "Hotkey=D\nUnhotkey=U\nResearchhotkey=D\nTip=Shield 1,Shield 2,Shield 3\nButtonpos=1,2\nResearchbuttonpos=1,0\n"
    "[CmdCancel]\nArt=BTNCancel.blp\nButtonpos=3,2\nTip=Cancel (ESC)\nHotkey=27\n"
    "[CmdCancelBuild]\nArt=BTNCancel.blp\nButtonpos=3,2\nTip=Cancel (ESC)\nHotkey=27\n";

typedef struct {
    slkTestData_t *bal, *old_bal, *ui, *old_ui, *prof, *old_prof;
    slkTestData_t *items, *old_items, *upgs, *old_upgs, *abils, *old_abils;
    mapInfo_t const *old_mapinfo;
    gameClient_t *old_ui_client;
    edict_t *player;
    gameClient_t *client;
} cchFixture_t;

static void cch_begin(cchFixture_t *f, mapInfo_t *mapinfo) {
    memset(f, 0, sizeof(*f));
    reset_entities();
    setup_test_world();
    G_ResetCustomKeys();
    f->old_mapinfo = level.mapinfo;
    f->old_ui_client = ui_current_client;
    f->bal = parse_slk_string(cch_balance_slk); f->old_bal = G_SetSLKRows("UnitBalance", f->bal);
    f->ui = parse_slk_string(cch_ui_slk); f->old_ui = G_SetSLKRows("UnitUI", f->ui);
    f->prof = parse_slk_string(cch_profile_slk); f->old_prof = G_SetProfileRows(f->prof);
    f->items = parse_slk_string(cch_item_slk); f->old_items = G_SetSLKRows("ItemData", f->items);
    f->upgs = parse_slk_string(cch_upgrade_slk); f->old_upgs = G_SetSLKRows("UpgradeData", f->upgs);
    f->abils = parse_slk_string(cch_ability_slk); f->old_abils = G_SetSLKRows("AbilityData", f->abils);
    T_ASSERT(G_TestPushAbilityConfig(cch_config_txt));
    if (mapinfo) {
        level.mapinfo = mapinfo;
        G_SetMapUnitOverrides(mapinfo);
        G_SetMapAbilityOverrides(mapinfo);
        G_SetMapUpgradeOverrides(mapinfo);
    }
    f->player = G_GetPlayerEntityByNumber(0);
    f->client = f->player->client;
    f->client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 5000;
    f->client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 5000;
    f->client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = 50;
    ui_current_client = f->client;
}

static void cch_end(cchFixture_t *f) {
    ui_current_client = f->old_ui_client;
    G_ResetCustomKeys();
    G_SetMapUpgradeOverrides(NULL);
    G_SetMapAbilityOverrides(NULL);
    G_SetMapUnitOverrides(NULL);
    level.mapinfo = f->old_mapinfo;
    G_TestPopAbilityConfig();
    free_slk_rows(G_SetSLKRows("AbilityData", f->old_abils)); free_slk_rows(f->old_abils);
    free_slk_rows(G_SetSLKRows("UpgradeData", f->old_upgs)); free_slk_rows(f->old_upgs);
    free_slk_rows(G_SetSLKRows("ItemData", f->old_items)); free_slk_rows(f->old_items);
    free_slk_rows(G_SetProfileRows(f->old_prof)); free_slk_rows(f->old_prof);
    free_slk_rows(G_SetSLKRows("UnitUI", f->old_ui)); free_slk_rows(f->old_ui);
    free_slk_rows(G_SetSLKRows("UnitBalance", f->old_bal)); free_slk_rows(f->old_bal);
    reset_entities();
    setup_test_world();
}

/* Custom tower upgrade with war3map.w3u uhot="TRIGSTR_101" -> "G" must resolve to 'G' (not 'T')
 * and start the upgrade when dispatched via quickcast wrapper. */
TEST(wc3_command_card_hotkeys, tower_upgrade_custom_unit_trigstr_hotkey) {
    mapTrigStr_t s_g = { .id = 101, .text = "G" };
    unitModification_t tower_mods[] = { { CCH('u','u','p','t'), mod_string, 0, 0, "h001" } };
    unitModification_t upg_mods[] = { { CCH('u','h','o','t'), mod_string, 0, 0, "TRIGSTR_101" } };
    unitData_t units[] = {
        { .originalUnitID = CCH('h','w','t','w'), .newUnitID = CCH('h','0','0','0'), .numbeOfModifications = 1, .modifications = tower_mods },
        { .originalUnitID = CCH('h','g','t','w'), .newUnitID = CCH('h','0','0','1'), .numbeOfModifications = 1, .modifications = upg_mods },
    };
    mapInfo_t info = { .strings = &s_g, .num_userCreatedUnits = 2, .userCreatedUnits = units };
    cchFixture_t f;
    gameCommandButton_t buttons[12];

    cch_begin(&f, &info);
    edict_t *tower = unit_create(0, CCH('h','0','0','0'), &(vec2_t){ 0, 0 }, 270.0f);
    T_NOT_NULL(tower);
    G_SelectEntity(f.client, tower);
    uint8_t const n = G_GetCommandButtons(tower, buttons, 12);
    gameCommandButton_t *upg = NULL;
    FOR_LOOP(i, n) if (!strcmp(buttons[i].command, "h001")) upg = &buttons[i];
    T_NOT_NULL(upg);
    if (upg) {
        T_EQ(upg->hotkey, 'G');
        T_EQ(upg->building_upgrade, 1);
    }
    G_ClientCommand(f.player, 6, (cstring_t[]){ "quickcast", "-", "100", "100", "upgrade", "h001" });
    T_ASSERT(G_BuildingUpgradeActive(tower));
    cch_end(&f);
}

/* Summoning Shrine unit shop (Sellunits) with TRIGSTR_, mod_char, and cleared ("") uhot edits. */
TEST(wc3_command_card_hotkeys, summoning_shrine_trigstr_char_and_cleared_uhot) {
    char const ch_w = 'W';
    mapTrigStr_t s_g = { .id = 103, .text = "g" };
    mapTrigStr_t s_q = { .id = 102, .text = "Q", .next = &s_g };
    unitModification_t shrine_mods[] = { { CCH('u','s','e','u'), mod_string, 0, 0, "h002,h003,h004,h005" } };
    unitModification_t m_q[] = { { CCH('u','h','o','t'), mod_string, 0, 0, "TRIGSTR_102" } };
    unitModification_t m_g[] = { { CCH('u','h','o','t'), mod_string, 0, 0, "TRIGSTR_103" } };
    unitModification_t m_clear[] = { { CCH('u','h','o','t'), mod_string, 0, 0, "" } };
    unitModification_t m_char[] = { { CCH('u','h','o','t'), mod_char, 0, 0, (void *)&ch_w } };
    unitData_t units[] = {
        { .originalUnitID = CCH('n','m','e','r'), .newUnitID = CCH('n','0','0','0'), .numbeOfModifications = 1, .modifications = shrine_mods },
        { .originalUnitID = CCH('h','f','o','o'), .newUnitID = CCH('h','0','0','2'), .numbeOfModifications = 1, .modifications = m_q },
        { .originalUnitID = CCH('h','f','o','o'), .newUnitID = CCH('h','0','0','3'), .numbeOfModifications = 1, .modifications = m_g },
        { .originalUnitID = CCH('h','k','n','i'), .newUnitID = CCH('h','0','0','4'), .numbeOfModifications = 1, .modifications = m_clear },
        { .originalUnitID = CCH('h','f','o','o'), .newUnitID = CCH('h','0','0','5'), .numbeOfModifications = 1, .modifications = m_char },
    };
    unitData_t stock[] = {
        { .originalUnitID = CCH('h','p','e','a'), .numbeOfModifications = 1, .modifications = m_clear },
    };
    mapInfo_t info = {
        .strings = &s_q,
        .num_originalUnits = 1, .originalUnits = stock,
        .num_userCreatedUnits = 5, .userCreatedUnits = units,
    };
    cchFixture_t f;
    gameCommandButton_t buttons[12], pea_btn;

    cch_begin(&f, &info);
    edict_t *shrine = unit_create(0, CCH('n','0','0','0'), &(vec2_t){ 0, 0 }, 270.0f);
    edict_t *hall = unit_create(0, CCH('h','t','o','w'), &(vec2_t){ 500, 0 }, 270.0f);
    T_ASSERT(shrine && hall);
    G_SelectEntity(f.client, shrine);
    uint8_t const n = G_GetShopButtons(&(shopItemButtonsParams_t){ .client = f.client, .shop = shrine, .buttons = buttons, .max_buttons = 12 });
    T_EQ(n, 4u);
    FOR_LOOP(i, n) {
        if (!strcmp(buttons[i].command, "h002")) T_EQ(buttons[i].hotkey, 'Q');
        else if (!strcmp(buttons[i].command, "h003")) T_EQ(buttons[i].hotkey, 'g');
        else if (!strcmp(buttons[i].command, "h004")) T_EQ(buttons[i].hotkey, '\0');
        else if (!strcmp(buttons[i].command, "h005")) T_EQ(buttons[i].hotkey, 'W');
    }
    /* Stock unit edited with uhot="" must clear its base hotkey 'P' instead of falling back to profile txt. */
    T_ASSERT(G_BuildCommandButton(hall, "hpea", false, 0, &pea_btn));
    T_EQ(pea_btn.hotkey, '\0');
    /* Quickcast wrapper dispatches shop button purchase. */
    G_ClientCommand(f.player, 6, (cstring_t[]){ "quickcast", "-", "-", "-", "button", "h002" });
    uint32_t spawned = 0;
    FILTER_EDICTS(u, u->inuse && u->class_id == CCH('h','0','0','2')) spawned++;
    T_EQ(spawned, 1u);
    cch_end(&f);
}

/* Custom w3t items (TRIGSTR_, mod_char, cleared uhot) and custom w3q upgrades (per-level TRIGSTR_, mod_char). */
TEST(wc3_command_card_hotkeys, custom_item_and_upgrade_hotkeys) {
    char const ch_v = 'V', ch_m = 'M';
    mapTrigStr_t s_y = { .id = 106, .text = "Y" };
    mapTrigStr_t s_z = { .id = 105, .text = "Z", .next = &s_y };
    mapTrigStr_t s_x = { .id = 104, .text = "X", .next = &s_z };
    unitModification_t i_tr[] = { { CCH('u','h','o','t'), mod_string, 0, 0, "TRIGSTR_104" } };
    unitModification_t i_ch[] = { { CCH('u','h','o','t'), mod_char, 0, 0, (void *)&ch_v } };
    unitModification_t i_cl[] = { { CCH('u','h','o','t'), mod_string, 0, 0, "" } };
    unitData_t items[] = {
        { .originalUnitID = CCH('p','h','e','a'), .newUnitID = CCH('I','0','0','0'), .numbeOfModifications = 1, .modifications = i_tr },
        { .originalUnitID = CCH('p','h','e','a'), .newUnitID = CCH('I','0','0','1'), .numbeOfModifications = 1, .modifications = i_ch },
        { .originalUnitID = CCH('p','h','e','a'), .newUnitID = CCH('I','0','0','2'), .numbeOfModifications = 1, .modifications = i_cl },
    };
    unitModification_t u_mods[] = {
        { CCH('g','h','k','1'), mod_string, 1, 0, "TRIGSTR_105" },
        { CCH('g','h','k','1'), mod_string, 2, 0, "TRIGSTR_106" },
        { CCH('g','h','k','1'), mod_char, 3, 0, (void *)&ch_m },
    };
    unitData_t upgs[] = {
        { .originalUnitID = CCH('R','h','m','e'), .newUnitID = CCH('R','0','0','0'), .numbeOfModifications = 3, .modifications = u_mods },
    };
    mapInfo_t info = {
        .strings = &s_x,
        .num_userCreatedItems = 3, .userCreatedItems = items,
        .num_userCreatedUpgrades = 1, .userCreatedUpgrades = upgs,
    };
    cchFixture_t f;
    gameCommandButton_t btn;

    cch_begin(&f, &info);
    edict_t *hall = unit_create(0, CCH('h','t','o','w'), &(vec2_t){ 0, 0 }, 270.0f);
    T_NOT_NULL(hall);
    T_ASSERT(G_BuildCommandButton(hall, "I000", false, 0, &btn)); T_EQ(btn.hotkey, 'X');
    T_ASSERT(G_BuildCommandButton(hall, "I001", false, 0, &btn)); T_EQ(btn.hotkey, 'V');
    T_ASSERT(G_BuildCommandButton(hall, "I002", false, 0, &btn)); T_EQ(btn.hotkey, '\0');
    T_ASSERT(G_BuildCommandButton(hall, "R000", true, 1, &btn)); T_EQ(btn.hotkey, 'Z');
    T_ASSERT(G_BuildCommandButton(hall, "R000", true, 2, &btn)); T_EQ(btn.hotkey, 'Y');
    T_ASSERT(G_BuildCommandButton(hall, "R000", true, 3, &btn)); T_EQ(btn.hotkey, 'M');
    cch_end(&f);
}

/* Custom w3a ability TRIGSTR_ hotkeys (ahky/auhk/arhk), multi-level hero ability hotkey, quoted/commented values,
 * Escape keycode (27/512) on Cancel buttons, and Altar/Tavern Hero Revive/Awaken hotkeys. */
TEST(wc3_command_card_hotkeys, ability_cancel_and_hero_return_hotkeys) {
    mapTrigStr_t s_v = { .id = 110, .text = "V" };
    mapTrigStr_t s_r = { .id = 109, .text = "R", .next = &s_v };
    mapTrigStr_t s_e = { .id = 108, .text = "E", .next = &s_r };
    mapTrigStr_t s_w = { .id = 107, .text = "W", .next = &s_e };
    unitModification_t a_mods[] = {
        { CCH('a','r','h','k'), mod_string, 0, 0, "TRIGSTR_107" },
        { CCH('a','h','k','y'), mod_string, 0, 0, "TRIGSTR_108" },
        { CCH('a','u','h','k'), mod_string, 0, 0, "TRIGSTR_109" },
    };
    unitData_t abils[] = {
        { .originalUnitID = CCH('A','H','d','s'), .newUnitID = CCH('A','0','0','0'), .numbeOfModifications = 3, .modifications = a_mods },
    };
    unitModification_t h_mods[] = { { CCH('u','h','o','t'), mod_string, 0, 0, "TRIGSTR_110" } };
    unitData_t units[] = {
        { .originalUnitID = CCH('H','p','a','l'), .newUnitID = CCH('H','0','0','6'), .numbeOfModifications = 1, .modifications = h_mods },
    };
    mapInfo_t info = {
        .strings = &s_w,
        .num_userCreatedAbilities = 1, .userCreatedAbilities = abils,
        .num_userCreatedUnits = 1, .userCreatedUnits = units,
    };
    cchFixture_t f;
    gameCommandButton_t btn;

    cch_begin(&f, &info);
    edict_t *hero = unit_create(0, CCH('H','0','0','6'), &(vec2_t){ 0, 0 }, 270.0f);
    T_NOT_NULL(hero);
    /* Custom w3a ability: research hotkey, normal hotkey, unhotkey (resolved TRIGSTR_). */
    T_ASSERT(G_BuildCommandButton(hero, "A000", true, 1, &btn)); T_EQ(btn.hotkey, 'W');
    T_ASSERT(G_BuildCommandButton(hero, "A000", false, 1, &btn)); T_EQ(btn.hotkey, 'E');
    T_STREQ(FindConfigValue("A000", STR_UNHOTKEY), "R");
    hero->unit_state->ranks[0] = (heroability_t){ .code = CCH('A','H','d','s'), .level = 2 };
    /* Per-level hero ability hotkey from CustomKeys.txt selects level 2's letter. */
    globals.ClientUserText(f.player, "[AHds]\nHotkey=A,B,C\n[CmdCancel]\nHotkey=512\n");
    T_ASSERT(G_BuildCommandButton(hero, "AHds", false, 0, &btn)); T_EQ(btn.hotkey, 'B');
    /* Cancel buttons with Hotkey=27 (CommandStrings.txt) or 512 (CustomKeys.txt) use ASCII ESC (27), never '2'. */
    T_ASSERT(G_BuildCommandButton(hero, STR_CmdCancelBuild, false, 0, &btn)); T_EQ(btn.hotkey, 27);
    T_ASSERT(G_BuildCommandButton(hero, STR_CmdCancel, false, 0, &btn)); T_EQ(btn.hotkey, 27);
    /* Hero Revive (Altar) and Awaken (Tavern) buttons inherit the Hero's resolved hotkey. */
    T_ASSERT(G_BuildHeroReturnButton(hero, HERO_RETURN_REVIVE, 0, &btn)); T_EQ(btn.hotkey, 'V');
    T_ASSERT(G_BuildHeroReturnButton(hero, HERO_RETURN_AWAKEN, 0, &btn)); T_EQ(btn.hotkey, 'V');
    /* Quoted, whitespace-padded, and comment-suffixed hotkeys parse cleanly. */
    T_ASSERT(G_TestPushAbilityConfig(
        "[A001]\nArt=BTNDivineIntervention.blp\nHotkey=\" H \"\nTip=Quoted\n"
        "[A002]\nArt=BTNDivineIntervention.blp\nResearchhotkey=F// Pocket Factory\nResearchArt=BTNDivineIntervention.blp\nResearchtip=PF\n"));
    T_ASSERT(G_BuildCommandButton(hero, "A001", false, 0, &btn)); T_EQ(btn.hotkey, 'H');
    T_ASSERT(G_BuildCommandButton(hero, "A002", true, 1, &btn)); T_EQ(btn.hotkey, 'F');
    G_TestPopAbilityConfig();
    cch_end(&f);
}

#endif
