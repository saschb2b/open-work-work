#ifdef BZ_TESTS

#include "t_ai_cast_boulder.h"
#include "t_utils.h"

/* #2267. The second enemy enables Sleep. A rejected zero range lets the first Footman engage and
 * draw Sleep before the script orders it. A legal short range keeps the same pair out of combat. */
static void tso_scene(bool zero) {
    static UnitAbilities_t const skills = { .abilList = "ACsl" };
    static char const data[] =
        "ID;PWXL;N;E\nB;X10;Y2;D0\n"
        "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"Cost1\"\nC;X5;K\"Cool1\"\nC;X6;K\"Rng1\"\n"
        "C;X7;K\"DataA1\"\nC;X8;K\"Dur1\"\nC;X9;K\"HeroDur1\"\nC;X10;K\"BuffID1\"\n"
        "C;X1;Y2;K\"ACsl\"\nC;X2;K\"AUsl\"\nC;X3;K\"ground,enemy,organic\"\n"
        "C;X4;K125\nC;X5;K6\nC;X6;K800\nC;X7;K2\nC;X8;K10\nC;X9;K5\nC;X10;K\"BUsl\"\nE\n";
    float const hour = G_GetTimeOfDay();
    reset_entities();
    setup_test_world();
    level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[PLAYER_NEUTRAL_AGGRESSIVE].playerType = kPlayerTypeNeutral;
    G_SetTimeOfDay(12);
    G_UpdateTimeOfDay();
    slkTestData_t *rows = parse_slk_string(data), *old = G_SetSLKRows("AbilityData", rows);
    T_ASSERT(G_TestPushAbilityConfig("[ACsl]\nOrder=sleep\n"));
    edict_t *troll = boulder_unit("ndth", PLAYER_NEUTRAL_AGGRESSIVE, 0);
    edict_t *foe = boulder_unit("hfoo", 0, 200);
    edict_t *extra = boulder_unit("hfoo", 0, -750);
    T_ASSERT(unit_issueimmediateorder(extra, "holdposition"));
    troll->mana.value = troll->mana.max_value = 400;
    troll->data.UnitAbilities = &skills;
    troll->unit_state->attack1.range = 500;
    foe->s.angle = M_PI;
    char script[768];
    snprintf(script, sizeof(script),
        "function main takes nothing returns nothing\n"
        "  local group g = CreateGroup()\n"
        "  local real r = %d.0\n"
        "  call GroupEnumUnitsOfPlayer(g, Player(0), null)\n"
        "  call SetUnitAcquireRange(FirstOfGroup(g), r)\n"
        "  call GroupClear(g)\n"
        "  call GroupEnumUnitsOfPlayer(g, Player(24), null)\n"
        "  call SetUnitAcquireRange(FirstOfGroup(g), r)\n"
        "  call DestroyGroup(g)\n"
        "endfunction\n", zero ? 0 : 100);
    T_ASSERT(run_test_jass(script));
    /* Start on the Footman's scan. A late scan can put its first hit past the scripted order. */
    FOR_LOOP(i, AI_ACQUIRE_INTERVAL / FRAMETIME) {
        if (G_ShouldAcquireThisFrame(foe)) break;
        level.time += FRAMETIME;
    }
    T_ASSERT(G_ShouldAcquireThisFrame(foe));
    FOR_LOOP(i, 1000 / FRAMETIME) {
        level.framenum++;
        G_RunEntities();
        CM_ProcessPathJobs(65536);
        level.time += FRAMETIME;
    }
    T_EQ(troll->mana.value, zero ? 275 : 400);
    T_EQ(G_UnitStatusLevel(foe, FS_SLKKey("BUsl")), zero ? 1 : 0);
    T_EQ(unit_issuetargetorder(troll, "sleep", foe), !zero);
    G_TestPopAbilityConfig();
    G_SetTimeOfDay(hour);
    G_UpdateTimeOfDay();
    reset_entities();
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

TEST(wc3_troll_sleep_order, combat_can_spend_sleep_before_the_script) {
    tso_scene(true);
    tso_scene(false);
}

#endif
