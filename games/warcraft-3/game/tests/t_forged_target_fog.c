#ifdef BZ_TESTS
/*
 * t_forged_target_fog.c — a click names an entity by number, and the server takes it only for an entity in the
 * player's snapshot (#2208, #2138, docs/architecture/fog-leaks.md). A point spell given "select N" aimed at that
 * entity's position, and a right-click ("smart N") on a non-enemy followed it and flashed its ring, both with no fog
 * check: a forged number aimed a Blink at a unit in fog or walked a unit after it.
 */
#include "t_utils.h"
#include "../skills/s_skills.h"

#define FTF_SIGHT 600.0f // world units; the player's one unit sees this far from the origin
#define FTF_NEAR 300.0f // world units; inside that sight and Blink's range
#define FTF_HIDDEN 900.0f // world units; outside the sight, inside Blink's 1000 range
#define FTF_BLINK_ORDER 852525 // order id; Blink's, which the cast issues

static char const ftf_blink_slk[] =
    "ID;PWXL;N;EBB;Y2;X9\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"Cost1\"\n"
    "C;Y1;X4;K\"Cool1\"\nC;Y1;X5;K\"Rng1\"\nC;Y1;X6;K\"DataA1\"\n"
    "C;Y1;X7;K\"DataB1\"\nC;Y1;X8;K\"levels\"\nC;Y1;X9;K\"Area1\"\n"
    "C;Y2;X1;K\"AEbl\"\nC;Y2;X2;K\"AEbl\"\nC;Y2;X3;K\"0\"\n"
    "C;Y2;X4;K\"1\"\nC;Y2;X5;K\"1000\"\nC;Y2;X6;K\"1000\"\n"
    "C;Y2;X7;K\"0\"\nC;Y2;X8;K\"1\"\nC;Y2;X9;K\"200\"\nE\n";

static edict_t *ftf_unit(uint32_t class_id, uint32_t player, float x, float sight) {
    edict_t *unit = alloc_test_unit(class_id, x, 0);
    unit->svflags |= SVF_MONSTER, unit->s.player = player;
    unit->health.value = unit->health.max_value = 100;
    unit->runtime.sight_radius.day = unit->runtime.sight_radius.night = sight;
    return unit;
}

static uint32_t ftf_types[2];

/* Players 0 and 1 human, allied without shared vision; Player 0 connected with fog. */
static void ftf_begin(void) {
    reset_entities(); setup_test_world(); level.time = 1000;
    FOR_LOOP(i, 2) ftf_types[i] = level.mapinfo->players[i].playerType;
    FOR_LOOP(i, 2) ((mapInfo_t *)level.mapinfo)->players[i].playerType = kPlayerTypeHuman; /* "smart" follows an ally */
    memset(level.alliances, 0, sizeof(level.alliances));
    level.alliances[0][1] = level.alliances[1][0] = 1u << ALLIANCE_PASSIVE;
    g_edicts[0].client = &game.clients[0], g_edicts[0].inuse = true;
    game.clients[0].connected = true, game.clients[0].ps.number = 0;
    G_FowInit(); G_FowConnectPlayer(0);
}

static void ftf_end(void) {
    FOR_LOOP(i, 2) ((mapInfo_t *)level.mapinfo)->players[i].playerType = ftf_types[i];
    memset(level.alliances, 0, sizeof(level.alliances));
    game.clients[0].connected = false;
    G_FowShutdown();
}

static void ftf_command(cstring_t verb, edict_t const *target, cstring_t x, cstring_t y) {
    char number[16];
    snprintf(number, sizeof(number), "%u", (unsigned)(target - g_edicts));
    cstring_t argv[] = { verb, number, x, y };
    G_ClientCommand(&g_edicts[0], x ? 4 : 2, argv);
}

TEST(wc3_forged_target_fog, a_point_spell_refuses_a_hidden_entity) {
    static UnitAbilities_t const abilities = { .abilList = "AEbl" };
    slkTestData_t *rows = parse_slk_string(ftf_blink_slk), *old;
    edict_t *caster, *hidden, *seen;
    ftf_begin();
    old = G_SetSLKRows("AbilityData", rows);
    caster = ftf_unit(MAKEFOURCC('E','w','d','n'), 0, 0, FTF_SIGHT);
    caster->data.UnitAbilities = &abilities, caster->stand = unit_stand;
    caster->unit_state->ranks[0] = MAKE(heroability_t, .code = MAKEFOURCC('A','E','b','l'), .level = 1);
    hidden = ftf_unit(MAKEFOURCC('h','f','o','o'), 1, FTF_HIDDEN, 0);
    seen = ftf_unit(MAKEFOURCC('h','f','o','o'), 1, FTF_NEAR, 0);
    G_FowUpdate();
    T_ASSERT(!globals.CanSeeEntity(0, hidden));
    G_SelectEntity(&game.clients[0], caster);
    G_ClientCommand(&g_edicts[0], 2, (cstring_t[]){ "button", "AEbl" });
    T_ASSERT(S_SpellPointTargetMode(&g_edicts[0]));
    ftf_command("select", hidden, NULL, NULL);
    T_ASSERT(G_GetIssuedOrderId(caster) != FTF_BLINK_ORDER); /* it blinked to (900, 0), onto the unit in fog */
    T_FEQ(caster->s.origin2.x, 0.0f, 0.001f);
    T_ASSERT(S_SpellPointTargetMode(&g_edicts[0])); /* still aiming, as after a click on nothing */
    ftf_command("select", seen, NULL, NULL);
    T_EQ(G_GetIssuedOrderId(caster), FTF_BLINK_ORDER);
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
    ftf_end();
}

TEST(wc3_forged_target_fog, a_right_click_does_not_follow_a_hidden_ally) {
    edict_t *walker, *hidden, *seen;
    ftf_begin();
    walker = ftf_unit(MAKEFOURCC('h','f','o','o'), 0, 0, FTF_SIGHT);
    hidden = ftf_unit(MAKEFOURCC('h','f','o','o'), 1, FTF_HIDDEN, 0);
    seen = ftf_unit(MAKEFOURCC('h','f','o','o'), 1, FTF_NEAR, 0);
    G_FowUpdate();
    T_ASSERT(!globals.CanSeeEntity(0, hidden));
    G_SelectEntity(&game.clients[0], walker);
    ftf_command("smart", hidden, NULL, NULL);
    T_ASSERT(walker->orders->follow_target != hidden); /* it walked after the ally in fog */
    T_ASSERT(walker->goalentity != hidden);
    ftf_command("smart", hidden, "200", "0"); /* the click's own point: a move there */
    T_ASSERT(walker->orders->follow_target != hidden);
    T_ASSERT(walker->goalentity != hidden);
    ftf_command("smart", seen, NULL, NULL);
    T_ASSERT(walker->orders->follow_target == seen);
    ftf_end();
}

#endif
