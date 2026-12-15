TEST(wc3_scroll_regeneration, salve_pays_45_pulses_unless_damaged) {
    srgFixture_t f = srg_begin();
    f.foot->health.max_value = f.control->health.max_value = 800;
    abilityitem_t salve = S_AbilityItem(MAKEFOURCC('A','I','r','l'));
    spellTarget_t target = { .type = SPELL_TARGET_UNIT, .entity = f.foot };
    abilityCall_t call = MAKE(abilityCall_t, .item = &salve, .target = &target);
    T_ASSERT(S_AbilityMessage(f.user, A_EXECUTE, &call));
    srg_run_until(&f, 3900);
    T_FEQ(f.foot->health.value, f.control->health.value, 0.001f);
    srg_run_until(&f, 4000);
    T_FEQ(f.foot->health.value - f.control->health.value, 400.0f / 45, 0.002f);
    srg_run_until(&f, 48000);
    T_FEQ(f.foot->health.value - f.control->health.value, 400, 0.01f);
    T_NULL(unit_findstatus(f.foot, SRG_LIFE));
    T_ASSERT(S_AbilityMessage(f.user, A_EXECUTE, &call));
    srg_life_buff(f.foot);
    edict_t *attacker = srg_unit(50);
    attacker->s.player = 1;
    S_ResolveAttackHit(attacker, f.foot, 20);
    T_NULL(unit_findstatus(f.foot, SRG_LIFE));
    srg_end(&f);
}
