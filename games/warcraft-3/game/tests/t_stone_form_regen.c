#ifdef BZ_TESTS

/* A Gargoyle in Stone Form regains life at Stone Form's DataE (issue #1672). Retail 1.29.2 (the discovery sweep's
 * unit-morphs.j, a Gargoyle at 205/410 ordered stoneform at 1 s, at day on normal ground): 205 when the form ends at
 * 2.1 s, then 228, 268 and 308 at 5, 10 and 15 s, 8 a second, Astn's DataE1. Both forms' own regeneration (regenHP 2)
 * is blight-only. The engine's statue regained nothing. */

#include "t_utils.h"

#define SFR_START 1000u // milliseconds; level.time when every test starts
#define SFR_FRAMES 10u // frames; one second of regeneration
#define SFR_LIFE 205.0f // life; the probe's Gargoyle at half of its 410

/* Astn as 1.29.2's AbilityData.slk has it: normal form, Landing Delay Time, Life Regeneration Rate (%s here, 8 in
 * the stock row), morphed form. */
static char const sfr_abilities[] =
    "ID;PWXL;N;E\nB;X8;Y2;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"Dur1\"\nC;X5;K\"DataA1\"\nC;X6;K\"DataD1\"\n"
    "C;X7;K\"DataE1\"\nC;X8;K\"UnitID1\"\n"
    "C;X1;Y2;K\"Astn\"\nC;X2;K\"Astn\"\nC;X3;K1\nC;X4;K0.5\nC;X5;K\"ugar\"\nC;X6;K0.5\nC;X7;K%s\nC;X8;K\"ugrm\"\nE\n";
static char const sfr_unit_balance[] =
    "ID;PWXL;N;EBB;Y3;X4\nC;Y1;X1;K\"unitBalanceID\"\nC;Y1;X2;K\"realHP\"\nC;Y1;X3;K\"regenHP\"\nC;Y1;X4;K\"regenType\"\n"
    "C;Y2;X1;K\"ugar\"\nC;Y2;X2;K410\nC;Y2;X3;K2\nC;Y2;X4;K\"blight\"\n"
    "C;Y3;X1;K\"ugrm\"\nC;Y3;X2;K410\nC;Y3;X3;K2\nC;Y3;X4;K\"blight\"\nE\n";
static char const sfr_unit_abilities[] =
    "ID;PWXL;N;E\nB;X2;Y3;D0\nC;X1;Y1;K\"unitAbilID\"\nC;X2;K\"abilList\"\n"
    "C;X1;Y2;K\"ugar\"\nC;X2;K\"Astn\"\nC;X1;Y3;K\"ugrm\"\nC;X2;K\"Astn\"\nE\n";
#define SFR_TABLES 3 // the SLK tables the regeneration reads, each with its fixture text
static char const *const sfr_tables[SFR_TABLES] = { "AbilityData", "UnitBalance", "UnitAbilities" };

/* The life a unit of `type`, created as it at SFR_LIFE on unblighted ground, has after one second, Astn's DataE1
 * being `rate`. */
static float sfr_life_after_second(uint32_t type, cstring_t rate) {
    char abil[sizeof(sfr_abilities) + 16];
    char const *const texts[SFR_TABLES] = { abil, sfr_unit_balance, sfr_unit_abilities };
    slkTestData_t *rows[SFR_TABLES], *old[SFR_TABLES];
    edict_t *unit;
    float life;

    snprintf(abil, sizeof(abil), sfr_abilities, rate);
    reset_entities(); setup_test_world(); level.time = SFR_START;
    FOR_LOOP(i, SFR_TABLES) rows[i] = parse_slk_string(texts[i]), old[i] = G_SetSLKRows(sfr_tables[i], rows[i]);
    unit = alloc_test_unit(type, 0, 0);
    G_BindEntityData(unit);
    unit->svflags |= SVF_MONSTER; unit->s.player = 0; unit->think = monster_think; unit->movetype = MOVETYPE_STEP;
    unit->stand = unit_stand; unit->die = unit_die; unit_stand(unit);
    unit->health.max_value = 410.0f, unit->health.value = SFR_LIFE;
    FOR_LOOP(i, SFR_FRAMES) level.time += FRAMETIME, level.framenum++, G_RunEntities();
    life = unit->health.value;
    reset_entities();
    FOR_LOOP(i, SFR_TABLES) G_SetSLKRows(sfr_tables[i], old[i]), free_slk_rows(rows[i]);
    return life;
}

TEST(wc3_stone_form_regen, statue_regains_its_data_e_a_second) {
    T_FEQ(sfr_life_after_second(MAKEFOURCC('u','g','r','m'), "8"), SFR_LIFE + 8.0f, 0.01f);
    T_FEQ(sfr_life_after_second(MAKEFOURCC('u','g','r','m'), "2.5"), SFR_LIFE + 2.5f, 0.01f); /* a map's own rate */
}

TEST(wc3_stone_form_regen, flying_gargoyle_regains_nothing_off_blight) {
    T_FEQ(sfr_life_after_second(MAKEFOURCC('u','g','a','r'), "8"), SFR_LIFE, 0.01f);
}

#endif
