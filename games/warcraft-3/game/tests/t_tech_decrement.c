#ifdef BZ_TESTS
/*
 * t_tech_decrement.c — BlzDecPlayerTechResearched (1.29.2), the inverse of AddPlayerTechResearched.
 *
 * A tower-defense map resets a round by lowering a player's research with BlzDecPlayerTechResearched(p, 'R000', n).
 * The level falls by n and never below 0; GetPlayerTechCount and GetPlayerTechResearched report it; the producer's
 * command card offers the next level again at that level's cost; the upgrade's unit effects and the requirements its
 * level met are taken back, by the same level-change path research completion and AddPlayerTechResearched use.
 *
 * Fixture: R000 and R001 are no stock rawcodes. R000 (ratx: +4 damage at level 1, +3 per level after) costs 40 gold
 * + 15 and 20 lumber + 5 per level and takes one second; R001 requires R000 (UpgradeFunc Requires). Rhme is the
 * archive's own stock-shaped row (maxlevel 3, no effect columns).
 */

#include "test.h"
#include "../g_local.h"
#include <string.h>

bool run_test_jass_reforged(cstring_t src);
void setup_test_world(void);
void reset_entities(void);
edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
slkTestData_t *parse_slk_string(char const *slk_text);
void free_slk_rows(slkTestData_t *rows);

static char const tech_upgrade_slk[] =
    "ID;PWXL;N;E\n"
    "B;X13;Y3;D0\n"
    "C;X1;Y1;K\"upgradeid\"\nC;X2;K\"class\"\nC;X3;K\"maxlevel\"\nC;X4;K\"goldbase\"\nC;X5;K\"goldmod\"\n"
    "C;X6;K\"lumberbase\"\nC;X7;K\"lumbermod\"\nC;X8;K\"timebase\"\nC;X9;K\"timemod\"\nC;X10;K\"effect1\"\n"
    "C;X11;K\"base1\"\nC;X12;K\"mod1\"\nC;X13;K\"used\"\n"
    "C;X1;Y2;K\"R000\"\nC;X2;K\"melee\"\nC;X3;K3\nC;X4;K40\nC;X5;K15\nC;X6;K20\nC;X7;K5\nC;X8;K1\nC;X9;K0\n"
    "C;X10;K\"ratx\"\nC;X11;K4\nC;X12;K3\nC;X13;K1\n"
    "C;X1;Y3;K\"R001\"\nC;X3;K1\nC;X4;K10\nC;X8;K1\nC;X13;K1\n"
    "E\n";
/* UnitFunc: the producer that researches both. */
static char const tech_profile_slk[] =
    "ID;PWXL;N;E\nB;X2;Y2;D0\n"
    "C;X1;Y1;K\"id\"\nC;X2;K\"Researches\"\n"
    "C;X1;Y2;K\"hbla\"\nC;X2;K\"R000,R001\"\nE\n";
/* UpgradeFunc: per-level art, the button cell, and R001's requirement. */
static char const tech_config[] =
    "[R000]\nArt=BTNR0001.blp,BTNR0002.blp,BTNR0003.blp\nButtonpos=0,0\nTip=Drill 1,Drill 2,Drill 3\n"
    "[R001]\nArt=BTNR0011.blp\nButtonpos=1,0\nTip=Follow-up\nRequires=R000\n";

/* The research button the producer's command card offers for one upgrade: its level, or 0 when there is none. */
static uint32_t tech_offer(edict_t *producer, uint32_t upgrade, bool *disabled) {
    gameCommandButton_t buttons[12];
    char code[5] = { 0 };
    memcpy(code, &upgrade, 4);
    FOR_LOOP(i, G_GetCommandButtons(producer, buttons, 12)) {
        if (strcmp(buttons[i].command, code) || !buttons[i].research) continue;
        if (disabled) *disabled = buttons[i].disabled;
        return buttons[i].level;
    }
    return 0;
}

/* Queue one level at the producer and run the scheduler until the research is done. */
static bool tech_research(edict_t *producer, uint32_t upgrade) {
    if (!G_QueueResearch(producer, upgrade)) return false;
    FOR_LOOP(i, 40) {
        if (!producer->build) return true;
        level.time += FRAMETIME;
        G_RunEntities();
    }
    return !producer->build;
}

/* Researched twice, lowered by one and then past zero: count, unit damage, the offered level and its cost, and the
 * follow-up research the level had unlocked all follow; researching again charges the first level's cost. */
