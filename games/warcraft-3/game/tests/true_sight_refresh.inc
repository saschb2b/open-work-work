/* Script-created units and ward effects can start halfway through a simulation frame. */
TEST(wc3_true_sight_reach, timer_birth_sets_the_scan_phase) {
    tsrFix_t fix;
    tsr_setup(&fix, 16);
    fix.shade->spawn_time = level.time = 1200;
    level.timer_at = 1150;
    S_UnitAbilityEvent(fix.shade, A_UNIT_INIT);
    level.timer_at = 0;
    level.time = 1600;
    G_RunTimers();
    T_ASSERT(S_UnitIsInvisibleToPlayer(fix.target, 0));
    cstring_t file = Test_TempPath("true-sight-phase.sav");
    uint32_t target = fix.target->s.number;
    T_ASSERT(WriteGame(file));
    T_ASSERT(ReadGame(file));
    fix.target = g_edicts + target;
    remove(file);
    level.time = 1700;
    G_RunTimers();
    T_ASSERT(!S_UnitIsInvisibleToPlayer(fix.target, 0));
    tsr_done(&fix);
}

/* Either detector may supply the contact. Removing one must leave the other's own clock intact. */
TEST(wc3_true_sight_reach, overlapping_scans_and_reused_slots) {
    tsrFix_t fix;
    tsr_setup(&fix, 16);
    edict_t *other = alloc_test_unit(fix.shade->class_id, 800, 0);
    other->svflags |= SVF_MONSTER;
    other->health.value = other->health.max_value = 300;
    other->s.player = 0;
    other->unit_state->ranks[0] = fix.shade->unit_state->ranks[0];
    other->spawn_time = 1200;
    fix.shade->spawn_time = 1000;
    level.time = 1500;
    G_RunTimers();
    fix.target->s.origin2.x = 1100;
    level.time = 1700;
    G_RunTimers();
    level.time = 2000;
    G_RunTimers();
    T_ASSERT(S_UnitIsDetectedByPlayer(fix.target, 0));
    G_FreeEdict(other);
    T_ASSERT(!S_UnitIsDetectedByPlayer(fix.target, 0));
    fix.target->s.origin2.x = 400;
    level.time = 2500;
    G_RunTimers();
    T_ASSERT(S_UnitIsDetectedByPlayer(fix.target, 0));
    uint32_t slot = fix.target->s.number;
    G_FreeEdict(fix.target);
    level.time = 3600;
    edict_t *first = alloc_test_unit(FS_SLKKey("hfoo"), 400, 0);
    edict_t *next = alloc_test_unit(FS_SLKKey("hfoo"), 400, 0);
    fix.target = first->s.number == slot ? first : next;
    T_EQ(fix.target->s.number, slot);
    fix.target->s.player = 1;
    T_ASSERT(!S_UnitIsDetectedByPlayer(fix.target, 0));
    level.time = 4000;
    G_RunTimers();
    T_ASSERT(S_UnitIsDetectedByPlayer(fix.target, 0));
    tsr_done(&fix);
}

/* A detector samples all contacts even if no viewer queried them on the scan frame. */
TEST(wc3_true_sight_reach, crossing_waits_for_next_scan_even_after_reload) {
    tsrFix_t fix;
    tsr_setup(&fix, 16);
    cstring_t file = Test_TempPath("true-sight.sav");
    uint32_t target = fix.target->s.number;
    fix.shade->spawn_time = 1000;
    fix.target->s.origin2.x = 1000;
    level.time = 1500;
    G_RunTimers();
    level.time = 1600;
    fix.target->s.origin2.x = 850;
    G_RunTimers();
    T_ASSERT(S_UnitIsInvisibleToPlayer(fix.target, 0));
    level.time = 2000;
    G_RunTimers();
    level.time = 2100;
    fix.target->s.origin2.x = 1000;
    G_RunTimers();
    T_ASSERT(!S_UnitIsInvisibleToPlayer(fix.target, 0));
    T_ASSERT(WriteGame(file));
    level.time = 2500;
    G_RunTimers();
    T_ASSERT(S_UnitIsInvisibleToPlayer(fix.target, 0));
    T_ASSERT(ReadGame(file));
    fix.target = g_edicts + target;
    T_ASSERT(!S_UnitIsInvisibleToPlayer(fix.target, 0));
    level.time = 2500;
    G_RunTimers();
    T_ASSERT(S_UnitIsInvisibleToPlayer(fix.target, 0));
    remove(file);
    tsr_done(&fix);
}
