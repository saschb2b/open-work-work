#ifdef BZ_TESTS
#include "test.h"
#include "../skills/s_skills.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void setup_test_world(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

/* Stock-shaped retail 1.29.2 AbilityData rows for Abli:
 * Bli1 (DataA1) = Expansion Amount (64), Bli2 (DataB1) = Creates Blight (0/1). */
static char const blight_retail_slk[] =
    "C;Y1;X1;K\"alias\"\n"
    "C;Y1;X2;K\"code\"\n"
    "C;Y1;X3;K\"Dur1\"\n"
    "C;Y1;X4;K\"Area1\"\n"
    "C;Y1;X5;K\"DataA1\"\n"
    "C;Y1;X6;K\"DataB1\"\n"
    "C;Y2;X1;K\"Abgs\"\n"
    "C;Y2;X2;K\"Abli\"\n"
    "C;Y2;X3;K0.08\n"
    "C;Y2;X4;K768\n"
    "C;Y2;X5;K64\n"
    "C;Y2;X6;K1\n"
    "C;Y3;X1;K\"Abds\"\n"
    "C;Y3;X2;K\"Abli\"\n"
    "C;Y3;X3;K0.08\n"
    "C;Y3;X4;K768\n"
    "C;Y3;X5;K64\n"
    "C;Y3;X6;K0\n"
    "E\n";

TEST(wc3_blight_retail, growth_expands_by_dataA_and_creates_by_dataB) {
    uint32_t const abgs = MAKEFOURCC('A','b','g','s');
    slkTestData_t *rows = parse_slk_string(blight_retail_slk);
    slkTestData_t *old = G_SetSLKRows("AbilityData", rows);
    vec2_t near_pt = { 0.0f, 0.0f }, mid_pt = { 128.0f, 0.0f };
    edict_t *ziggurat;

    setup_test_world(); level.time = 0;
    ziggurat = alloc_test_unit(MAKEFOURCC('h','p','e','a'), 0.0f, 0.0f);
    ziggurat->s.player = 0; ziggurat->think = monster_think;
    ziggurat->unit_state->overrides.added[0] = abgs; ARRAY_COUNT(ziggurat->unit_state->overrides.added) = 1;
    T_ASSERT(S_UnitAbilityEvent(ziggurat, A_UNIT_INIT));
    T_FEQ(G_GetBlightGrowth(ziggurat)->radius, 0.0f, 0.001f);

    /* One 0.08s tick must grow by DataA1=64 (not DataB1=1). The first step is due at once (#768); a frame takes every
     * step it owes (#933), so the first update runs at 0. */
    level.time = 0; G_RunEntities();
    T_FEQ(G_GetBlightGrowth(ziggurat)->radius, 64.0f, 0.001f);
    T_ASSERT(G_IsPointBlighted(&near_pt));
    T_ASSERT(!G_IsPointBlighted(&mid_pt));

    /* Two ticks reach 128, still the centre corner alone: SetBlight takes round(radius / 128) corners and none under
     * 192 (#932). Three reach 192 and the corners round it. */
    level.time = 80; G_RunEntities();
    T_FEQ(G_GetBlightGrowth(ziggurat)->radius, 128.0f, 0.001f);
    T_ASSERT(!G_IsPointBlighted(&mid_pt));
    level.time = 160; G_RunEntities();
    T_FEQ(G_GetBlightGrowth(ziggurat)->radius, 192.0f, 0.001f);
    T_ASSERT(G_IsPointBlighted(&mid_pt));

    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
}

TEST(wc3_blight_retail, dispel_clears_blight_and_does_not_protect_corners) {
    uint32_t const abds = MAKEFOURCC('A','b','d','s');
    slkTestData_t *rows = parse_slk_string(blight_retail_slk);
    slkTestData_t *old = G_SetSLKRows("AbilityData", rows);
    vec2_t center = { 0.0f, 0.0f }, ring = { 128.0f, 0.0f }, east = { 288.0f, 0.0f };
    edict_t *farm;

    setup_test_world(); level.time = 0;
    G_SetBlightRadius(&center, 384.0f, true);
    T_ASSERT(G_IsPointBlighted(&center));
    T_ASSERT(G_IsPointBlighted(&ring));

    farm = alloc_test_unit(MAKEFOURCC('h','p','e','a'), 0.0f, 0.0f);
    farm->s.player = 0; farm->think = monster_think;
    farm->unit_state->overrides.added[0] = abds; ARRAY_COUNT(farm->unit_state->overrides.added) = 1;
    T_ASSERT(S_UnitAbilityEvent(farm, A_UNIT_INIT));

    /* Abds has DataA1=64, DataB1=0: each 0.08s tick dispels 64 more radius, the first at once. Up to 128 that is the
     * centre corner alone, which clears the four tiles round it though their other corners stay blighted, as a Lumber
     * Mill made in a disc does in 1.29.2 (create-dispel-grid.j's disc, #1029); the ring's tile is east of them. */
    level.time = 0; G_RunEntities();
    T_FEQ(G_GetBlightGrowth(farm)->radius, 64.0f, 0.001f);
    T_ASSERT(!G_IsPointBlighted(&center));
    T_ASSERT(G_IsPointBlighted(&ring));

    /* 192 clears the corners round the centre but the one two to the east, which keeps the tile east of it. */
    level.time = 160; G_RunEntities();
    T_FEQ(G_GetBlightGrowth(farm)->radius, 192.0f, 0.001f);
    T_ASSERT(!G_IsPointBlighted(&ring));
    T_ASSERT(G_IsPointBlighted(&east));

    level.time = 320; G_RunEntities(); /* 320 rounds to the 3 corners the Blight was painted with */
    T_FEQ(G_GetBlightGrowth(farm)->radius, 320.0f, 0.001f);
    T_ASSERT(!G_IsPointBlighted(&east));

    /* A Blight Dispel building (DataB1=0) must NOT protect blight from G_DispelBlightRadius. */
    G_SetBlightPoint(&center, true);
    T_ASSERT(G_IsPointBlighted(&center));
    G_DispelBlightRadius(&center, 128.0f);
    T_ASSERT(!G_IsPointBlighted(&center));

    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
}
#endif
