#ifdef BZ_TESTS

#include "t_ai_cast_boulder.h"

/* #1247. When a creep casts its Sleep (ACsl), a spell it has no autocast for. 1.29.2's Harpy Storm-hags
 * (tools/parity/probes/creep-sleep-ai.j, creep-sleep-support.j) never slept a lone Footman, Paladin or Rifleman when
 * they acquired it: they ordered Sleep in the frame the Rifleman's shot hit them, or as they acquired a Paladin a Gnoll
 * of their camp was already fighting. The engine slept every enemy at acquisition. A hag holds still 360 west of an
 * enemy on Hold Position, so only the hag acquires and nothing hits it unless the test says so. */

static char const cst_data[] =
    "ID;PWXL;N;E\nB;X10;Y2;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"Cost1\"\nC;X5;K\"Cool1\"\nC;X6;K\"Rng1\"\n"
    "C;X7;K\"DataA1\"\nC;X8;K\"Dur1\"\nC;X9;K\"HeroDur1\"\nC;X10;K\"BuffID1\"\n"
    "C;X1;Y2;K\"ACsl\"\nC;X2;K\"ACsl\"\nC;X3;K\"air,ground,enemy,organic,neutral\"\n"
    "C;X4;K125\nC;X5;K6\nC;X6;K800\nC;X7;K2\nC;X8;K10\nC;X9;K5\nC;X10;K\"BUsl\"\nE\n";

static void cst_run(int frames) {
    FOR_LOOP(i, frames) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
        CM_ProcessPathJobs(65536);
    }
}

/* The hag's mana after the scene: 275 when it cast its Sleep (125), 400 when it did not. */
static void cst_scene(cstring_t type, bool mate, bool hit, bool cast) {
    static UnitAbilities_t const skills = { .abilList = "ACsl" };
    static UnitBalance_t const hero = { .strength = 20 };
    slkTestData_t *rows = parse_slk_string(cst_data), *old;
    float const hour = G_GetTimeOfDay();
    reset_entities();
    setup_test_world();
    level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[PLAYER_NEUTRAL_AGGRESSIVE].playerType = kPlayerTypeNeutral;
    G_SetTimeOfDay(12); /* noon, as the probes: the Gnoll is awake and helps */
    G_UpdateTimeOfDay();
    old = G_SetSLKRows("AbilityData", rows);
    T_ASSERT(G_TestPushAbilityConfig("[ACsl]\nOrder=sleep\n"));
    edict_t *hag = boulder_unit("nhrh", PLAYER_NEUTRAL_AGGRESSIVE, 0);
    hag->mana.value = hag->mana.max_value = 400;
    hag->data.UnitAbilities = &skills;
    hag->unitinfo.MoveSpeed = 0;
    if (mate) {
        edict_t *gnoll = boulder_unit("ngno", PLAYER_NEUTRAL_AGGRESSIVE, -120);
        G_AddSleep(gnoll)->can_sleep = true;
        ai_stand(gnoll);
    }
    edict_t *enemy = boulder_unit(type, 0, 360);
    edict_t *extra = boulder_unit("hfoo", 0, -750);
    T_ASSERT(unit_issueimmediateorder(extra, "holdposition"));
    if (!strcmp(type, "Hpal")) enemy->data.UnitBalance = &hero;
    T_ASSERT(unit_issueimmediateorder(enemy, "holdposition"));
    cst_run(6);
    if (!mate) T_EQ(S_UnitAttackTarget(hag), enemy);
    if (!mate) T_EQ(hag->mana.value, 400);
    if (hit) T_Damage(hag, enemy, 10);
    cst_run(mate ? 20 : 5);
    T_EQ(hag->mana.value, cast ? 275 : 400);
    G_TestPopAbilityConfig();
    G_SetTimeOfDay(hour);
    G_UpdateTimeOfDay();
    reset_entities();
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

TEST(wc3_creep_sleep_trigger, lone_enemy_is_not_slept_at_acquisition) {
    cst_scene("hfoo", false, false, false);
    cst_scene("Hpal", false, false, false);
}

TEST(wc3_creep_sleep_trigger, hit_from_its_target_draws_sleep) { cst_scene("hfoo", false, true, true); }

TEST(wc3_creep_sleep_trigger, camp_mate_on_the_target_draws_sleep) {
    cst_scene("hfoo", true, false, true);
    cst_scene("Hpal", true, false, true);
}

#endif
