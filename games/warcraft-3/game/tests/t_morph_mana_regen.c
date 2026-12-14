#ifdef BZ_TESTS

/* A morphed form regenerates mana at its own rate plus the owner's researched caster bonus once (issue #1716).
 * Retail 1.29.2 (unit-mana-regen.j): a Druid of the Claw with Druid of the Claw Adept Training (Redc, rmnr 0.325 +
 * 0.325 per level) in Bear Form regenerates 0.333 + 0.65 a second. The engine gave 1.633: G_TransformUnitType kept
 * the source form's rmnr bonus and SP_SpawnUnit added the target form's again, once more on every morph. */

#include "t_utils.h"

#define MMR_FRAMES 10u // frames; 1.0 s of regeneration

static char const mmr_unit_ui[] =
    "ID;PWXL;N;EBB;Y3;X2\nC;Y1;X1;K\"unitUIID\"\nC;Y1;X2;K\"file\"\n"
    "C;Y2;X1;K\"edoc\"\nC;Y2;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\n"
    "C;Y3;X1;K\"edcm\"\nC;Y3;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\nE\n";
/* Stock-shaped: edoc and edcm list Redc among their upgrades; regenMana is each form's own. */
static char const mmr_unit_balance[] =
    "ID;PWXL;N;EBB;Y3;X5\nC;Y1;X1;K\"unitBalanceID\"\nC;Y1;X2;K\"realHP\"\nC;Y1;X3;K\"realM\"\nC;Y1;X4;K\"regenMana\"\n"
    "C;Y1;X5;K\"upgrades\"\n"
    "C;Y2;X1;K\"edoc\"\nC;Y2;X2;K430\nC;Y2;X3;K400\nC;Y2;X4;K0.666666666666667\nC;Y2;X5;K\"Redc,Reuv\"\n"
    "C;Y3;X1;K\"edcm\"\nC;Y3;X2;K960\nC;Y3;X3;K400\nC;Y3;X4;K0.333333333333333\nC;Y3;X5;K\"Resw,Redc\"\nE\n";
/* Redc's rmnr is its second effect in 1.29.2; the non-stock 0.4 + 0.3 per level keeps a hardcoded 0.325 out. */
static char const mmr_upgrades[] =
    "ID;PWXL;N;E\nB;X8;Y2;D0\n"
    "C;X1;Y1;K\"upgradeid\"\nC;X2;K\"maxlevel\"\nC;X3;K\"effect1\"\nC;X4;K\"base1\"\nC;X5;K\"mod1\"\n"
    "C;X6;K\"effect2\"\nC;X7;K\"base2\"\nC;X8;K\"mod2\"\n"
    "C;X1;Y2;K\"Redc\"\nC;X2;K2\nC;X3;K\"rmnx\"\nC;X4;K100\nC;X5;K100\nC;X6;K\"rmnr\"\nC;X7;K0.4\nC;X8;K0.3\nE\n";
#define MMR_TABLES 3 // the SLK tables a morph and its upgrades read
static char const *const mmr_tables[MMR_TABLES] = { "UnitUI", "UnitBalance", "UpgradeData" };

typedef struct { slkTestData_t *rows[MMR_TABLES], *old[MMR_TABLES]; } mmrFix_t;

/* Player 0's Druid of the Claw with Redc researched to `rank`, spawned as a map-placed unit is. */
static edict_t *mmr_begin(mmrFix_t *fix, int32_t rank) {
    char const *const texts[MMR_TABLES] = { mmr_unit_ui, mmr_unit_balance, mmr_upgrades };
    gameClient_t *const owner = &game.clients[0];
    edict_t *unit;

    reset_entities(); setup_test_world();
    FOR_LOOP(i, MMR_TABLES) fix->rows[i] = parse_slk_string(texts[i]), fix->old[i] = G_SetSLKRows(mmr_tables[i], fix->rows[i]);
    owner->ps.number = 0;
    memset(owner->tech, 0, sizeof(owner->tech));
    G_SetPlayerTechMaxAllowed(owner, MAKEFOURCC('R','e','d','c'), 2);
    G_SetPlayerTechResearched(owner, MAKEFOURCC('R','e','d','c'), rank);
    unit = alloc_test_unit(MAKEFOURCC('e','d','o','c'), 0, 0);
    unit->svflags |= SVF_MONSTER; unit->s.player = 0;
    SP_SpawnUnit(unit);
    return unit;
}

static void mmr_end(mmrFix_t *fix) {
    G_SetPlayerTechResearched(&game.clients[0], MAKEFOURCC('R','e','d','c'), 0);
    G_SetPlayerTechMaxAllowed(&game.clients[0], MAKEFOURCC('R','e','d','c'), -1);
    reset_entities();
    FOR_LOOP(i, MMR_TABLES) G_SetSLKRows(mmr_tables[i], fix->old[i]), free_slk_rows(fix->rows[i]);
}

/* The mana `unit` regenerates in a second of frames from empty. */
static float mmr_regen(edict_t *unit) {
    unit->mana.value = 0.0f;
    FOR_LOOP(i, MMR_FRAMES) level.time += FRAMETIME, level.framenum++, G_RunEntities();
    return unit->mana.value;
}

TEST(wc3_morph_mana_regen, bear_form_adds_the_researched_bonus_once) {
    mmrFix_t fix;
    edict_t *druid = mmr_begin(&fix, 2);

    T_FEQ(druid->unit_state->mana_regen_bonus, 0.7f, 0.001f);
    T_ASSERT(G_TransformUnitType(druid, MAKEFOURCC('e','d','c','m')));
    T_FEQ(druid->unit_state->mana_regen_bonus, 0.7f, 0.001f);
    T_FEQ(mmr_regen(druid), 0.333f + 0.7f, 0.01f);
    mmr_end(&fix);
}

TEST(wc3_morph_mana_regen, morphing_back_and_forth_keeps_one_bonus) {
    mmrFix_t fix;
    edict_t *druid = mmr_begin(&fix, 1);

    FOR_LOOP(i, 3) {
        T_ASSERT(G_TransformUnitType(druid, MAKEFOURCC('e','d','c','m')));
        T_ASSERT(G_TransformUnitType(druid, MAKEFOURCC('e','d','o','c')));
    }
    T_FEQ(druid->unit_state->mana_regen_bonus, 0.4f, 0.001f);
    T_FEQ(mmr_regen(druid), 0.667f + 0.4f, 0.01f);
    mmr_end(&fix);
}

TEST(wc3_morph_mana_regen, without_research_a_morph_has_no_bonus) {
    mmrFix_t fix;
    edict_t *druid = mmr_begin(&fix, 0);

    T_ASSERT(G_TransformUnitType(druid, MAKEFOURCC('e','d','c','m')));
    T_FEQ(druid->unit_state->mana_regen_bonus, 0.0f, 0.001f);
    T_FEQ(mmr_regen(druid), 0.333f, 0.01f);
    mmr_end(&fix);
}

#endif
