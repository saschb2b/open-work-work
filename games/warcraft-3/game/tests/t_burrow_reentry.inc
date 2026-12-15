/* A Peon already in the circle after Stand Down has no approach leg on
 * the second call (#2273). Neither call should leave a walking passenger. */
TEST(wc3_burrow_board_order, in_range_calls_board_once_without_an_extra_step) {
    bboWorld_t w;
    bbo_begin(&w, BBO_REACH);
    FOR_LOOP(i, 2) {
        vec2_t const at = w.peon->s.origin2;
        T_ASSERT(Vector2_distance(&at, &w.burrow->s.origin2) <= BBO_REACH);
        T_ASSERT(unit_issueimmediateorder(w.burrow, "battlestations"));
        T_EQ(S_CargoTransportForUnit(w.peon), w.burrow);
        level.time += FRAMETIME;
        G_RunEntities();
        T_EQ(S_CargoUnitAt(w.burrow, 0), w.peon);
        T_EQ(S_CargoUnitAt(w.burrow, 1), NULL);
        T_ASSERT(!w.peon->currentmove->travel);
        T_FEQ(w.peon->s.origin2.x, at.x, 0.001f);
        T_FEQ(w.peon->s.origin2.y, at.y, 0.001f);
        T_ASSERT(unit_issueimmediateorder(w.burrow, "standdown"));
        T_ASSERT(!S_CargoTransportForUnit(w.peon));
        T_ASSERT(!G_UnitHasFlag(w.peon, UNIT_FLAG_PAUSED));
    }
    bbo_end(&w);
}
