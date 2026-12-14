#ifdef BZ_TESTS

/* Wind Walk's cooldown runs from the cast (issue #1378). Retail 1.29.2 (build/retail/windwalk.j): two level 10
 * Blademasters cast it by script and read 5.00 s of cooldown at the cast, FINISH and ENDCAST included, and 3.00 s
 * 2 s later, the one ordered to attack 1 s after the cast, breaking its Wind Walk, alike. The engine started the
 * cooldown only when the Wind Walk ended, so it read 0 at the cast and started afresh at the break. */

#include "t_utils.h"

#define WWC_START 1000u // milliseconds; level.time when every test orders
#define WWC_COOL 5.0f // seconds; AOwk rank 1's Cool1, the probe's 5.00
#define WWC_SECOND 10u // frames; 1 s

/* Wind Walk as 1.29.2's AbilityData.slk has it at rank 1. */
static char const wwc_abilities[] =
    "ID;PWXL;N;E\nB;X12;Y2;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"Cost1\"\nC;X5;K\"Cool1\"\nC;X6;K\"Dur1\"\n"
    "C;X7;K\"HeroDur1\"\nC;X8;K\"DataA1\"\nC;X9;K\"DataB1\"\nC;X10;K\"DataC1\"\nC;X11;K\"BuffID1\"\nC;X12;K\"targs1\"\n"
    "C;X1;Y2;K\"AOwk\"\nC;X2;K\"AOwk\"\nC;X3;K1\nC;X4;K75\nC;X5;K5\nC;X6;K20\n"
    "C;X7;K20\nC;X8;K0.6\nC;X9;K0.1\nC;X10;K40\nC;X11;K\"BOwk\"\nC;X12;K\"air,ground,enemy,neutral\"\n"
    "E\n";

static void wwc_run(uint32_t frames) {
    FOR_LOOP(i, frames) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
    }
}

/* A Blademaster casts Wind Walk by script, then, when `breaks`, strikes a Footman a second later: either way the
 * cooldown reads 5 s at the cast and 3 s two seconds on. */
static void wwc_cast(bool breaks) {
    slkTestData_t *rows = parse_slk_string(wwc_abilities), *old;
    uint32_t const code = MAKEFOURCC('A','O','w','k');
    edict_t *blade, *foe;

    reset_entities(); setup_test_world(); level.time = WWC_START;
    memset(level.alliances, 0, sizeof(level.alliances));
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    old = G_SetSLKRows("AbilityData", rows);
    blade = alloc_test_unit(MAKEFOURCC('O','b','l','a'), 0, 0);
    blade->svflags |= SVF_MONSTER; blade->s.player = 0; blade->targtype = TARG_GROUND;
    blade->stand = unit_stand; blade->die = unit_die; unit_stand(blade);
    blade->health.value = blade->health.max_value = 700;
    blade->mana.value = blade->mana.max_value = 300;
    blade->unit_state->ranks[0] = MAKE(heroability_t, .code = code, .level = 1);
    foe = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 64, 0);
    foe->svflags |= SVF_MONSTER; foe->s.player = 1; foe->targtype = TARG_GROUND;
    foe->health.value = foe->health.max_value = 420;
    T_ASSERT(unit_issueimmediateorder(blade, "windwalk"));
    T_NOT_NULL(unit_findstatus(blade, MAKEFOURCC('B','O','w','k')));
    T_FEQ(S_SpellCooldownRemaining(blade, code), WWC_COOL, 0.01f);
    wwc_run(WWC_SECOND);
    if (breaks) {
        S_ResolveAttackHit(blade, foe, 10);
        T_NULL(unit_findstatus(blade, MAKEFOURCC('B','O','w','k'))); /* the blow ended it */
    }
    wwc_run(WWC_SECOND);
    T_FEQ(S_SpellCooldownRemaining(blade, code), WWC_COOL - 2.0f, 0.01f);
    reset_entities();
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

TEST(wc3_wind_walk_cooldown, it_runs_from_the_cast) { wwc_cast(false); }
TEST(wc3_wind_walk_cooldown, a_break_does_not_restart_it) { wwc_cast(true); }

#endif
