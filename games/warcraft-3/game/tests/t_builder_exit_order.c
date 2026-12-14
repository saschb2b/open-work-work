#ifdef BZ_TESTS
/*
 * #2123. A Peon leaving the Burrow it finished fires an immediate order event first, with the nameless order 851974,
 * then the target order harvest on the mine. 1.29.2 (tools/parity/probes/econ-build-order.j) logged at the Burrow's
 * construct-finish "e i 55.70 2 id=851974" and then "e t 55.70 2 harvest unit=goldmine"; Open Work Work fired only
 * the harvest.
 */
#include "t_builder_mine.h"

/* The order id of the `n`th issued-order event of `unit` since the build began, 0 past the last; *type is its kind. */
static uint32_t beo_issued(edict_t const *unit, uint32_t n, EVENTTYPE *type) {
    for (uint32_t at = level.events.read; at != level.events.write; at++) {
        gameEvent_t const *ev = G_QueuedEvent(at);
        if (ev->edict != unit || ev->type < EVENT_PLAYER_UNIT_ISSUED_ORDER || ev->type > EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER)
            continue;
        if (!n--) return *type = ev->type, (uint32_t)ev->value;
    }
    return 0;
}

TEST(wc3_builder_exit_order, a_peon_out_of_its_burrow_issues_the_nameless_order_before_harvest) {
    slkTestData_t *rows = parse_slk_string(brm_slk);
    slkTestData_t *old = G_SetSLKRows("AbilityData", rows);
    edict_t *mine, *peon = brm_build("Ahar", &mine);
    EVENTTYPE type = 0;
    T_EQ(beo_issued(peon, 0, &type), 851974u);
    T_EQ(type, EVENT_PLAYER_UNIT_ISSUED_ORDER);
    T_EQ(beo_issued(peon, 1, &type), G_OrderId("harvest"));
    T_EQ(type, EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER);
    T_EQ(beo_issued(peon, 2, &type), 0u);
    T_EQ(G_ScriptCurrentOrderId(peon), G_OrderId("harvest"));
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}
#endif
