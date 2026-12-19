#ifdef BZ_TESTS
#include "t_utils.h"
#include "guard_terrain.h"

/* Wait through the tower's scan and attack timers. */
static void ta_run(void) {
    FOR_LOOP(i, 2000 / FRAMETIME) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunTimers();
        G_RunEntities();
    }
}

/* Retail 1.29.2, a Guard Tower with 800 sight and a 2000 attack. It hit the paused Footman 1800 away
 * only with 3000 acquisition and a second unit giving sight. Neither 1000 acquisition nor fog sufficed. */
static void ta_scenario(float acquire, float gap, bool hits) {
    UnitBalance_t const row = { .maxHealth = 500, .sightRadius = 800, .nightSightRadius = 800 };
    UnitWeapons_t const weapons = {
        .attacksEnabled = 1, .acquisitionRange = acquire,
        .attack1 = { .attackType = "normal", .weaponType = "normal", .damageDice = 1, .damageBase = 20, .range = 2000,
                     .cooldown = 1, .damagePoint = 0.3f, .targetsAllowed = WC3_TARGET_FLAG_GROUND },
    };
    reset_entities();
    setup_test_world();
    guard_terrain();
    level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    G_FowInit();
    edict_t *tower = make_combat_unit(MAKEFOURCC('h','h','o','u'), 500, -1200, 0);
    tower->data.UnitBalance = &row;
    tower->data.UnitWeapons = &weapons;
    SP_SpawnUnit(tower);
    T_ASSERT(tower->aiflags & AI_IMMOBILE);
    T_FEQ(G_AcquisitionRange(tower), acquire, 0.01f);
    edict_t *foe = make_combat_unit(BZ_WC3_UNIT_FOOTMAN, 420, tower->s.origin2.x + gap, 0);
    foe->s.player = PLAYER_NEUTRAL_AGGRESSIVE;
    foe->targtype = TARG_GROUND;
    G_SetUnitFlag(foe, UNIT_FLAG_PAUSED, true);
    gi.LinkEntity(tower);
    gi.LinkEntity(foe);
    G_FowUpdate();
    T_ASSERT(!G_FowPlayerCanHoverEntity(0, foe));
    ta_run();
    T_FEQ(foe->health.value, 420, 0.01f);
    edict_t *scout = make_combat_unit(BZ_WC3_UNIT_PEASANT, 220, foe->s.origin2.x + 200, 0);
    scout->runtime.sight_radius.day = scout->runtime.sight_radius.night = 500;
    G_FowUpdate();
    T_ASSERT(G_FowPlayerCanHoverEntity(0, foe));
    ta_run();
    T_EQ(foe->health.value < 420, hits);
    G_FowShutdown();
    reset_entities();
}

TEST(wc3_tower_acquire, scout_reveals_foe_inside_attack_and_acquisition_ranges) {
    ta_scenario(3000, 1800, true);
    ta_scenario(1000, 1800, false);
    ta_scenario(3000, 2400, false);
}

/* 1.29.2 reports 900 for both ranges on Counter-Strike TD's o016 and 1400 on a Footman
 * with acquire cleared. A script can still shorten the live range independently. */
TEST(wc3_tower_acquire, armed_unit_without_an_acquire_cell_defaults_to_day_sight) {
    reset_entities();
    setup_test_world();
    slkTestData_t *balance = G_SetSLKRows("UnitBalance", parse_slk_string(
        "ID;PWXL;N;E\n"
        "C;Y1;X1;K\"unitBalanceID\"\nC;Y1;X2;K\"HP\"\nC;Y1;X3;K\"sight\"\nC;Y1;X4;K\"nsight\"\n"
        "C;Y2;X1;K\"hfoo\"\nC;Y2;X2;K420\nC;Y2;X3;K1400\nC;Y2;X4;K800\nE\n"));
    slkTestData_t *weapons = G_SetSLKRows("UnitWeapons", parse_slk_string(
        "ID;PWXL;N;E\n"
        "C;Y1;X1;K\"unitWeapID\"\nC;Y1;X2;K\"acquire\"\nC;Y1;X3;K\"weapsOn\"\nC;Y1;X4;K\"dice1\"\nC;Y1;X5;K\"atkType1\"\n"
        "C;Y2;X1;K\"hfoo\"\nC;Y2;X2;K0\nC;Y2;X3;K1\nC;Y2;X4;K1\nC;Y2;X5;K\"normal\"\nE\n"));
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  local unit u = CreateUnit(Player(0), 'hfoo', 0., 0., 0.)\n"
        "  call BJassAssert(GetUnitAcquireRange(u) == 1400., \"full sight at spawn\")\n"
        "  call SetUnitAcquireRange(u, 300.)\n"
        "  call BJassAssert(GetUnitAcquireRange(u) == 300., \"script override\")\n"
        "  call BJassAssert(GetUnitDefaultAcquireRange(u) == 1400., \"type default\")\n"
        "endfunction\n"));
    reset_entities();
    free_slk_rows(G_SetSLKRows("UnitWeapons", weapons));
    free_slk_rows(G_SetSLKRows("UnitBalance", balance));
}
#endif
