/*
 * t_upgrade_map.c - a map's own upgrades (g_upgrade_map.c, war3map.w3q) through the game's research path: a custom
 * upgrade as the editor's Object Editor writes it (KGS TD's income upgrade: ten levels, gold 100 and 50 more a level,
 * a name for a level) costs, levels and names itself as the map says, a field the map leaves alone is its base's, a
 * standard upgrade the map changes plays changed, and both are gone with the map. The table and the profile texts are
 * the test's own, no retail row's.
 */
#ifdef BZ_TESTS
#include "test.h"
#include "../g_local.h"
#include "../g_unitrow.h"

edict_t *alloc_test_unit(uint32_t code, float x, float y);
void reset_entities(void);
void setup_test_world(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

#define TQ(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define TQ_BASE TQ('R', 'Q', 'b', 's') /* the test's standard upgrade */
#define TQ_NEW TQ('R', '0', '0', '0')  /* the map's custom upgrade of it */
#define TQ_INT(id, value) { TQ id, mod_int, 0, 0, &(int32_t){ value } }
#define TQ_TEXT(id, level, text) { TQ id, mod_string, level, 0, text }

static char const tq_upgrades[] =
    "ID;PWXL;N;E\nB;X10;Y2;D0\n"
    "C;X1;Y1;K\"upgradeid\"\nC;X2;K\"maxlevel\"\nC;X3;K\"goldbase\"\nC;X4;K\"goldmod\"\nC;X5;K\"lumberbase\"\n"
    "C;X6;K\"lumbermod\"\nC;X7;K\"timebase\"\nC;X8;K\"timemod\"\nC;X9;K\"effect1\"\nC;X10;K\"base1\"\n"
    "C;X1;Y2;K\"RQbs\"\nC;X2;K3\nC;X3;K130\nC;X4;K45\nC;X5;K20\nC;X6;K15\nC;X7;K33\nC;X8;K7\nC;X9;K\"rhpx\"\n"
    "C;X10;K12\nE\n";

static cstring_t const tq_texts =
    "[RQbs]\nName=Iron,Steel,Mithril\nTip=To Iron,To Steel\n"
    "Ubertip=\"More damage, a little\",\"Even more\",\"The most\"\nHotkey=I,S,M\n"
    "Art=Iron.blp,Steel.blp,Mithril.blp\nButtonpos=1,2\nRequires1=hXbl\n";

/* The map's object data as CM_ReadUpgrades leaves it: the custom upgrade's record and the changed standard one's. */
static unitModification_t tq_new_mods[] = {
    TQ_TEXT(('g','n','a','m'), 1, "Wave Income"),
    TQ_INT(('g','l','v','l'), 10),
    TQ_INT(('g','g','l','b'), 100),
    TQ_INT(('g','g','l','m'), 50),
    TQ_INT(('g','l','m','b'), 0),
    TQ_INT(('g','l','m','m'), 0),
    TQ_INT(('g','t','i','b'), 15),
    TQ_INT(('g','t','i','m'), 5),
    TQ_INT(('g','b','p','x'), 3),
    TQ_TEXT(('g','e','f','1'), 0, ""),
    TQ_TEXT(('g','n','a','m'), 7, "Wave Income, the seventh"),
    TQ_TEXT(('g','a','r','1'), 2, "Second.blp"),
    TQ_TEXT(('g','r','e','q'), 3, "hXca"),
};
static unitModification_t tq_base_mods[] = {
    TQ_INT(('g','g','l','b'), 140),
    TQ_TEXT(('g','t','p','1'), 2, "To the map's Steel"),
};
static unitData_t tq_custom = { TQ_BASE, TQ_NEW, sizeof(tq_new_mods) / sizeof(*tq_new_mods), tq_new_mods };
static unitData_t tq_original = { TQ_BASE, 0, sizeof(tq_base_mods) / sizeof(*tq_base_mods), tq_base_mods };

static cstring_t tq_text(cstring_t id, cstring_t key, uint32_t level) {
    cstring_t const list = FindConfigValue(id, key);
    return list ? G_StringForLevel(list, level) : NULL;
}

TEST(wc3_upgrade_map, custom_upgrade_researches_with_the_maps_cost_levels_and_names) {
    gameClient_t *client = &game.clients[0];
    UnitProfile_t profile = { .researches = "R000" };
    mapInfo_t info = { .num_userCreatedUpgrades = 1, .userCreatedUpgrades = &tq_custom };
    slkTestData_t *rows = parse_slk_string(tq_upgrades), *old = G_SetSLKRows("UpgradeData", rows);
    int32_t next = 0;
    char reason[128];

    reset_entities(); setup_test_world();
    edict_t *producer = alloc_test_unit(TQ('h','b','l','a'), 0, 0);
    T_ASSERT(G_TestPushAbilityConfig(tq_texts));
    memset(client->tech, 0, sizeof(client->tech));
    producer->data.UnitProfile = &profile;
    producer->s.flags |= EF_BUILDING;
    producer->runtime.flags |= UNIT_BALANCE_BUILDING;
    producer->s.player = client->ps.number;
    client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 1000;
    client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 300;

    /* Before the map's data: no such upgrade. */
    T_EQ(G_UpgradeData(TQ_NEW)->id, 0u);
    T_NULL(FindConfigValue("R000", "Name"));
    T_ASSERT(!G_QueueResearch(producer, TQ_NEW));

    G_SetMapUpgradeOverrides(&info);
    UpgradeData_t const *row = G_UpgradeData(TQ_NEW);
    T_ASSERT(row == G_MapUpgradeData(TQ_NEW) && row->id == TQ_NEW && row->maxLevel == 10);
    T_ASSERT(row->effect[0] == 0 && row->effectBase[0] == 12.0f); /* None; a field left alone is the base's */
    T_EQ(G_UpgradeGoldCost(TQ_NEW, 1), 100);
    T_EQ(G_UpgradeGoldCost(TQ_NEW, 7), 400);
    T_EQ(G_UpgradeLumberCost(TQ_NEW, 10), 0);
    T_FEQ(G_UpgradeResearchTime(TQ_NEW, 3), 25.0f, 0.001f);
    /* A level's text: the map's, else the base's of that level, its last past the base's levels. */
    T_STREQ(FindConfigValue("R000", "Name"), "Wave Income,Steel,Mithril,Mithril,Mithril,Mithril,"
                                             "\"Wave Income, the seventh\",Mithril,Mithril,Mithril");
    T_STREQ(tq_text("R000", "Name", 1), "Wave Income");
    T_STREQ(tq_text("R000", "Name", 2), "Steel");
    T_STREQ(tq_text("R000", "Name", 7), "Wave Income, the seventh");
    T_STREQ(tq_text("R000", "Name", 10), "Mithril");
    T_STREQ(tq_text("R000", "Art", 2), "Second.blp");
    T_STREQ(tq_text("R000", "Art", 3), "Mithril.blp");
    T_STREQ(FindConfigValue("R000", "Tip"), "To Iron,To Steel"); /* no level changed: the base's list */
    T_STREQ(tq_text("R000", "Ubertip", 1), "More damage, a little");
    T_STREQ(FindConfigValue("R000", "Buttonpos"), "3,2");
    T_STREQ(FindConfigValue("R000", "Requires1"), "hXbl");
    T_STREQ(FindConfigValue("R000", "Requires2"), "hXca"); /* level 3's key */
    /* The base is untouched by its custom upgrade. */
    T_EQ(G_UpgradeGoldCost(TQ_BASE, 1), 130);
    T_STREQ(FindConfigValue("RQbs", "Name"), "Iron,Steel,Mithril");
    T_STREQ(FindConfigValue("RQbs", "Buttonpos"), "1,2");

    /* The research path: the first level charges 100 gold and no lumber, the seventh 400, the tenth is the last. */
    T_EQ(G_GetResearchCommandState(client, producer, TQ_NEW, &next, reason, sizeof(reason)), BUILD_COMMAND_AVAILABLE);
    T_EQ(next, 1);
    T_ASSERT(G_QueueResearch(producer, TQ_NEW));
    T_EQ(client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 900);
    T_EQ(client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER], 300);
    T_ASSERT(G_CancelTrainingQueueItem(producer, 0, true));
    T_EQ(client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 1000);
    G_SetPlayerTechResearched(client, TQ_NEW, 6);
    T_EQ(G_GetResearchCommandState(client, producer, TQ_NEW, &next, reason, sizeof(reason)), BUILD_COMMAND_AVAILABLE);
    T_EQ(next, 7);
    T_ASSERT(G_QueueResearch(producer, TQ_NEW));
    T_EQ(G_GetResearch(producer->build)->level, 7);
    T_EQ(client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 600);
    T_ASSERT(G_CancelTrainingQueueItem(producer, 0, true));
    G_SetPlayerTechResearched(client, TQ_NEW, 9);
    T_EQ(G_GetResearchCommandState(client, producer, TQ_NEW, &next, reason, sizeof(reason)), BUILD_COMMAND_AVAILABLE);
    T_EQ(next, 10);
    G_SetPlayerTechResearched(client, TQ_NEW, 10);
    T_EQ(G_GetResearchCommandState(client, producer, TQ_NEW, &next, reason, sizeof(reason)), BUILD_COMMAND_HIDDEN);

    /* The map gone, so is its upgrade. */
    G_SetPlayerTechResearched(client, TQ_NEW, 0);
    G_SetMapUpgradeOverrides(NULL);
    T_EQ(G_UpgradeData(TQ_NEW)->id, 0u);
    T_NULL(G_MapUpgradeData(TQ_NEW));
    T_NULL(FindConfigValue("R000", "Name"));
    T_ASSERT(!G_QueueResearch(producer, TQ_NEW));

    G_TestPopAbilityConfig();
    G_SetSLKRows("UpgradeData", old);
    free_slk_rows(rows);
}

