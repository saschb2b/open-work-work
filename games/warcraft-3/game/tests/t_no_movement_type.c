#ifdef BZ_TESTS
/* zero-collision-cells.j, batches K and M (#964). The fixture's Footman stands in for the Knight.
 * Both have positive speed before the map clears umvt. The Peasant has no movetp cell in the fixture. */
#include "test.h"
#include "../g_local.h"
#include "../skills/s_skills.h"

void setup_test_world(void);
void reset_entities(void);

TEST(wc3_no_movement_type, empty_map_edit_stacks_and_leaves_the_cell_free) {
    float zero = 0;
    unitModification_t edits[] = {
        { .modID = MAKEFOURCC('u','c','o','l'), .type = mod_real, .data = &zero },
        { .modID = MAKEFOURCC('u','m','v','t'), .type = mod_moveType, .data = "" },
        { .modID = MAKEFOURCC('u','m','v','t'), .type = mod_moveType, .data = "_" },
    };
    unitData_t rows[] = {
        { .originalUnitID = MAKEFOURCC('h','f','o','o'), .numbeOfModifications = 2, .modifications = edits },
        { .originalUnitID = MAKEFOURCC('h','p','e','a'), .numbeOfModifications = 1, .modifications = edits },
        { .originalUnitID = MAKEFOURCC('h','b','a','r'), .numbeOfModifications = 1, .modifications = edits + 2 },
    };
    mapInfo_t map = { .num_originalUnits = 3, .originalUnits = rows };
    vec2_t const at = { 0, 0 }, dest = { 256, 0 };
    setup_test_world();
    G_SetMapUnitOverrides(&map);
    edict_t *fixed = unit_create(0, rows[0].originalUnitID, &at, 0);
    T_STREQ(fixed->data.UnitData->moveTypeName, "");
    T_ASSERT(fixed->data.UnitBalance->speed > 0);
    T_ASSERT(!G_UnitIsStructure(fixed));
    T_ASSERT(S_UnitCanTranslate(fixed)); /* it walks, through everything (no-movement-type.j, #2939) */
    T_ASSERT(G_UnitHasFlag(fixed, UNIT_FLAG_NO_PATHING));
    FOR_LOOP(i, 9) {
        edict_t *next = unit_create(0, rows[0].originalUnitID, &at, 0);
        T_FEQ(next->s.origin2.x, at.x, 0.001f);
        T_FEQ(next->s.origin2.y, at.y, 0.001f);
    }
    edict_t *worker = unit_create(0, rows[1].originalUnitID, &at, 0);
    T_FEQ(worker->s.origin2.x, at.x, 0.001f);
    T_FEQ(worker->s.origin2.y, at.y, 0.001f);
    T_ASSERT(S_UnitCanTranslate(worker));
    T_ASSERT(!M_UnitsShareCollisionDomain(fixed, worker));
    T_EQ(M_UnitDynamicPathingFlags(fixed, M_UnitStaticPathingFlags(worker)), 0);
    T_ASSERT(G_IssuePointOrderById(fixed, G_OrderId("move"), &dest));
    T_ASSERT(G_IssuePointOrderById(worker, G_OrderId("move"), &dest));
    /* A building with the stock sentinel still blocks ground units. */
    edict_t *barracks = unit_create(0, rows[2].originalUnitID, &dest, 0);
    T_ASSERT(M_UnitMoveDisabled(barracks));
    T_ASSERT(M_UnitsShareCollisionDomain(barracks, worker));
    reset_entities();
    G_SetMapUnitOverrides(NULL);
}
#endif
