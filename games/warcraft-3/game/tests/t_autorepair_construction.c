#ifdef BZ_TESTS
/*
 * #1606: 1.29.2's Auto Repair never power-builds. Retail probe buildlogrep (walkback kit, no AI script): Peasant A was
 * ordered to build a Barracks, Peasant B stood idle about 300 units from the site with Repair autocast on
 * (repairon, 852025). B received no order until the Barracks finished, 60.07 s after it began (bldtm 60). The engine
 * sent B as a Power Build helper, so the computer's Barracks (common.ai's SetPeonsRepair(true)) took 55.7 s.
 */
#include "../g_local.h"
#include "t_utils.h"
#include "shared/test.h"

TEST(wc3_autorepair_construction, auto_repair_leaves_a_construction_its_builder_works_on) {
    UnitAbilities_t abilities = { .abilList = "Ahrp" };
    slkTestData_t *rows, *old = building_install_repair_data(&rows);
    edict_t *builder, *helper, *building;

    reset_entities();
    setup_test_world();
    builder = alloc_test_unit(MAKEFOURCC('h','p','e','a'), 0, 0);
    helper = alloc_test_unit(MAKEFOURCC('h','p','e','a'), 0, 96);
    building = alloc_test_unit(MAKEFOURCC('h','b','a','r'), 64, 0);
    builder->data.UnitAbilities = helper->data.UnitAbilities = &abilities;
    builder->s.player = helper->s.player = building->s.player = 0;
    helper->runtime.acquisition_range = 400.0f;
    building->health.max_value = 1000.0f;
    building->health.value = 100.0f;
    building->svflags |= SVF_MONSTER;
    gi.LinkEntity(builder); gi.LinkEntity(helper); gi.LinkEntity(building);
    G_AddConstruction(building);
    G_GetConstruction(building)->paused = true;
    G_GetConstruction(building)->type = CONSTRUCTION_HUMAN;
    T_ASSERT(S_OrderRepair(builder, building, MAKEFOURCC('A','h','r','p')));
    T_ASSERT(builder->build == building);

    T_ASSERT(S_SetRepairAutocast(helper, true));
    G_TryUnitAutocast(helper);
    T_ASSERT(helper->build != building);
    /* A worker still on its way there has the site as well (#3355 made only one at work its first builder). */
    S_CancelRepair(builder);
    builder->s.origin2.x = -800.0f, gi.LinkEntity(builder);
    T_ASSERT(S_OrderRepair(builder, building, MAKEFOURCC('A','h','r','p')));
    G_TryUnitAutocast(helper);
    T_ASSERT(helper->build != building);
    /* An explicit Repair order still power-builds, as the player's own command does in 1.29.2. */
    T_ASSERT(S_OrderRepair(helper, building, MAKEFOURCC('A','h','r','p')));
    T_ASSERT(helper->build == building);

    building_restore_repair_data(old, rows);
}
#endif
