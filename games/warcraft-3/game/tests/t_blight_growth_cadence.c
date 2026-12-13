#ifdef BZ_TESTS
/*
 * t_blight_growth_cadence.c — Blight Growth takes a step every Duration (0.08 s for stock Abgs), also when a server
 * frame is longer (issue #933, docs/games/warcraft-3/blight.md).
 *
 * Measured in 1.29.2 (tools/parity/probes/create-blight.j): from a created Necropolis the Blight reaches one more
 * 128-unit terrain corner every 0.16 s, 64 every 0.08 s. Open Work Work took one step per 100 ms frame and set the
 * next one an interval after that frame, so the Blight grew 640 a second instead of 800. Covered through the unit
 * update of 100 ms frames (G_RunEntities) with a unit made by CreateUnit's path (unit_create).
 */
#include "../g_local.h"
#include "shared/test.h"

slkTestData_t *parse_slk_string(char const *slk_text);
void free_slk_rows(slkTestData_t *rows);
void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);

/* Stock Abgs (the Ziggurat's): 64 every 0.08 s up to 768, creating Blight, on the fixture archive's Footman. */
static const char bgc_units[] =
    "ID;PWXL;N;E\nB;X2;Y2;D0\n"
    "C;X1;Y1;K\"unitAbilID\"\nC;X2;K\"abilList\"\n"
    "C;X1;Y2;K\"hfoo\"\nC;X2;K\"Abgs\"\n"
    "E\n";
static const char bgc_abilities[] =
    "ID;PWXL;N;E\nB;X6;Y2;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"Dur1\"\nC;X4;K\"Area1\"\nC;X5;K\"DataA1\"\nC;X6;K\"DataB1\"\n"
    "C;X1;Y2;K\"Abgs\"\nC;X2;K\"Abli\"\nC;X3;K0.08\nC;X4;K768\nC;X5;K64\nC;X6;K1\n"
    "E\n";

/* In 0.5 s six steps follow the first (64 + 6 * 64 = 448), in 1.0 s twelve, capped at Area (768); at one step a
 * frame it was five (384) and ten (704). */
TEST(wc3_blight_growth_cadence, stock_growth_steps_every_0_08_s_through_100_ms_frames) {
    slkTestData_t *units = parse_slk_string(bgc_units), *abils = parse_slk_string(bgc_abilities);
    slkTestData_t *old_units, *old_abils;
    vec2_t const at = { 0.0f, 0.0f };
    edict_t *unit;

    reset_entities();
    setup_test_world();
    old_units = G_SetSLKRows("UnitAbilities", units), old_abils = G_SetSLKRows("AbilityData", abils);
    level.time = 1000;
    unit = unit_create(0, MAKEFOURCC('h','f','o','o'), &at, 270.0f);
    T_NOT_NULL(unit);
    if (unit) {
        T_FEQ(G_GetBlightGrowth(unit)->radius, 64.0f, 0.001f);
        FOR_LOOP(i, 5)
            level.time += FRAMETIME, G_RunEntities();
        T_FEQ(G_GetBlightGrowth(unit)->radius, 448.0f, 0.001f);
        FOR_LOOP(i, 5)
            level.time += FRAMETIME, G_RunEntities();
        T_FEQ(G_GetBlightGrowth(unit)->radius, 768.0f, 0.001f);
    }
    reset_entities();
    G_SetSLKRows("UnitAbilities", old_units), G_SetSLKRows("AbilityData", old_abils);
    free_slk_rows(units), free_slk_rows(abils);
}
#endif
