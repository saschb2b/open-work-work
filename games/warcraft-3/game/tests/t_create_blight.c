#ifdef BZ_TESTS
/*
 * t_create_blight.c — CreateUnit lays a Blight Growth unit's first step in the frame it makes it, as 1.29.2 does
 * (issue #768, tools/parity/probes/create-blight.j): a Ziggurat made and removed at once leaves the Blight of one
 * 64 step round its point, and the next step comes 0.08 s later. The growth started at radius 0 and painted its first
 * Blight one interval later, so a Ziggurat removed in its creating frame left none.
 */
#include "../g_local.h"
#include "shared/test.h"

slkTestData_t *parse_slk_string(char const *slk_text);
void free_slk_rows(slkTestData_t *rows);
void reset_entities(void);
void setup_test_world(void);

/* Stock Abgs (the Ziggurat's): 64 every 0.08 s up to 768, creating Blight. It sits on the Footman, the fixture
 * archive's unit, so unit_create can make it. */
static const char cbl_units[] =
    "ID;PWXL;N;E\nB;X2;Y2;D0\n"
    "C;X1;Y1;K\"unitAbilID\"\nC;X2;K\"abilList\"\n"
    "C;X1;Y2;K\"hfoo\"\nC;X2;K\"Abgs\"\n"
    "E\n";
static const char cbl_abilities[] =
    "ID;PWXL;N;E\nB;X6;Y2;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"Dur1\"\nC;X4;K\"Area1\"\nC;X5;K\"DataA1\"\nC;X6;K\"DataB1\"\n"
    "C;X1;Y2;K\"Abgs\"\nC;X2;K\"Abli\"\nC;X3;K0.08\nC;X4;K768\nC;X5;K64\nC;X6;K1\n"
    "E\n";

TEST(wc3_create_blight, a_created_unit_blights_its_point_at_once_and_keeps_it_when_removed) {
    slkTestData_t *units = parse_slk_string(cbl_units), *abils = parse_slk_string(cbl_abilities), *old_units, *old_abils;
    vec2_t const at = { 0.0f, 0.0f }, next = { 128.0f, 0.0f };
    edict_t *unit;

    reset_entities();
    setup_test_world();
    old_units = G_SetSLKRows("UnitAbilities", units), old_abils = G_SetSLKRows("AbilityData", abils);
    level.time = 1000;
    T_ASSERT(!G_IsPointBlighted(&at));
    unit = unit_create(0, MAKEFOURCC('h','f','o','o'), &at, 270.0f);
    T_NOT_NULL(unit);
    T_NOT_NULL(G_GetBlightGrowth(unit));
    T_FEQ(G_GetBlightGrowth(unit)->radius, 64.0f, 0.001f);
    T_ASSERT(G_IsPointBlighted(&at));
    T_ASSERT(!G_IsPointBlighted(&next));
    G_FreeEdict(unit);
    T_ASSERT(G_IsPointBlighted(&at));
    reset_entities();
    G_SetSLKRows("UnitAbilities", old_units), G_SetSLKRows("AbilityData", old_abils);
    free_slk_rows(units), free_slk_rows(abils);
}

/* The next step is one interval after creation: radius 128 at 0.08 s, still the one corner (SetBlight takes
 * round(radius / 128) corners, #932), then 192 at 0.16 s, which reaches the next terrain corner, as 1.29.2 does
 * (create-blight.j). */
TEST(wc3_create_blight, the_next_step_comes_one_interval_later) {
    slkTestData_t *units = parse_slk_string(cbl_units), *abils = parse_slk_string(cbl_abilities), *old_units, *old_abils;
    vec2_t const at = { 0.0f, 0.0f }, next = { 128.0f, 0.0f };
    edict_t *unit;

    reset_entities();
    setup_test_world();
    old_units = G_SetSLKRows("UnitAbilities", units), old_abils = G_SetSLKRows("AbilityData", abils);
    level.time = 1000;
    unit = unit_create(0, MAKEFOURCC('h','f','o','o'), &at, 270.0f);
    T_NOT_NULL(unit);
    level.time = 1040, G_RunEntities();
    T_FEQ(G_GetBlightGrowth(unit)->radius, 64.0f, 0.001f);
    level.time = 1080, G_RunEntities();
    T_FEQ(G_GetBlightGrowth(unit)->radius, 128.0f, 0.001f);
    T_ASSERT(!G_IsPointBlighted(&next));
    level.time = 1160, G_RunEntities();
    T_FEQ(G_GetBlightGrowth(unit)->radius, 192.0f, 0.001f);
    T_ASSERT(G_IsPointBlighted(&next));
    reset_entities();
    G_SetSLKRows("UnitAbilities", old_units), G_SetSLKRows("AbilityData", old_abils);
    free_slk_rows(units), free_slk_rows(abils);
}
#endif