TEST(wc3_tech_decrement, dec_takes_back_a_completed_research) {
    gameClient_t *client = &game.clients[0];
    uint32_t const r000 = MAKEFOURCC('R','0','0','0'), r001 = MAKEFOURCC('R','0','0','1');
    slkTestData_t *upgrade_rows = parse_slk_string(tech_upgrade_slk), *profile_rows = parse_slk_string(tech_profile_slk);
    slkTestData_t *old_upgrades, *old_profiles;
    UnitBalance_t balance;
    edict_t *producer, *footman;
    bool disabled = false;
    uint32_t gold;

    reset_entities();
    setup_test_world();
    client->ps.number = 0;
    client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 1000;
    client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 1000;
    footman = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 128.0f, 0.0f);
    balance = *footman->data.UnitBalance;
    balance.upgrades = "R000";
    footman->data.UnitBalance = &balance;
    footman->s.player = 0;
    footman->unit_state->attack1.numberOfDice = 1;
    footman->unit_state->attack1.damageBase = 10;
    old_upgrades = G_SetSLKRows("UpgradeData", upgrade_rows);
    old_profiles = G_SetProfileRows(profile_rows);
    T_ASSERT(G_TestPushAbilityConfig(tech_config));
    producer = alloc_test_unit(MAKEFOURCC('h','b','l','a'), 0.0f, 0.0f);
    producer->s.player = 0;
    producer->think = monster_think; /* SP_SpawnUnit's per-frame entry, which runs the production queue */

    T_EQ(tech_offer(producer, r000, NULL), 1);
    T_EQ(tech_offer(producer, r001, &disabled), 1);
    T_ASSERT(disabled);
    T_ASSERT(tech_research(producer, r000));
    T_ASSERT(tech_research(producer, r000));
    T_EQ(G_GetPlayerTechResearchedLevel(client, r000), 2);
    T_EQ(footman->unit_state->attack1.damageBase, 17);
    T_EQ(tech_offer(producer, r000, NULL), 3);
    T_EQ(tech_offer(producer, r001, &disabled), 1);
    T_ASSERT(!disabled);

    client->commands_dirty = false;
    T_ASSERT(run_test_jass_reforged(
        "function main takes nothing returns nothing\n"
        "  call BJassAssert(GetPlayerTechCount(Player(0), 'R000', true) == 2, \"researched twice\")\n"
        "  call BlzDecPlayerTechResearched(Player(0), 'R000', 1)\n"
        "  call BJassAssert(GetPlayerTechCount(Player(0), 'R000', true) == 1, \"one level taken back\")\n"
        "  call BJassAssert(GetPlayerTechResearched(Player(0), 'R000', true), \"level 1 remains\")\n"
        "endfunction\n"));
    T_ASSERT(client->commands_dirty);
    T_EQ(footman->unit_state->attack1.damageBase, 14);
    T_EQ(tech_offer(producer, r000, NULL), 2);
    T_EQ(G_UpgradeGoldCost(r000, 2), 55);
    T_EQ(G_UpgradeLumberCost(r000, 2), 25);

    T_ASSERT(run_test_jass_reforged(
        "function main takes nothing returns nothing\n"
        "  call BlzDecPlayerTechResearched(Player(0), 'R000', 5)\n"
        "  call BJassAssert(GetPlayerTechCount(Player(0), 'R000', true) == 0, \"never below zero\")\n"
        "  call BJassAssert(not GetPlayerTechResearched(Player(0), 'R000', true), \"nothing researched\")\n"
        "  call BlzDecPlayerTechResearched(Player(0), 'R000', 1)\n"
        "  call BJassAssert(GetPlayerTechCount(Player(0), 'R000', true) == 0, \"lowering zero keeps zero\")\n"
        "endfunction\n"));
    T_EQ(footman->unit_state->attack1.damageBase, 10);
    T_EQ(tech_offer(producer, r000, NULL), 1);
    T_EQ(tech_offer(producer, r001, &disabled), 1);
    T_ASSERT(disabled);

    gold = client->ps.stats[PLAYERSTATE_RESOURCE_GOLD];
    T_ASSERT(tech_research(producer, r000));
    T_EQ(gold - client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 40);
    T_EQ(G_GetPlayerTechResearchedLevel(client, r000), 1);
    T_EQ(footman->unit_state->attack1.damageBase, 14);

    G_TestPopAbilityConfig();
    G_SetProfileRows(old_profiles);
    free_slk_rows(profile_rows);
    G_SetSLKRows("UpgradeData", old_upgrades);
    free_slk_rows(upgrade_rows);
}

/* The archive's stock-shaped row: scripted levels go down by the count, a zero count changes nothing. */
TEST(wc3_tech_decrement, dec_lowers_a_scripted_stock_level) {
    reset_entities();
    setup_test_world();
    game.clients[0].ps.number = 0;
    game.clients[1].ps.number = 1;
    T_ASSERT(run_test_jass_reforged(
        "function main takes nothing returns nothing\n"
        "  call AddPlayerTechResearched(Player(0), 'Rhme', 3)\n"
        "  call BlzDecPlayerTechResearched(Player(0), 'Rhme', 0)\n"
        "  call BJassAssert(GetPlayerTechCount(Player(0), 'Rhme', true) == 3, \"a zero count\")\n"
        "  call BlzDecPlayerTechResearched(Player(0), 'Rhme', 2)\n"
        "  call BJassAssert(GetPlayerTechCount(Player(0), 'Rhme', true) == 1, \"lowered by two\")\n"
        "  call BJassAssert(GetPlayerTechCount(Player(1), 'Rhme', true) == 0, \"another player's research\")\n"
        "endfunction\n"));
    T_EQ(G_GetPlayerTechResearchedLevel(&game.clients[0], MAKEFOURCC('R','h','m','e')), 1);
}

#endif
