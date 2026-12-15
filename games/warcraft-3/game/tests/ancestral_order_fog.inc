/* Lost Temple #2251: only vision changes between the two orders on the same owned corpse. */
TEST(wc3_ancestral_spirit_order, aimed_order_needs_sight_of_the_corpse_location) {
    asoFix_t fix;
    aso_begin(&fix, 320);
    fix.walker->runtime.sight_radius.day = fix.walker->runtime.sight_radius.night = 64;
    G_FowInit();
    G_FowConnectPlayer(0);
    G_FowUpdate();
    T_ASSERT(!G_FowPointIsVisible(0, &fix.tauren->s.origin2));
    T_ASSERT(!G_IssueUnitTargetOrder(fix.walker, "ancestralspirittarget", fix.tauren, false, 0));
    T_EQ(G_GetCurrentOrderId(fix.walker), 0u);
    G_FowRevealEntireMapTimed(0, 5);
    G_FowUpdate();
    T_ASSERT(G_FowPointIsVisible(0, &fix.tauren->s.origin2));
    T_ASSERT(G_IssueUnitTargetOrder(fix.walker, "ancestralspirittarget", fix.tauren, false, 0));
    aso_run(ASO_FRAMES);
    T_ASSERT(!M_IsDead(fix.tauren));
    G_FowShutdown();
    aso_end(&fix);
}
