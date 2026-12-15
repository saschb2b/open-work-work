/* Lost Temple, spirit-edge.j. The last movement update is 30 ms even when
 * the cast thinker runs once per 100 ms server frame. */
TEST(wc3_ancestral_spirit_order, stops_on_first_movement_update_in_range) {
    static float const gaps[] = {430, 450, 700};
    static float const walked[] = {0, 24.297f, 275.354f};
    FOR_LOOP(i, sizeof(gaps) / sizeof(gaps[0])) {
        asoFix_t fix;
        aso_begin(&fix, gaps[i]);
        fix.tauren->collision = 48;
        T_ASSERT(G_IssueUnitTargetOrder(fix.walker, "ancestralspirittarget", fix.tauren, false, 0));
        aso_run(ASO_FRAMES * 2);
        T_ASSERT(!M_IsDead(fix.tauren));
        T_FEQ(fix.walker->s.origin2.x, walked[i], 0.1f);
        aso_end(&fix);
    }
}
