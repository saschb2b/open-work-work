/* A detector made between global half seconds must wait its own half second (#1725). */
static void tsr_first_scan(uint32_t code) {
    tsrFix_t fix;
    tsr_setup(&fix, 16);
    fix.shade->unit_state->ranks[0].code = code;
    fix.shade->spawn_time = level.time = 1150;
    fix.target->s.origin2.x = 400;
    T_ASSERT(!S_UnitIsDetectedByPlayer(fix.target, 0));
    level.time = 1500;
    G_RunTimers();
    T_ASSERT(!S_UnitIsDetectedByPlayer(fix.target, 0));
    level.time = 1650;
    T_ASSERT(S_UnitIsInvisibleToPlayer(fix.target, 0));
    G_RunTimers();
    level.time = 1700;
    T_ASSERT(S_UnitIsDetectedByPlayer(fix.target, 0));
    T_ASSERT(!tsr_seen_at(&fix, 918));
    tsr_done(&fix);
}

TEST(wc3_true_sight_reach, shade_waits_for_its_first_scan) {
    tsr_first_scan(TSR_ATRU);
}

TEST(wc3_true_sight_reach, researched_magic_sentry_waits_for_its_first_scan) {
    uint32_t const tech = MAKEFOURCC('R','h','s','e');
    int32_t const old = G_GetPlayerTechResearchedLevel(&game.clients[0], tech);
    G_SetPlayerTechResearched(&game.clients[0], tech, 1);
    tsr_first_scan(MAKEFOURCC('A','d','t','s'));
    G_SetPlayerTechResearched(&game.clients[0], tech, old);
}
