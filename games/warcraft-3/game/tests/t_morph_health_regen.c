#ifdef BZ_TESTS

/* A morph between two types that both use Troll Regeneration adds it once (issue #1891). Retail 1.29.2
 * (tools/parity/probes/berserker-regen.j): a Headhunter with Troll Regeneration (Rotr, rhpr 0.8) turned into a
 * Berserker by Berserker Upgrade (Robk) regenerated 1.05 a second, 0.25 + 0.8, as a Berserker made after it did. The
 * engine gave 1.85: G_TransformUnitType kept the Headhunter's rhpr and SP_SpawnUnit added the Berserker's again. What
 * an item or a script put into the same health_regen_bonus stays. */

#include "t_utils.h"

#define MHR_FRAMES 10u // frames; 1.0 s of regeneration
#define MHR_ITEM 0.5f  // life a second; a Ring of Regeneration's share of health_regen_bonus, which a morph keeps

static char const mhr_unit_ui[] =
    "ID;PWXL;N;EBB;Y3;X2\nC;Y1;X1;K\"unitUIID\"\nC;Y1;X2;K\"file\"\n"
    "C;Y2;X1;K\"ohun\"\nC;Y2;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\n"
    "C;Y3;X1;K\"otbk\"\nC;Y3;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\nE\n";
/* Stock-shaped: both list Rotr among their upgrades, the Headhunter Robk too; regenHP is each type's own. */
static char const mhr_unit_balance[] =
    "ID;PWXL;N;EBB;Y3;X4\nC;Y1;X1;K\"unitBalanceID\"\nC;Y1;X2;K\"realHP\"\nC;Y1;X3;K\"regenHP\"\nC;Y1;X4;K\"upgrades\"\n"
    "C;Y2;X1;K\"ohun\"\nC;Y2;X2;K350\nC;Y2;X3;K0.25\nC;Y2;X4;K\"Roar,Rotr,Robk\"\n"
    "C;Y3;X1;K\"otbk\"\nC;Y3;X2;K450\nC;Y3;X3;K0.25\nC;Y3;X4;K\"Roar,Rotr\"\nE\n";
/* Rotr's non-stock 0.6 keeps a hardcoded 0.8 out; Robk turns ohun into otbk as 1.29.2's row does (rtma). */
static char const mhr_upgrades[] =
    "ID;PWXL;N;E\nB;X10;Y3;D0\n"
    "C;X1;Y1;K\"upgradeid\"\nC;X2;K\"maxlevel\"\nC;X3;K\"effect1\"\nC;X4;K\"base1\"\nC;X5;K\"mod1\"\nC;X6;K\"code1\"\n"
    "C;X7;K\"effect2\"\nC;X8;K\"base2\"\nC;X9;K\"code2\"\nC;X10;K\"used\"\n"
    "C;X1;Y2;K\"Rotr\"\nC;X2;K1\nC;X3;K\"rhpr\"\nC;X4;K0.6\nC;X5;K0\nC;X10;K1\n"
    "C;X1;Y3;K\"Robk\"\nC;X2;K1\nC;X3;K\"rtma\"\nC;X4;K1\nC;X6;K\"ohun\"\nC;X7;K\"rtma\"\nC;X8;K-1\nC;X9;K\"otbk\"\n"
    "C;X10;K1\nE\n";
#define MHR_TABLES 3 // the SLK tables a morph and its upgrades read
static char const *const mhr_tables[MHR_TABLES] = { "UnitUI", "UnitBalance", "UpgradeData" };
#define MHR_ROTR MAKEFOURCC('R','o','t','r') // tech id; Troll Regeneration
#define MHR_ROBK MAKEFOURCC('R','o','b','k') // tech id; Berserker Upgrade

typedef struct { slkTestData_t *rows[MHR_TABLES], *old[MHR_TABLES]; } mhrFix_t;

/* Player 0's Headhunter with Troll Regeneration and a ring's regeneration, spawned as a map-placed unit is. */
static edict_t *mhr_begin(mhrFix_t *fix) {
    char const *const texts[MHR_TABLES] = { mhr_unit_ui, mhr_unit_balance, mhr_upgrades };
    gameClient_t *const owner = &game.clients[0];
    edict_t *unit;

    reset_entities(); setup_test_world();
    FOR_LOOP(i, MHR_TABLES) fix->rows[i] = parse_slk_string(texts[i]), fix->old[i] = G_SetSLKRows(mhr_tables[i], fix->rows[i]);
    owner->ps.number = 0;
    memset(owner->tech, 0, sizeof(owner->tech));
    G_SetPlayerTechMaxAllowed(owner, MHR_ROTR, 1);
    G_SetPlayerTechMaxAllowed(owner, MHR_ROBK, 1);
    G_SetPlayerTechResearched(owner, MHR_ROTR, 1);
    unit = alloc_test_unit(MAKEFOURCC('o','h','u','n'), 0, 0);
    unit->svflags |= SVF_MONSTER; unit->s.player = 0;
    SP_SpawnUnit(unit);
    unit->unit_state->health_regen_bonus += MHR_ITEM;
    return unit;
}

static void mhr_end(mhrFix_t *fix) {
    FOR_LOOP(i, 2) {
        uint32_t const tech = i ? MHR_ROBK : MHR_ROTR;
        G_SetPlayerTechResearched(&game.clients[0], tech, 0);
        G_SetPlayerTechMaxAllowed(&game.clients[0], tech, -1);
    }
    reset_entities();
    FOR_LOOP(i, MHR_TABLES) G_SetSLKRows(mhr_tables[i], fix->old[i]), free_slk_rows(fix->rows[i]);
}

/* The life `unit` regenerates in a second of frames from 100. */
static float mhr_regen(edict_t *unit) {
    G_SetHealth(unit, 100.0f);
    FOR_LOOP(i, MHR_FRAMES) level.time += FRAMETIME, level.framenum++, G_RunEntities();
    return unit->health.value - 100.0f;
}

TEST(wc3_morph_health_regen, berserker_upgrade_adds_troll_regeneration_once) {
    mhrFix_t fix;
    edict_t *unit = mhr_begin(&fix);

    T_FEQ(unit->unit_state->health_regen_bonus, 0.6f + MHR_ITEM, 0.001f);
    G_SetPlayerTechResearched(&game.clients[0], MHR_ROBK, 1);
    T_EQ(unit->class_id, MAKEFOURCC('o','t','b','k'));
    T_FEQ(unit->unit_state->health_regen_bonus, 0.6f + MHR_ITEM, 0.001f);
    T_FEQ(mhr_regen(unit), 0.25f + 0.6f + MHR_ITEM, 0.02f);
    mhr_end(&fix);
}

TEST(wc3_morph_health_regen, morphing_back_and_forth_keeps_one_bonus) {
    mhrFix_t fix;
    edict_t *unit = mhr_begin(&fix);

    FOR_LOOP(i, 3) {
        T_ASSERT(G_TransformUnitType(unit, MAKEFOURCC('o','t','b','k')));
        T_ASSERT(G_TransformUnitType(unit, MAKEFOURCC('o','h','u','n')));
    }
    T_FEQ(unit->unit_state->health_regen_bonus, 0.6f + MHR_ITEM, 0.001f);
    mhr_end(&fix);
}

#endif
