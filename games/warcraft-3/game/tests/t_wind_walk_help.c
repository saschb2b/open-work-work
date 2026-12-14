#ifdef BZ_TESTS

/* A wind-walking Blademaster does not answer a call for help (issue #1378). Retail 1.29.2 (build/retail/windwalk3.j):
 * two Footmen of the Blademaster's player fought a Neutral Hostile Footman 250 from him for 8 s after he cast Wind
 * Walk, and he never struck it; his Wind Walk held. The engine's call for help (G_UnitCallForHelp) skipped helpers
 * that refuse acquisition (A_NO_ACQUIRE) but not Wind Walk's own refusal (A_NO_SELF_ACQUIRE), so the first blow on a
 * Footman sent him at the attacker, ending the Wind Walk with a backstab. */

#include "t_utils.h"

#define WWH_START 1000u // milliseconds; level.time when every test begins
#define WWH_LIFE 3000.0f // hit points; the attacker's, as in the probe, so nobody dies

/* Wind Walk as 1.29.2's AbilityData.slk has it at rank 1. */
static char const wwh_abilities[] =
    "ID;PWXL;N;E\nB;X12;Y2;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"Cost1\"\nC;X5;K\"Cool1\"\nC;X6;K\"Dur1\"\n"
    "C;X7;K\"HeroDur1\"\nC;X8;K\"DataA1\"\nC;X9;K\"DataB1\"\nC;X10;K\"DataC1\"\nC;X11;K\"BuffID1\"\nC;X12;K\"targs1\"\n"
    "C;X1;Y2;K\"AOwk\"\nC;X2;K\"AOwk\"\nC;X3;K1\nC;X4;K75\nC;X5;K5\nC;X6;K20\n"
    "C;X7;K20\nC;X8;K0.6\nC;X9;K0.1\nC;X10;K40\nC;X11;K\"BOwk\"\nC;X12;K\"air,ground,enemy,neutral\"\n"
    "E\n";
static UnitWeapons_t const wwh_weapons = { .attacksEnabled = 1 };

static edict_t *wwh_unit(uint32_t class_id, uint32_t player, float x, float y) {
    edict_t *ent = alloc_test_unit(class_id, x, y);
    ent->spawn_time = G_Time(); ent->svflags |= SVF_MONSTER; ent->s.player = player; ent->targtype = TARG_GROUND;
    ent->stand = unit_stand; ent->die = unit_die; ent->think = monster_think; ent->movetype = MOVETYPE_STEP;
    ent->unitinfo.MoveSpeed = 270.0f; ent->collision = 16.0f; ent->runtime.acquisition_range = 500.0f;
    ent->health.value = ent->health.max_value = WWH_LIFE;
    ent->data.UnitWeapons = &wwh_weapons;
    ent->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = WPN_NORMAL, .damageBase = 10, .cooldown = 1.0f, .damagePoint = 0.3f, .range = 90, .targetsAllowed = WC3_TARGET_FLAG_GROUND);
    gi.LinkEntity(ent); /* the call for help finds units through the edict list, acquisition through the grid */
    unit_stand(ent);
    return ent;
}

/* An enemy strikes a Footman of the Blademaster's beside him: wind-walking, he stays out of it; without Wind Walk he
 * answers, as any idle unit of the victim's player does. */
static void wwh_strike(bool walking) {
    slkTestData_t *rows = parse_slk_string(wwh_abilities), *old;
    edict_t *blade, *mate, *foe;

    reset_entities(); setup_test_world(); level.time = WWH_START;
    memset(level.alliances, 0, sizeof(level.alliances));
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    old = G_SetSLKRows("AbilityData", rows);
    blade = wwh_unit(MAKEFOURCC('O','b','l','a'), 0, 0, 0);
    blade->mana.value = blade->mana.max_value = 300;
    blade->unit_state->ranks[0] = MAKE(heroability_t, .code = MAKEFOURCC('A','O','w','k'), .level = 1);
    mate = wwh_unit(MAKEFOURCC('h','f','o','o'), 0, -150, 150);
    foe = wwh_unit(MAKEFOURCC('h','f','o','o'), 1, -150, 230);
    if (walking) {
        T_ASSERT(unit_issueimmediateorder(blade, "windwalk"));
        T_NOT_NULL(unit_findstatus(blade, MAKEFOURCC('B','O','w','k')));
    }
    S_ResolveAttackHit(foe, mate, 10); /* the blow that calls for help */
    T_ASSERT(walking ? blade->goalentity != foe : blade->goalentity == foe);
    if (walking) T_NOT_NULL(unit_findstatus(blade, MAKEFOURCC('B','O','w','k')));
    reset_entities();
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

TEST(wc3_wind_walk_help, a_wind_walker_does_not_answer_a_call_for_help) { wwh_strike(true); }
TEST(wc3_wind_walk_help, a_visible_blademaster_answers_it) { wwh_strike(false); }

#endif
