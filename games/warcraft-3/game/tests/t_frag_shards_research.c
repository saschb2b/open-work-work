#ifdef BZ_TESTS
/* An ability waits for the research its profile names (Requires, Requiresamount the level; #2224), and Fragmentation
 * Shards adds its bonus only then (#2169). 1.29.2 (tools/parity/probes/uphill-weapons.j): an unresearched Mortar Team
 * dealt 52-64 to the Footman it aimed at (51 + 1d13, Siege against Large, 1.0); ours dealt 64-76, Afsh's DataE 12 for
 * Large added without HumanAbilityFunc.txt's Requires=Rhfs, which a hardcoded table of 29 links did not hold. */
#include "test.h"
#include "t_utils.h"
#include "../skills/s_skills.h"

#define FSR_HIT 50.0f // raw shell damage
#define FSR_LARGE 2   // defense type index; Heavy takes no shards

/* Afsh with non-stock ring damage (DataC full, DataD medium, DataE small; stock 25/18/12), and a non-stock
 * ability A0rq that checks dependencies. */
static char const fsr_abilities[] =
    "ID;PWXL;N;EBB;Y3;X7\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"checkDep\"\nC;Y1;X4;K\"levels\"\nC;Y1;X5;K\"DataC1\"\n"
    "C;Y1;X6;K\"DataD1\"\nC;Y1;X7;K\"DataE1\"\n"
    "C;Y2;X1;K\"Afsh\"\nC;Y2;X2;K\"Afsh\"\nC;Y2;X3;K1\nC;Y2;X4;K1\nC;Y2;X5;K21\nC;Y2;X6;K14\nC;Y2;X7;K7\n"
    "C;Y3;X1;K\"A0rq\"\nC;Y3;X2;K\"Afsh\"\nC;Y3;X3;K1\nC;Y3;X4;K1\nE\n";
/* Gate-only researches (no effect, no target), as Rhfs is one: the stock one and a non-stock one with two levels. */
static char const fsr_upgrades[] =
    "ID;PWXL;N;E\nB;X6;Y3;D0\n"
    "C;X1;Y1;K\"upgradeid\"\nC;X3;K\"maxlevel\"\nC;X6;K\"used\"\n"
    "C;X1;Y2;K\"Rhfs\"\nC;X3;K1\nC;X6;K1\n"
    "C;X1;Y3;K\"R0rq\"\nC;X3;K2\nC;X6;K1\nE\n";

static UnitBalance_t fsr_balance = { .upgrades = "Rhfs,R0rq" };
static UnitAbilities_t fsr_abils = { .abilList = "Afsh,A0rq" };
static slkTestData_t *fsr_rows[2], *fsr_old[2];

/* A Mortar Team of player 0 with both abilities, and the Large Footman of player 1 it hits. */
static edict_t *fsr_setup(edict_t **foot) {
    edict_t *mortar;
    reset_entities(); setup_test_world();
    fsr_rows[0] = parse_slk_string(fsr_abilities), fsr_old[0] = G_SetSLKRows("AbilityData", fsr_rows[0]);
    fsr_rows[1] = parse_slk_string(fsr_upgrades), fsr_old[1] = G_SetSLKRows("UpgradeData", fsr_rows[1]);
    mortar = alloc_test_unit(MAKEFOURCC('h','m','t','m'), 0, 0);
    *foot = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 64, 0);
    game.clients[0].ps.number = 0;
    mortar->s.player = 0, (*foot)->s.player = 1;
    mortar->data.UnitBalance = &fsr_balance, mortar->data.UnitAbilities = &fsr_abils;
    (*foot)->unit_state->defense_type = FSR_LARGE;
    return mortar;
}

static void fsr_teardown(void) {
    G_SetSLKRows("UpgradeData", fsr_old[1]); free_slk_rows(fsr_rows[1]);
    G_SetSLKRows("AbilityData", fsr_old[0]); free_slk_rows(fsr_rows[0]);
}

/* The stock link, from the fixture's HumanAbilityFunc.txt ([Afsh] Requires=Rhfs). */
TEST(wc3_frag_shards_research, the_shards_wait_for_rhfs) {
    edict_t *foot, *mortar = fsr_setup(&foot);
    artillery_t profile = { .attack_type = ATK_CHAOS, .area_targets = WC3_TARGET_FLAG_GROUND };
    foot->targtype = TARG_GROUND;
    foot->svflags |= SVF_MONSTER;
    foot->health.value = foot->health.max_value = 500;
    foot->unit_state->armor_value = 0;
    T_ASSERT(!G_UnitAbilityResearchAvailable(mortar, MAKEFOURCC('A','f','s','h')));
    T_FEQ(S_HumanAttackDamage(mortar, foot, FSR_HIT), FSR_HIT, 0.001f);
    foot->unit_state->defense_type = 1; /* Medium */
    S_ResolveArtilleryPointHit(mortar, NULL, &foot->s.origin2, FSR_HIT, &profile);
    T_FEQ(foot->health.value, 450, 0.001f);
    G_SetPlayerTechResearched(&game.clients[0], MAKEFOURCC('R','h','f','s'), 1);
    T_ASSERT(G_UnitAbilityResearchAvailable(mortar, MAKEFOURCC('A','f','s','h')));
    S_ResolveArtilleryPointHit(mortar, NULL, &foot->s.origin2, FSR_HIT, &profile);
    T_FEQ(foot->health.value, 379, 0.001f); /* shell plus DataC's 21 */
    foot->unit_state->defense_type = FSR_LARGE;
    T_FEQ(S_HumanAttackDamage(mortar, foot, FSR_HIT), FSR_HIT, 0.001f);
    fsr_teardown();
}

/* A non-stock link: Requires names a tech the unit does not use, then R0rq at its second level. */
TEST(wc3_frag_shards_research, a_profile_requirement_and_its_level) {
    edict_t *foot, *mortar = fsr_setup(&foot);
    T_ASSERT(G_TestPushAbilityConfig("[A0rq]\nRequires=hcas,R0rq\nRequiresamount=1,2\n"));
    T_ASSERT(!G_UnitAbilityResearchAvailable(mortar, MAKEFOURCC('A','0','r','q')));
    G_SetPlayerTechResearched(&game.clients[0], MAKEFOURCC('R','0','r','q'), 1);
    T_ASSERT(!G_UnitAbilityResearchAvailable(mortar, MAKEFOURCC('A','0','r','q')));
    G_SetPlayerTechResearched(&game.clients[0], MAKEFOURCC('R','0','r','q'), 2);
    T_ASSERT(G_UnitAbilityResearchAvailable(mortar, MAKEFOURCC('A','0','r','q')));
    G_TestPopAbilityConfig();
    fsr_teardown();
}

/* Requires that names none of the unit's upgrades leaves the ability free. */
TEST(wc3_frag_shards_research, no_requirement_among_its_upgrades_leaves_it_free) {
    edict_t *foot, *mortar = fsr_setup(&foot);
    T_ASSERT(G_TestPushAbilityConfig("[A0rq]\nRequires=hcas\n"));
    T_ASSERT(G_UnitAbilityResearchAvailable(mortar, MAKEFOURCC('A','0','r','q')));
    G_TestPopAbilityConfig();
    fsr_teardown();
}
#endif
