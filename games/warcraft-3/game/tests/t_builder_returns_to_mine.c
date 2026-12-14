#ifdef BZ_TESTS
/*
 * A Peon whose building finishes goes back to gold (#1705). In 1.29.2 (tools/parity/probes/econ-build-return.j) a
 * Peon that had no order before building a Burrow 1341 from its mine came out of the finished Burrow with the current
 * order harvest and walked the 1162 to the mine; Peasants whose Farms finished 450 from the mine stood idle. Open Work
 * Work stood the Peon idle beside its Burrow.
 */
#include "t_builder_mine.h"

TEST(wc3_builder_returns_to_mine, a_peon_leaves_its_finished_burrow_for_the_mine) {
    slkTestData_t *rows = parse_slk_string(brm_slk);
    slkTestData_t *old = G_SetSLKRows("AbilityData", rows);
    edict_t *mine, *peon = brm_build("Ahar", &mine);
    T_ASSERT(!(peon->s.renderfx & RF_HIDDEN));
    T_EQ(G_ScriptCurrentOrderId(peon), G_OrderId("harvest"));
    T_ASSERT(peon->goalentity == mine);
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

/* A builder that cannot mine has nothing to go back to and stands, as before. */
TEST(wc3_builder_returns_to_mine, a_builder_without_harvest_stands) {
    slkTestData_t *rows = parse_slk_string(brm_slk);
    slkTestData_t *old = G_SetSLKRows("AbilityData", rows);
    edict_t *mine, *peon = brm_build("", &mine);
    T_ASSERT(!(peon->s.renderfx & RF_HIDDEN));
    T_EQ(G_ScriptCurrentOrderId(peon), 0);
    T_ASSERT(peon->goalentity != mine);
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

#endif
