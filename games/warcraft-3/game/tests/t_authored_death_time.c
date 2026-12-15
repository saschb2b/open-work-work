#ifdef BZ_TESTS

#include "t_utils.h"

static UnitData_t const authored_death_flyer = {
    .id = MAKEFOURCC('h','g','y','r'), .death = 0.35f,
};
static UnitData_t const authored_death_zero = { .id = MAKEFOURCC('h','g','y','r') };
static UnitData_t const authored_death_absent;
static UnitData_t const authored_death_footman = {
    .id = MAKEFOURCC('h','f','o','o'), .death = 0.55f,
    .deathType = UNIT_DEATH_TYPE_RAISE | UNIT_DEATH_TYPE_DECAY,
};
static animation_t const authored_death_short_clip = { .name = "Death", .interval = { 1000, 1100 } };
static animation_t const authored_death_long_clip = { .name = "Death", .interval = { 1000, 2000 } };

static edict_t *authored_death_unit(uint32_t type, float x, UnitData_t const *data) {
    edict_t *unit = alloc_test_unit(type, x, 0.0f);
    unit->s.player = 0;
    unit->svflags |= SVF_MONSTER;
    unit->stand = unit_stand;
    unit->die = unit_die;
    unit->think = monster_think;
    unit->animation_speed = 1.0f;
    unit->data.UnitData = data;
    return unit;
}

static void authored_death_kill(edict_t *unit, animation_t const *clip) {
    unit_die(unit, NULL);
    unit->animation = clip;
    unit->s.frame = clip->interval[0];
}

static void authored_death_ticks(uint32_t frames) {
    FOR_LOOP(i, frames) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
    }
}

TEST(wc3_authored_death_time, same_authored_deadline_for_a_paused_unit_and_different_clips) {
    reset_entities();
    setup_test_world();
    level.time = 1000;
    edict_t *short_clip = authored_death_unit(authored_death_flyer.id, 0.0f, &authored_death_flyer);
    edict_t *long_clip = authored_death_unit(authored_death_flyer.id, 100.0f, &authored_death_flyer);
    edict_t *paused = authored_death_unit(authored_death_flyer.id, 200.0f, &authored_death_flyer);
    G_PauseUnit(paused, true);
    authored_death_kill(short_clip, &authored_death_short_clip);
    authored_death_kill(long_clip, &authored_death_long_clip);
    authored_death_kill(paused, &authored_death_short_clip);
    long_clip->animation_speed = 2.0f;
    authored_death_ticks(3);
    T_ASSERT(short_clip->inuse && long_clip->inuse && paused->inuse);
    T_ASSERT(G_UnitHasFlag(paused, UNIT_FLAG_PAUSED));
    authored_death_ticks(1);
    T_ASSERT(!short_clip->inuse && !long_clip->inuse && !paused->inuse);
}

TEST(wc3_authored_death_time, authored_zero_and_absent_unit_data_follow_distinct_paths) {
    static char const data[] =
        "ID;PWXL;N;E\nB;X3;Y2;D0\n"
        "C;X1;Y1;K\"unitID\"\nC;X2;K\"death\"\nC;X3;K\"deathType\"\n"
        "C;X1;Y2;K\"hgry\"\nC;X3;K0\nE\n";
    reset_entities();
    setup_test_world();
    level.time = 1000;
    slkTestData_t *rows = parse_slk_string(data), *old = G_SetSLKRows("UnitData", rows);
    uint32_t const gryphon = MAKEFOURCC('h','g','r','y');
    edict_t *zero = authored_death_unit(authored_death_zero.id, 0.0f, &authored_death_zero);
    edict_t *absent = authored_death_unit(authored_death_zero.id, 100.0f, &authored_death_absent);
    edict_t *omitted = authored_death_unit(gryphon, 200.0f, G_UnitData(gryphon));
    authored_death_kill(zero, &authored_death_long_clip);
    authored_death_kill(absent, &authored_death_long_clip);
    authored_death_kill(omitted, &authored_death_long_clip);
    authored_death_ticks(1);
    T_ASSERT(!zero->inuse);
    T_ASSERT(absent->inuse);
    T_ASSERT(omitted->inuse);
    authored_death_ticks(9);
    T_ASSERT(!absent->inuse);
    T_ASSERT(!omitted->inuse);
    reset_entities();
    G_SetSLKRows("UnitData", old);
    free_slk_rows(rows);
}

