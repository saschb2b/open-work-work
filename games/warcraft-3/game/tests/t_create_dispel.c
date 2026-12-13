#ifdef BZ_TESTS
/*
 * t_create_dispel.c — a Blight Dispel structure (Abli with DataB 0: Abds, Abdl) leaves the Blight a living Blight
 * Growth source keeps, as 1.29.2 does (issue #984, tools/parity/probes/create-dispel-grid.j): a Farm made inside a
 * standing Ziggurat's Blight clears none of it, at once or later, and a Lumber Mill made where a Ziggurat was removed
 * earlier in the same frame keeps that Ziggurat's corner, since RemoveUnit frees the unit only after the frame. Once
 * the Ziggurat is gone the dispeller clears its corner. The dispel steps cleared every corner of their circle.
 */
#include "../g_local.h"
#include "shared/test.h"

slkTestData_t *parse_slk_string(char const *slk_text);
void free_slk_rows(slkTestData_t *rows);
void reset_entities(void);
void setup_test_world(void);

/* Stock Abgs (the Ziggurat's) on the Footman and stock Abds (the Farm's and Lumber Mill's) on the Peasant, the
 * fixture archive's units, so unit_create can make them. */
static const char cdi_units[] =
    "ID;PWXL;N;E\nB;X2;Y3;D0\n"
    "C;X1;Y1;K\"unitAbilID\"\nC;X2;K\"abilList\"\n"
    "C;X1;Y2;K\"hfoo\"\nC;X2;K\"Abgs\"\n"
    "C;X1;Y3;K\"hpea\"\nC;X2;K\"Abds\"\n"
    "E\n";
static const char cdi_abilities[] =
    "ID;PWXL;N;E\nB;X6;Y3;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"Dur1\"\nC;X4;K\"Area1\"\nC;X5;K\"DataA1\"\nC;X6;K\"DataB1\"\n"
    "C;X1;Y2;K\"Abgs\"\nC;X2;K\"Abli\"\nC;X3;K0.08\nC;X4;K768\nC;X5;K64\nC;X6;K1\n"
    "C;X1;Y3;K\"Abds\"\nC;X2;K\"Abli\"\nC;X3;K0.08\nC;X4;K768\nC;X5;K64\nC;X6;K0\n"
    "E\n";

typedef struct {
    slkTestData_t *units, *abils, *old_units, *old_abils;
} cdiData_t;

static cdiData_t cdi_begin(void) {
    cdiData_t d = { parse_slk_string(cdi_units), parse_slk_string(cdi_abilities) };
    reset_entities();
    setup_test_world();
    d.old_units = G_SetSLKRows("UnitAbilities", d.units), d.old_abils = G_SetSLKRows("AbilityData", d.abils);
    level.time = 1000;
    return d;
}

static void cdi_end(cdiData_t *d) {
    reset_entities();
    G_SetSLKRows("UnitAbilities", d->old_units), G_SetSLKRows("AbilityData", d->old_abils);
    free_slk_rows(d->units), free_slk_rows(d->abils);
}

/* structure.j's sequence: a Ziggurat made and removed, then a Lumber Mill made and removed at its point, in one
 * frame. 1.29.2 keeps the Ziggurat's corner (Ziggurats asked for near (0, 0) later went to it). */
TEST(wc3_create_dispel, a_dispeller_keeps_the_corner_of_a_source_removed_in_the_same_frame) {
    cdiData_t d = cdi_begin();
    vec2_t const at = { 32.0f, -32.0f };
    edict_t *zig, *mill;

    zig = unit_create(0, MAKEFOURCC('h','f','o','o'), &at, 270.0f);
    T_NOT_NULL(zig);
    T_ASSERT(G_IsPointBlighted(&at));
    G_DeferFreeEdict(zig);
    mill = unit_create(0, MAKEFOURCC('h','p','e','a'), &at, 270.0f);
    T_NOT_NULL(mill);
    T_FEQ(G_GetBlightGrowth(mill)->radius, 64.0f, 0.001f);
    G_DeferFreeEdict(mill);
    G_RunDeferredFrees();
    T_ASSERT(!zig->inuse && !mill->inuse);
    T_ASSERT(G_IsPointBlighted(&at));
    cdi_end(&d);
}

/* A Farm made 512 east of a Ziggurat whose Blight has grown to 768 clears none of it, in its creating frame or in
 * the second its own circle grows to 768. */
TEST(wc3_create_dispel, a_living_sources_blight_stays_under_a_dispeller) {
    cdiData_t d = cdi_begin();
    vec2_t const zat = { 0.0f, 0.0f }, fat = { 512.0f, 0.0f };
    vec2_t const probes[] = { { 512.0f, 0.0f }, { 640.0f, 64.0f }, { 384.0f, -128.0f }, { 128.0f, 256.0f } };
    edict_t *zig, *farm;

    zig = unit_create(0, MAKEFOURCC('h','f','o','o'), &zat, 270.0f);
    T_NOT_NULL(zig);
    for (; level.time <= 2000; level.time += 40) G_RunEntities();
    T_FEQ(G_GetBlightGrowth(zig)->radius, 768.0f, 0.001f);
    FOR_LOOP(i, sizeof(probes) / sizeof(*probes)) T_ASSERT(G_IsPointBlighted(&probes[i]));
    farm = unit_create(0, MAKEFOURCC('h','p','e','a'), &fat, 270.0f);
    T_NOT_NULL(farm);
    FOR_LOOP(i, sizeof(probes) / sizeof(*probes)) T_ASSERT(G_IsPointBlighted(&probes[i]));
    for (; level.time <= 3200; level.time += 40) G_RunEntities();
    T_FEQ(G_GetBlightGrowth(farm)->radius, 768.0f, 0.001f);
    FOR_LOOP(i, sizeof(probes) / sizeof(*probes)) T_ASSERT(G_IsPointBlighted(&probes[i]));
    cdi_end(&d);
}

/* The inverse: once the Ziggurat is freed, a dispeller made at its point clears its corner (1.29.2 cleared it one
 * second later, create-dispel-grid.j). */
TEST(wc3_create_dispel, a_dispeller_clears_the_corner_of_a_source_that_is_gone) {
    cdiData_t d = cdi_begin();
    vec2_t const at = { 32.0f, -32.0f };
    edict_t *zig;

    zig = unit_create(0, MAKEFOURCC('h','f','o','o'), &at, 270.0f);
    T_NOT_NULL(zig);
    G_FreeEdict(zig);
    T_ASSERT(G_IsPointBlighted(&at));
    T_NOT_NULL(unit_create(0, MAKEFOURCC('h','p','e','a'), &at, 270.0f));
    T_ASSERT(!G_IsPointBlighted(&at));
    cdi_end(&d);
}
#endif
