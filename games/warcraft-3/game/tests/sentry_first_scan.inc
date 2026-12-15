/* unit-detection.j, 1.29.2: ward made at tick 8, first reveal at tick 14 (#1725). */
TEST(wc3_spell, sentry_ward_waits_for_its_own_first_scan) {
    wardFix_t fix;
    vec2_t point = { 128, 128 };
    ward_setup(&fix);
    level.time = 800;
    fix.caster->unit_state->ranks[0] = MAKE(heroability_t, .code = BZ_AEYE, .level = 1);
    fix.enemy->s.origin2 = (vec2_t){ 200, 128 };
    fix.enemy->s.renderfx |= RF_HIDDEN;
    unit_addtimedstatus(fix.enemy, "Binv", 1, 5.0f);
    T_ASSERT(S_CastPointTargetSpell(fix.caster, BZ_AEYE, &point));
    T_ASSERT(S_UnitIsInvisibleToPlayer(fix.enemy, 0));
    level.time = 1300;
    T_ASSERT(S_UnitIsInvisibleToPlayer(fix.enemy, 0));
    G_RunTimers();
    level.time = 1400;
    T_ASSERT(!S_UnitIsInvisibleToPlayer(fix.enemy, 0));
    ward_done(&fix);
}