TEST(wc3_authored_death_time, a_timer_kill_starts_at_the_timer_moment) {
    reset_entities();
    setup_test_world();
    level.time = 1100;
    level.timer_at = 1010;
    edict_t *unit = authored_death_unit(authored_death_flyer.id, 0.0f, &authored_death_flyer);
    authored_death_kill(unit, &authored_death_long_clip);
    level.timer_at = 0;
    authored_death_ticks(2);
    T_ASSERT(unit->inuse);
    authored_death_ticks(1);
    T_ASSERT(!unit->inuse);
}

TEST(wc3_authored_death_time, custom_object_inherits_the_authored_time_and_can_override_it_with_zero) {
    static char const data[] =
        "ID;PWXL;N;E\nB;X3;Y3;D0\n"
        "C;X1;Y1;K\"unitID\"\nC;X2;K\"death\"\nC;X3;K\"deathType\"\n"
        "C;X1;Y2;K\"hgyr\"\nC;X2;K0.55\nC;X3;K0\n"
        "C;X1;Y3;K\"hgry\"\nC;X3;K0\nE\n";
    uint32_t const death_field = MAKEFOURCC('u','d','t','m');
    uint32_t const inherits = MAKEFOURCC('h','0','d','1');
    uint32_t const zero = MAKEFOURCC('h','0','d','2');
    uint32_t const absent = MAKEFOURCC('h','0','d','3');
    uint32_t const no_base = MAKEFOURCC('h','0','d','4');
    float zero_duration = 0.0f;
    unitModification_t mod = { .modID = death_field, .type = mod_real, .data = &zero_duration };
    unitData_t units[] = {
        { .originalUnitID = authored_death_flyer.id, .newUnitID = inherits },
        { .originalUnitID = authored_death_flyer.id, .newUnitID = zero,
          .numbeOfModifications = 1, .modifications = &mod },
        { .originalUnitID = MAKEFOURCC('h','g','r','y'), .newUnitID = absent },
        { .originalUnitID = MAKEFOURCC('h','n','o','n'), .newUnitID = no_base },
    };
    mapInfo_t overrides = { .num_userCreatedUnits = 4, .userCreatedUnits = units };
    reset_entities();
    setup_test_world();
    level.time = 1000;
    slkTestData_t *rows = parse_slk_string(data), *old = G_SetSLKRows("UnitData", rows);
    G_SetMapUnitOverrides(&overrides);
    edict_t *inherited = authored_death_unit(inherits, 0.0f, G_UnitData(inherits));
    edict_t *instant = authored_death_unit(zero, 100.0f, G_UnitData(zero));
    edict_t *omitted = authored_death_unit(absent, 200.0f, G_UnitData(absent));
    edict_t view = { .data.UnitData = G_UnitData(no_base) };
    T_FEQ(UnitMetaReal(inherited, death_field), 0.55f, 0.001f);
    T_FEQ(UnitMetaReal(instant, death_field), 0.0f, 0.001f);
    T_FEQ(UnitMetaReal(omitted, death_field), 0.0f, 0.001f);
    T_FEQ(UnitMetaReal(&view, death_field), 0.0f, 0.001f);
    authored_death_kill(inherited, &authored_death_short_clip);
    authored_death_kill(instant, &authored_death_long_clip);
    authored_death_kill(omitted, &authored_death_long_clip);
    authored_death_ticks(1);
    T_ASSERT(inherited->inuse && omitted->inuse && !instant->inuse);
    authored_death_ticks(5);
    T_ASSERT(!inherited->inuse && omitted->inuse);
    reset_entities();
    G_SetMapUnitOverrides(NULL);
    G_SetSLKRows("UnitData", old);
    free_slk_rows(rows);
}

