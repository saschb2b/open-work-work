/* #2309: the next shot starts in the previous sequence's tail. Use the
 * generated model's one-second Stand as the clip so unit_setmove selects
 * the same interval every swing, without aat_frame resetting the frame. */
TEST(wc3_attack_animation_tail, every_repeated_shot_reaches_damage_point) {
    edict_t *target;
    aat_begin(1000);
    edict_t *unit = aat_attacker(WPN_MISSILE, 0.8f, 0.4f, 0.2f, &target);
    T_ASSERT(aat_until_swing(unit));
    unit->s.model = G_RegisterModel("TestUI\\Models\\anim_pulse.mdx");
    umove_t *move = unit->currentmove;
    cstring_t const saved = move->animation;
    move->animation = "stand";
    G_SetUnitAnimation(unit, move->animation);
    FOR_LOOP(i, 32) aat_frame();
    move->animation = saved;
    T_FEQ(target->health.value, AAT_LIFE - 4 * (AAT_HIT + 1), 0.1f);
}
