#ifdef BZ_TESTS
/* A paused unit never evades, as in 1.29.2 (#1712, tools/parity/probes/combat-procs.j): ten Footmen attacked
 * level-5 Demon Hunters with Evasion 3 (30 %); the five paused ones took 165 of 170 swings (the other five were in
 * the air at the end), the five on hold position 126. Ours kept rolling Evasion for a paused unit: 112 of 170. */
#include "test.h"
#include "t_utils.h"
#include "../skills/s_skills.h"

#define PEV_HIT 40.0f    // damage; the already mitigated attack S_ResolveAttackHit lands
#define PEV_LIFE 1000.0f // hit points; the target's, far above one hit

/* A certain Evasion: DataA1 is the chance (stock AEev has 0.1/0.2/0.3). */
static char const pev_slk[] =
    "ID;PWXL;N;E\nB;X4;Y2;D0\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\nC;Y1;X4;K\"DataA1\"\n"
    "C;Y2;X1;K\"AEev\"\nC;Y2;X2;K\"AEev\"\nC;Y2;X3;K1\nC;Y2;X4;K1\nE\n";

/* The life one attack takes from the target. */
static float pev_hit(edict_t *atk, edict_t *t) {
    t->health.value = PEV_LIFE;
    S_ResolveAttackHit(atk, t, PEV_HIT);
    return PEV_LIFE - t->health.value;
}

TEST(wc3_paused_evasion, a_paused_unit_takes_the_hit_it_would_evade) {
    slkTestData_t *rows, *old;
    edict_t *atk, *t;
    reset_entities(); setup_test_world();
    memset(level.alliances, 0, sizeof(level.alliances));
    FOR_LOOP(i, 2) ((mapInfo_t *)level.mapinfo)->players[i].playerType = kPlayerTypeHuman;
    rows = parse_slk_string(pev_slk), old = G_SetSLKRows("AbilityData", rows);
    atk = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 256.0f, 256.0f);
    t = alloc_test_unit(MAKEFOURCC('E','d','e','m'), 320.0f, 256.0f);
    atk->s.player = 0, t->s.player = 1;
    t->health.max_value = PEV_LIFE;
    t->unit_state->ranks[0] = MAKE(heroability_t, .code = MAKEFOURCC('A','E','e','v'), .level = 1);
    T_FEQ(pev_hit(atk, t), 0.0f, 0.001f);
    G_PauseUnit(t, true);
    T_FEQ(pev_hit(atk, t), PEV_HIT, 0.001f);
    G_PauseUnit(t, false);
    T_FEQ(pev_hit(atk, t), 0.0f, 0.001f);
    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
}
#endif