TEST(wc3_authored_death_time, revival_interrupts_the_deadline_and_death_again_restarts_it) {
    reset_entities();
    setup_test_world();
    level.time = 1000;
    float const old_decay = game.constants.decayTime;
    game.constants.decayTime = 2.0f;
    edict_t *unit = authored_death_unit(authored_death_footman.id, 0.0f, &authored_death_footman);
    authored_death_kill(unit, &authored_death_short_clip);
    authored_death_ticks(2);
    T_STREQ(unit->currentmove->animation, "death");
    G_ReviveCorpse(unit, 1.0f);
    authored_death_ticks(5);
    T_ASSERT(unit->inuse && !M_IsDead(unit));
    authored_death_kill(unit, &authored_death_long_clip);
    authored_death_ticks(5);
    T_STREQ(unit->currentmove->animation, "death");
    authored_death_ticks(1);
    T_STREQ(unit->currentmove->animation, "decay flesh");
    T_FEQ(unit->wait, 2.0f - FRAMETIME / 1000.0f, 0.001f);
    game.constants.decayTime = old_decay;
}

TEST(wc3_authored_death_time, script_removal_cancels_the_deadline_before_slot_reuse) {
    static UnitData_t const long_death = { .id = MAKEFOURCC('h','g','y','r'), .death = 4.2f };
    reset_entities();
    setup_test_world();
    level.time = 1000;
    edict_t *dying = authored_death_unit(long_death.id, 0.0f, &long_death);
    uint32_t const slot = dying->s.number, serial = dying->serial;
    authored_death_kill(dying, &authored_death_long_clip);
    authored_death_ticks(1);
    G_DeferScriptUnitRemoval(dying);
    G_RunDeferredFrees();
    T_ASSERT(!dying->inuse);
    authored_death_ticks(11);
    edict_t *replacement = authored_death_unit(long_death.id, 0.0f, &long_death);
    T_EQ(replacement->s.number, slot);
    T_NE(replacement->serial, serial);
    authored_death_ticks(31);
    T_ASSERT(replacement->inuse && !M_IsDead(replacement));
}

TEST(wc3_authored_death_time, reload_in_death_keeps_the_original_deadline) {
    static char const data[] =
        "ID;PWXL;N;E\nB;X3;Y2;D0\n"
        "C;X1;Y1;K\"unitID\"\nC;X2;K\"death\"\nC;X3;K\"deathType\"\n"
        "C;X1;Y2;K\"hgyr\"\nC;X2;K0.55\nC;X3;K0\nE\n";
    reset_entities();
    setup_test_world();
    level.time = 1000;
    slkTestData_t *rows = parse_slk_string(data), *old = G_SetSLKRows("UnitData", rows);
    edict_t *unit = authored_death_unit(authored_death_flyer.id, 0.0f, G_UnitData(authored_death_flyer.id));
    uint32_t const slot = unit->s.number;
    authored_death_kill(unit, &authored_death_long_clip);
    authored_death_ticks(2);
    T_ASSERT(unit->inuse);
    cstring_t file = Test_TempPath("authored-death-time.sav");
    T_ASSERT(WriteGame(file));
    authored_death_ticks(8);
    T_ASSERT(ReadGame(file));
    unit = g_edicts + slot;
    T_ASSERT(unit->inuse && M_IsDead(unit));
    T_STREQ(unit->currentmove->animation, "death");
    authored_death_ticks(3);
    T_ASSERT(unit->inuse);
    authored_death_ticks(1);
    T_ASSERT(!unit->inuse);
    remove(file);
    reset_entities();
    G_SetSLKRows("UnitData", old);
    free_slk_rows(rows);
}

#endif