TEST(wc3_upgrade_map, changed_standard_upgrade_plays_changed_and_its_custom_copy_starts_from_it) {
    mapInfo_t info = { .num_originalUpgrades = 1, .originalUpgrades = &tq_original, .num_userCreatedUpgrades = 1,
                       .userCreatedUpgrades = &(unitData_t){ TQ_BASE, TQ('R','0','0','1'), 0, NULL } };
    slkTestData_t *rows = parse_slk_string(tq_upgrades), *old = G_SetSLKRows("UpgradeData", rows);

    T_ASSERT(G_TestPushAbilityConfig(tq_texts));
    G_SetMapUpgradeOverrides(&info);
    T_EQ(G_UpgradeGoldCost(TQ_BASE, 1), 140);
    T_EQ(G_UpgradeGoldCost(TQ_BASE, 2), 185); /* the increment is the table's */
    T_EQ(G_UpgradeData(TQ_BASE)->maxLevel, 3);
    T_EQ(G_StandardUpgradeData(TQ_BASE)->goldBase, 130); /* the table itself is not written */
    T_STREQ(FindConfigValue("RQbs", "Tip"), "To Iron,To the map's Steel,To Steel"); /* level 3: the base's last */
    T_STREQ(FindConfigValue("RQbs", "Name"), "Iron,Steel,Mithril"); /* a text it leaves alone: the profile's */
    /* A custom upgrade with no change of its own starts from stock RQbs, not the edited original (retail 1.29.2, #2825). */
    T_EQ(G_UpgradeGoldCost(TQ('R','0','0','1'), 1), 130);
    T_EQ(G_UpgradeData(TQ('R','0','0','1'))->id, TQ('R','0','0','1'));
    T_STREQ(FindConfigValue("R001", "Tip"), "To Iron,To Steel");
    T_STREQ(FindConfigValue("R001", "Name"), "Iron,Steel,Mithril");

    G_SetMapUpgradeOverrides(NULL);
    T_EQ(G_UpgradeGoldCost(TQ_BASE, 1), 130);
    T_STREQ(FindConfigValue("RQbs", "Tip"), "To Iron,To Steel");
    T_EQ(G_UpgradeData(TQ('R','0','0','1'))->id, 0u);

    G_TestPopAbilityConfig();
    G_SetSLKRows("UpgradeData", old);
    free_slk_rows(rows);
}

/* A record the game cannot play is said, not dropped in silence: a base no table has makes no upgrade. */
TEST(wc3_upgrade_map, custom_upgrade_of_an_unknown_base_is_no_upgrade) {
    mapInfo_t info = { .num_userCreatedUpgrades = 1,
                       .userCreatedUpgrades = &(unitData_t){ TQ('R','Q','n','o'), TQ('R','0','0','2'), 0, NULL } };
    slkTestData_t *rows = parse_slk_string(tq_upgrades), *old = G_SetSLKRows("UpgradeData", rows);
    G_SetMapUpgradeOverrides(&info);
    T_NULL(G_MapUpgradeData(TQ('R','0','0','2')));
    T_EQ(G_UpgradeData(TQ('R','0','0','2'))->id, 0u);
    G_SetMapUpgradeOverrides(NULL);
    G_SetSLKRows("UpgradeData", old);
    free_slk_rows(rows);
}
#endif
