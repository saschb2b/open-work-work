#ifdef BZ_TESTS

/* Carrion Swarm hits mechanical units (#1809). AUcs targets `ground,air`, no `organic`; 1.29.2's level 1 wave hit a
 * Siege Engine for 75 at 0.41 s as it hit a Footman (hero-effects-undead.j round "Carrion Swarm"). The engine dropped
 * every mechanical unit on top of the target list. */

#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "../skills/s_skills.h"

#define CSM_CODE MAKEFOURCC('A', 'U', 'c', 's')

/* AUcs level 1 as 1.29.2's row has it: 75 damage, 400 max damage, 800 distance, 300 final area. */
static char const csm_slk[] =
    "ID;PWXL;N;EBB;Y2;X12\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"targs\"\n"
    "C;Y1;X4;K\"Area1\"\nC;Y1;X5;K\"Rng1\"\nC;Y1;X6;K\"Cost1\"\n"
    "C;Y1;X7;K\"Cool1\"\nC;Y1;X8;K\"DataA1\"\nC;Y1;X9;K\"DataB1\"\n"
    "C;Y1;X10;K\"DataC1\"\nC;Y1;X11;K\"DataD1\"\nC;Y1;X12;K\"levels\"\n"
    "C;Y2;X1;K\"AUcs\"\nC;Y2;X2;K\"AUcs\"\nC;Y2;X3;K\"ground,air\"\n"
    "C;Y2;X4;K100\nC;Y2;X5;K700\nC;Y2;X6;K0\nC;Y2;X7;K0\n"
    "C;Y2;X8;K75\nC;Y2;X9;K400\nC;Y2;X10;K800\nC;Y2;X11;K300\nC;Y2;X12;K1\nE\n";

static UnitBalance_t const csm_no_regen = { .healthRegenType = "none" };

static edict_t *csm_target(float x, float y, uint32_t targtype) {
    edict_t *u = alloc_test_unit(MAKEFOURCC('h', 'm', 't', 't'), x, y);
    u->s.player = 1; u->svflags |= SVF_MONSTER; u->targtype = targtype;
    u->health.value = u->health.max_value = 2000;
    u->data.UnitBalance = (UnitBalance_t *)&csm_no_regen;
    return u;
}

TEST(wc3_carrion_swarm_mechanical, the_wave_hits_a_siege_engine) {
    slkTestData_t *rows = parse_slk_string(csm_slk), *old;
    reset_entities(); setup_test_world(); level.time = 1000;
    FOR_LOOP(i, 2) ((mapInfo_t *)level.mapinfo)->players[i].playerType = kPlayerTypeHuman;
    old = G_SetSLKRows("AbilityData", rows);
    edict_t *dread = alloc_test_unit(MAKEFOURCC('U', 'd', 'r', 'e'), 0, 0);
    edict_t *foot = csm_target(200, 0, TARG_GROUND), *siege = csm_target(200, -60, TARG_MECHANICAL);
    dread->s.player = 0; dread->svflags |= SVF_MONSTER;
    dread->health.value = dread->health.max_value = dread->mana.value = dread->mana.max_value = 500;
    dread->unit_state->ranks[0] = MAKE(heroability_t, .code = CSM_CODE, .level = 1);
    T_ASSERT(G_UnitIsMechanical(siege));
    T_ASSERT(S_CastPointTargetSpell(dread, CSM_CODE, &(vec2_t){ 200, 0 }));
    FOR_LOOP(i, 12) { level.time += FRAMETIME; G_RunEntities(); }
    T_FEQ(foot->health.value, 2000.0f - 75.0f, 0.001f);
    T_FEQ(siege->health.value, 2000.0f - 75.0f, 0.001f);
    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
}
#endif
