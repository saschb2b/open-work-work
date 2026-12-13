#ifdef BZ_TESTS

/* Ghost (Visible), Aeth, on the wards (Sentry Ward, Stasis Trap) and any unit a map gives it, as measured in 1.29.2
 * (docs/games/warcraft-3/invisibility.md#aeth-ghost-visible): other units walk through its holder, and with
 * Does Not Block Buildings (DataB, 1 in the stock row) a building can be placed over it. A ward whose Aeth was
 * removed blocks both. Polymorph and Hex still take its holder, whatever Immune to Morph Effects (DataA) says.
 * Before (issue #596) Aeth did nothing: its holder blocked like any unit. */

#include "test.h"
#include "../g_local.h"

#define GV(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define GV_WARD 16.0f // world units; oeye's collision, 1.29.2
#define GV_STEPS 60 // move thinks; far more than the 120 units of the walk need

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

/* Aeth as 1.29.2 has it (DataA Immune to Morph Effects 1, DataB Does Not Block Buildings 1), and a map's copy of it
 * with DataB 0. */
static char const gv_abilities[] =
    "ID;PWXL;N;E\nB;X6;Y3;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"targs1\"\nC;X5;K\"DataA1\"\nC;X6;K\"DataB1\"\n"
    "C;X1;Y2;K\"Aeth\"\nC;X2;K\"Aeth\"\nC;X3;K1\nC;X4;K\"_\"\nC;X5;K1\nC;X6;K1\n"
    "C;X1;Y3;K\"A0eb\"\nC;X2;K\"Aeth\"\nC;X3;K1\nC;X4;K\"_\"\nC;X5;K1\nC;X6;K0\n"
    "E\n";

static UnitAbilities_t const gv_ghost = { .abilList = "Aeth" }, gv_ghost_blocks = { .abilList = "A0eb" };
static UnitAbilities_t const gv_none = { .abilList = "" };

typedef struct { slkTestData_t *rows, *old; } gvFix_t;

static void gv_begin(gvFix_t *fix) {
    reset_entities(); setup_test_world();
    fix->rows = parse_slk_string(gv_abilities);
    fix->old = G_SetSLKRows("AbilityData", fix->rows);
}

static void gv_end(gvFix_t *fix) {
    G_SetSLKRows("AbilityData", fix->old);
    free_slk_rows(fix->rows);
    reset_entities(); setup_test_world();
}

/* A standing unit of player 1 with `spells`, initialized as a spawn initializes it. */
static edict_t *gv_ward(float x, float y, UnitAbilities_t const *spells) {
    edict_t *ward = alloc_test_unit(GV('o', 'e', 'y', 'e'), x, y);
    ward->s.player = 1; ward->svflags |= SVF_MONSTER; ward->movetype = MOVETYPE_STEP; ward->s.model = 1;
    ward->collision = GV_WARD; ward->stand = unit_stand;
    ward->data.UnitAbilities = spells;
    S_UnitAbilityEvent(ward, A_UNIT_INIT);
    unit_stand(ward);
    gi.LinkEntity(ward);
    return ward;
}

/* Whether player 0's Barracks can be placed over a ward of `spells` standing on the snapped site. */
static buildPlacementResult_t gv_place(UnitAbilities_t const *spells) {
    static UnitAbilities_t const repair = { .abilList = "Arep" };
    gvFix_t fix;
    vec2_t requested = { 64.0f, 64.0f }, snapped;
    uint32_t const barracks = GV('h', 'b', 'a', 'r');
    edict_t *builder;
    buildPlacementResult_t result;
    gv_begin(&fix);
    builder = alloc_test_unit(GV('h', 'p', 'e', 'a'), 64.0f, 64.0f);
    builder->data.UnitAbilities = &repair; builder->svflags |= SVF_MONSTER; builder->collision = 16.0f;
    T_EQ(G_EvaluateBuildPlacement(builder, barracks, &requested, &snapped), PLACE_OK);
    gv_ward(snapped.x, snapped.y, spells);
    result = G_EvaluateBuildPlacement(builder, barracks, &requested, &snapped);
    gv_end(&fix);
    return result;
}

/* How far sideways a Footman walking 120 east strays passing a ward of `spells` 60 ahead on its line. */
static float gv_detour(UnitAbilities_t const *spells) {
    gvFix_t fix;
    edict_t *mover;
    vec2_t const dest = { 120.0f, 0.0f };
    float most = 0.0f;
    gv_begin(&fix);
    gv_ward(60.0f, 0.0f, spells);
    mover = alloc_test_unit(GV('h', 'f', 'o', 'o'), 0.0f, 0.0f);
    mover->movetype = MOVETYPE_STEP; mover->collision = 16.0f; mover->s.model = 1; mover->stand = unit_stand;
    unit_stand(mover);
    gi.LinkEntity(mover);
    unit_issueorder(mover, "move", &dest);
    FOR_LOOP(i, GV_STEPS) {
        if (!mover->currentmove || strcmp(mover->currentmove->animation, "walk")) break;
        mover->currentmove->think(mover);
        most = MAX(most, fabsf(mover->s.origin2.y));
    }
    T_ASSERT(mover->s.origin2.x > 60.0f);
    gv_end(&fix);
    return most;
}

/* A building is placed over a ward with Aeth and Does Not Block Buildings; without Aeth, or with DataB 0, the ward
 * blocks the site. */
TEST(wc3_ghost_visible, a_building_can_be_placed_over_its_holder) {
    T_EQ(gv_place(&gv_ghost), PLACE_OK);
    T_EQ(gv_place(&gv_none), PLACE_UNIT_BLOCKED);
    T_EQ(gv_place(&gv_ghost_blocks), PLACE_UNIT_BLOCKED);
}

/* A unit walks straight through a ward with Aeth; it goes around one without. */
TEST(wc3_ghost_visible, units_walk_through_its_holder) {
    T_ASSERT(gv_detour(&gv_ghost) < 1.0f);
    T_ASSERT(gv_detour(&gv_none) > 1.0f);
}

/* A game saved with a ward out loads with the ward still letting units through and buildings over it. */
TEST(wc3_ghost_visible, a_saved_ward_keeps_its_ghost) {
    cstring_t path = Test_TempPath("ghost-visible-save.bin");
    uint32_t const both = UNIT_BALANCE_GHOST_VISIBLE | UNIT_BALANCE_NO_BUILD_BLOCK;
    gvFix_t fix;
    edict_t *ward;
    gv_begin(&fix);
    ward = gv_ward(60.0f, 0.0f, &gv_ghost);
    T_EQ(ward->runtime.flags & both, both);
    T_ASSERT(WriteGame(path));
    ward->runtime.flags &= ~both;
    T_ASSERT(ReadGame(path));
    T_EQ(ward->runtime.flags & both, both);
    remove(path);
    gv_end(&fix);
}

#endif
