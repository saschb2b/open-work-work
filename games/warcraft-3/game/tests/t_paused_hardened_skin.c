#ifdef BZ_TESTS
/* A paused unit loses Hardened Skin, as in 1.29.2 (#2088, tools/parity/probes/paused-defences.j): a Footman's 12-13
 * took 18-19.5 off a paused Mountain Giant with Hardened Skin researched (Medium armor, 1.5) and 1.5-4.5 off the
 * unpaused one. Thorns Aura and Spiked Carapace kept returning their share while paused (3.6-3.9 and 4.2-4.55 of
 * every hit, as unpaused), which ours already did. Ours took Hardened Skin's 12 off the paused giant too. */
#include "test.h"
#include "t_utils.h"
#include "../skills/s_skills.h"

#define PHS_HIT 40.0f    // damage; the already mitigated attack S_ResolveAttackHit lands
#define PHS_LIFE 1000.0f // hit points; the target's, far above one hit

/* A certain creep Hardened Skin with a non-stock floor of 5 (Ansk: DataA1 chance, DataB1 floor, DataC1 reduction). */
static char const phs_slk[] =
    "ID;PWXL;N;EBB;Y2;X5\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"DataA1\"\nC;Y1;X4;K\"DataB1\"\nC;Y1;X5;K\"DataC1\"\n"
    "C;Y2;X1;K\"Ansk\"\nC;Y2;X2;K\"Ansk\"\nC;Y2;X3;K\"100\"\nC;Y2;X4;K\"5\"\nC;Y2;X5;K\"12\"\nE\n";

/* The life one attack takes from the target. */
static float phs_hit(edict_t *atk, edict_t *t) {
    t->health.value = PHS_LIFE;
    S_ResolveAttackHit(atk, t, PHS_HIT);
    return PHS_LIFE - t->health.value;
}

TEST(wc3_paused_hardened_skin, a_paused_unit_takes_the_whole_hit) {
    slkTestData_t *rows, *old;
    UnitAbilities_t abils = { .abilList = "Ansk" };
    edict_t *atk, *t;
    reset_entities(); setup_test_world();
    memset(level.alliances, 0, sizeof(level.alliances));
    FOR_LOOP(i, 2) ((mapInfo_t *)level.mapinfo)->players[i].playerType = kPlayerTypeHuman;
    rows = parse_slk_string(phs_slk), old = G_SetSLKRows("AbilityData", rows);
    atk = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 256.0f, 256.0f);
    t = alloc_test_unit(MAKEFOURCC('n','o','g','r'), 320.0f, 256.0f);
    atk->s.player = 0, t->s.player = 1;
    t->health.max_value = PHS_LIFE;
    t->data.UnitAbilities = &abils;
    T_FEQ(phs_hit(atk, t), PHS_HIT - 12.0f, 0.001f);
    G_PauseUnit(t, true);
    T_FEQ(phs_hit(atk, t), PHS_HIT, 0.001f);
    G_PauseUnit(t, false);
    T_FEQ(phs_hit(atk, t), PHS_HIT - 12.0f, 0.001f);
    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
}
#endif
