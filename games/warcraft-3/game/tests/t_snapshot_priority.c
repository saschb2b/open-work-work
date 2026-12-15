#ifdef BZ_TESTS
#include "t_utils.h"
#include "games/warcraft-3/common/minimap.h"

extern uint32_t g_test_overlay_queries;

/* Ranking needs to know whether a contact exists. Only the survivor needs the specific icon. */
TEST(wc3_snapshot_priority, rank_without_mine_queries) {
    static UnitAbilities_t const skills = { .abilList = "Abgm" };
    edict_t *unit;
    reset_entities();
    setup_test_world();
    unit = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 0, 0);
    unit->svflags |= SVF_MONSTER;
    unit->health.value = 100;
    unit->data.UnitAbilities = &skills;
    g_test_overlay_queries = 0;
    T_ASSERT(G_IsSnapshotPriorityEntity(0, unit));
    T_EQ(g_test_overlay_queries, 0);
    T_EQ(G_WC3_MinimapMarkerForEntity(unit, &unit->s), WC3_MINIMAP_CONTACT_GOLD_HAUNTED);
    unit->s.flags |= EF_NOT_SELECTABLE;
    T_ASSERT(!G_IsSnapshotPriorityEntity(0, unit));
    T_EQ(G_WC3_MinimapMarkerForEntity(unit, &unit->s), WC3_MINIMAP_CONTACT_NONE);
}
#endif
