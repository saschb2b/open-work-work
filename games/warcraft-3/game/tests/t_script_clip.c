#ifdef BZ_TESTS

/* The clips a script gives its units (#3206). Retail 1.29.2 (tools/parity/probes/input-script-clips.j and -clips2 to
 * -clips6): SetUnitAnimation takes the script's words and the authored animation names alone, so a rooted Ancient, a
 * burrowed Crypt Fiend and a Peasant with lumber told to "stand" show their untagged stand. The clip stays: a looping one
 * goes on, a one-shot one holds its last frame, through stop, hold position and a pause. An order to walk and any change of
 * the unit's tags end it. QueueUnitAnimation and SetUnitAnimationByIndex did nothing in ours, every clip had the added
 * tags, and the unit's own stand was back at the clip's end. */

#include "t_utils.h"
#include "../units/script_clip.h"

#define SCLIP_LEN 500u    // milliseconds; every clip of the test's model
#define SCLIP_LONG 13u    // ticks; two ends of a clip and a part of the third
#define SCLIP_HELD 499u   // milliseconds into a one-shot clip; its last frame, held
#define SCLIP_SPEED 270.0f // world units per second; a Footman's

static testSeq_t const sclip_seqs[] = {
    { "Stand", 0, 500 },
    { "Stand Alternate", 1000, 1500 },
    { "Stand Second", 2000, 2500 },
    { "Walk", 3000, 3500 },
    { "Attack", 4000, 4500, true },
    { "Stand Upgrade First", 5000, 5500 },
    { "Death", 6000, 6500, true },
    { "Walk Alternate", 7000, 7500 },
    { "Birth", 8000, 8500, true },
    { "Stand Upgrade Third", 9000, 9500 },
};
enum {
    SCLIP_STAND, SCLIP_ALT, SCLIP_SECOND, SCLIP_WALK, SCLIP_ATTACK, SCLIP_UPGRADE, SCLIP_DEATH, SCLIP_WALK_ALT, SCLIP_BIRTH,
    SCLIP_THIRD, SCLIP_COUNT
};

/* Player 0's only unit, standing: `tags` are its type's animation names, `speed` 0 a unit that cannot walk. */
static edict_t *sclip_unit(cstring_t tags, float speed) {
    static UnitProfile_t profile;
    static UnitBalance_t balance;
    edict_t *unit;
    reset_entities();
    setup_test_world();
    level.time = 1000;
    unit = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 512, 512);
    profile = (UnitProfile_t){ .animProps = tags };
    balance = (UnitBalance_t){ .speed = speed, .buildTime = 60 };
    unit->data.UnitProfile = &profile; unit->data.UnitBalance = &balance;
    unit->svflags |= SVF_MONSTER; unit->s.player = 0; unit->targtype = TARG_GROUND; unit->animation_speed = 1;
    unit->health.value = unit->health.max_value = 420;
    unit->unitinfo.MoveSpeed = speed;
    unit->stand = unit_stand; unit->die = unit_die; unit->think = monster_think; unit->movetype = MOVETYPE_STEP;
    unit->s.model = test_register_model("script_clip", sclip_seqs, SCLIP_COUNT);
    G_ResetUnitAnimationProperties(unit);
    unit_stand(unit);
    return unit;
}

/* Runs `calls` in a map's script, with the unit in `u`. */
static void sclip_script(cstring_t calls) {
    char script[1024];
    snprintf(script, sizeof(script), "function main takes nothing returns nothing\n local group g = CreateGroup()\n"
             " local unit u\n call GroupEnumUnitsOfPlayer(g, Player(0), null)\n set u = FirstOfGroup(g)\n"
             " call DestroyGroup(g)\n%s\nendfunction\n", calls);
    T_ASSERT(run_test_jass(script));
}

static void sclip_run(uint32_t ticks) {
    FOR_LOOP(i, ticks) level.time += FRAMETIME, level.framenum++, G_RunEntities();
}

/* The clip on the unit, by its frame too: that is what a client draws. */
static void sclip_shows(edict_t const *unit, uint32_t clip) {
    T_STREQ(unit->animation ? unit->animation->name : "none", sclip_seqs[clip].name);
    T_ASSERT(unit->s.frame >= sclip_seqs[clip].start && unit->s.frame < sclip_seqs[clip].end);
}

TEST(wc3_script_clip, takes_the_authored_names_and_no_added_ones) {
    static struct { cstring_t authored, added, call; uint32_t before, after; } const rows[] = {
        { "", "alternate", "call SetUnitAnimation(u, \"stand\")", SCLIP_ALT, SCLIP_STAND },
        { "", "alternate", "call SetUnitAnimationWithRarity(u, \"stand\", ConvertRarityControl(0))", SCLIP_ALT, SCLIP_STAND },
        { "", "", "call SetUnitAnimation(u, \"stand alternate\")", SCLIP_STAND, SCLIP_ALT },
        { "upgrade,first", "", "call SetUnitAnimation(u, \"stand\")", SCLIP_UPGRADE, SCLIP_UPGRADE },
        { "upgrade,first", "", "call SetUnitAnimation(u, \"stand upgrade third\")", SCLIP_UPGRADE, SCLIP_THIRD },
        { "alternateex", "", "call SetUnitAnimation(u, \"stand\")", SCLIP_STAND, SCLIP_STAND }, /* no such clip: #3221 */
        { "", "upgrade first", "call SetUnitAnimation(u, \"stand\")", SCLIP_UPGRADE, SCLIP_STAND },
    };
    FOR_LOOP(i, sizeof(rows) / sizeof(*rows)) {
        edict_t *unit = sclip_unit(rows[i].authored, SCLIP_SPEED);
        G_AddUnitAnimationProperties(unit, rows[i].added, true);
        sclip_run(1);
        sclip_shows(unit, rows[i].before);
        sclip_script(rows[i].call);
        FOR_LOOP(tick, SCLIP_LONG) sclip_shows(unit, rows[i].after), sclip_run(1);
    }
    reset_entities();
}

TEST(wc3_script_clip, a_name_or_an_index_the_unit_does_not_take_changes_nothing) {
    static struct { cstring_t call; float speed; uint32_t shows; } const rows[] = {
        { "call SetUnitAnimation(u, \"\")", SCLIP_SPEED, SCLIP_SECOND },
        { "call SetUnitAnimation(u, null)", SCLIP_SPEED, SCLIP_SECOND },
        { "call SetUnitAnimation(u, \"dance\")", SCLIP_SPEED, SCLIP_SECOND },
        { "call SetUnitAnimation(u, \"#4\")", SCLIP_SPEED, SCLIP_SECOND },
        { "call SetUnitAnimation(u, \"walk\")", SCLIP_SPEED, SCLIP_SECOND }, /* it walks by itself */
        { "call SetUnitAnimation(u, \"walk\")", 0, SCLIP_WALK },
        { "call SetUnitAnimationByIndex(u, 99)", SCLIP_SPEED, SCLIP_SECOND },
        { "call SetUnitAnimationByIndex(u, -1)", SCLIP_SPEED, SCLIP_SECOND },
        { "call SetUnitAnimationByIndex(u, 3)", SCLIP_SPEED, SCLIP_WALK },
        { "call SetUnitAnimationByIndex(u, 1)", SCLIP_SPEED, SCLIP_ALT },
    };
    FOR_LOOP(i, sizeof(rows) / sizeof(*rows)) {
        edict_t *unit = sclip_unit("", rows[i].speed);
        sclip_script("call SetUnitAnimation(u, \"stand second\")");
        sclip_script(rows[i].call);
        FOR_LOOP(tick, SCLIP_LONG) sclip_shows(unit, rows[i].shows), sclip_run(1);
    }
    reset_entities();
}

TEST(wc3_script_clip, a_one_shot_clip_holds_its_last_frame_and_queued_ones_follow_in_turn) {
    edict_t *unit = sclip_unit("", SCLIP_SPEED);
    sclip_script("call SetUnitAnimation(u, \"attack\")");
    T_EQ(unit->s.frame, 4000);
    sclip_run(SCLIP_LONG);
    T_EQ(unit->s.frame, 4000 + SCLIP_HELD);
    sclip_script("call QueueUnitAnimation(u, \"death\")\n call QueueUnitAnimation(u, \"walk\")\n"
                 " call QueueUnitAnimation(u, \"dance\")\n call QueueUnitAnimation(u, \"stand second\")");
    T_EQ(unit->s.frame, 4000 + SCLIP_HELD);
    sclip_run(1);
    T_EQ(unit->s.frame, 6000);
    sclip_run(SCLIP_LEN / FRAMETIME);
    sclip_shows(unit, SCLIP_SECOND);
    sclip_run(SCLIP_LONG);
    sclip_shows(unit, SCLIP_SECOND);
    /* A new clip drops the queue; one queued behind the unit's own stand starts at its end. */
    sclip_script("call SetUnitAnimation(u, \"attack\")\n call QueueUnitAnimation(u, \"death\")\n call SetUnitAnimation(u, \"stand\")");
    sclip_run(SCLIP_LONG);
    sclip_shows(unit, SCLIP_STAND);
    unit = sclip_unit("", SCLIP_SPEED);
    sclip_script("call QueueUnitAnimation(u, \"attack\")");
    sclip_shows(unit, SCLIP_STAND);
    sclip_run(SCLIP_LEN / FRAMETIME);
    T_EQ(unit->s.frame, 4000);
    reset_entities();
}

TEST(wc3_script_clip, a_change_of_tags_shows_the_units_own_state_again) {
    static struct { cstring_t call; uint32_t shows; } const rows[] = {
        { "call AddUnitAnimationProperties(u, \"alternate\", true)", SCLIP_ALT },
        { "call AddUnitAnimationProperties(u, \"alternate\", false)", SCLIP_STAND }, /* which it does not have */
        { "call AddUnitAnimationProperties(u, \"upgrade first\", true)", SCLIP_UPGRADE },
        { "call AddUnitAnimationProperties(u, \"upgrade,first\", true)", SCLIP_SECOND }, /* no name of a tag */
    };
    FOR_LOOP(i, sizeof(rows) / sizeof(*rows)) {
        edict_t *unit = sclip_unit("", SCLIP_SPEED);
        sclip_script("call SetUnitAnimation(u, \"stand second\")");
        sclip_script(rows[i].call);
        sclip_run(SCLIP_LONG);
        sclip_shows(unit, rows[i].shows);
    }
    reset_entities();
}

TEST(wc3_script_clip, stop_and_hold_position_keep_the_clip_and_a_walk_ends_it) {
    edict_t *unit = sclip_unit("", SCLIP_SPEED);
    G_AddUnitAnimationProperties(unit, "alternate", true);
    sclip_script("call SetUnitAnimation(u, \"stand second\")\n call IssueImmediateOrder(u, \"stop\")");
    sclip_run(SCLIP_LONG);
    sclip_shows(unit, SCLIP_SECOND);
    sclip_script("call IssueImmediateOrder(u, \"holdposition\")");
    sclip_run(SCLIP_LONG);
    sclip_shows(unit, SCLIP_SECOND);
    sclip_script("call IssuePointOrder(u, \"move\", 900, 512)");
    sclip_run(3);
    sclip_shows(unit, SCLIP_WALK_ALT);
    sclip_script("call SetUnitAnimation(u, \"attack\")\n call SetUnitAnimationByIndex(u, 2)"); /* a walker takes none */
    sclip_shows(unit, SCLIP_WALK_ALT);
    sclip_run(40);
    sclip_shows(unit, SCLIP_ALT);
    reset_entities();
}

TEST(wc3_script_clip, a_paused_or_stunned_unit_stands_and_goes_on_moving_in_place) {
    edict_t *unit = sclip_unit("", SCLIP_SPEED);
    uint32_t frame;
    sclip_script("call PauseUnit(u, true)");
    sclip_run(1), frame = unit->s.frame, sclip_run(1);
    T_ASSERT(unit->s.frame != frame);
    sclip_run(SCLIP_LONG);
    sclip_shows(unit, SCLIP_STAND);
    sclip_script("call SetUnitAnimation(u, \"attack\")");
    sclip_run(SCLIP_LONG);
    T_EQ(unit->s.frame, 4000 + SCLIP_HELD);

    unit = sclip_unit("", SCLIP_SPEED);
    sclip_script("call IssuePointOrder(u, \"move\", 900, 512)");
    sclip_run(3);
    sclip_shows(unit, SCLIP_WALK);
    sclip_script("call PauseUnit(u, true)");
    sclip_run(1);
    sclip_shows(unit, SCLIP_STAND);
    frame = unit->s.frame, sclip_run(1);
    T_ASSERT(unit->s.frame != frame);
    sclip_script("call SetUnitAnimation(u, \"attack\")");
    sclip_run(SCLIP_LONG);
    T_EQ(unit->s.frame, 4000 + SCLIP_HELD);
    sclip_script("call PauseUnit(u, false)");
    sclip_run(2);
    sclip_shows(unit, SCLIP_WALK);

    unit = sclip_unit("", SCLIP_SPEED);
    unit->unit_state->statuses[0] = (heroabilitystatus_t){ .code = MAKEFOURCC('B','S','T','N'), .level = 1,
        .state_mask = WC3_STATUS_STATE_STUNNED, .timestamp = level.time + 60000 };
    T_ASSERT(unit_hasstatusstate(unit, WC3_STATUS_STATE_STUNNED));
    sclip_run(1), frame = unit->s.frame, sclip_run(1);
    T_ASSERT(unit->s.frame != frame);
    reset_entities();
}

TEST(wc3_script_clip, a_building_under_construction_shows_the_clip_instead_of_its_site) {
    edict_t *unit = sclip_unit("", 0);
    construction_t *site = G_AddConstruction(unit);
    site->duration_ms = 60000; site->progress = 30000;
    unit->aiflags |= AI_HOLD_FRAME;
    M_MoveFrame(unit);
    T_EQ(unit->s.frame, 8250); /* half of Birth, as half of the work is done */
    sclip_script("call SetUnitAnimation(u, \"stand second\")");
    FOR_LOOP(i, SCLIP_LONG) M_MoveFrame(unit), G_UpdateConstructionAnimation(unit), sclip_shows(unit, SCLIP_SECOND);
    reset_entities();
}

TEST(wc3_script_clip, a_save_keeps_the_clip_and_its_queue) {
    cstring_t const file = Test_TempPath("script-clip.bin");
    static struct { cstring_t call; uint32_t shows; } const rows[] = {
        { "call SetUnitAnimation(u, \"stand\")", SCLIP_STAND },
        { "call SetUnitAnimationByIndex(u, 2)", SCLIP_SECOND },
    };
    FOR_LOOP(i, sizeof(rows) / sizeof(*rows)) {
        edict_t *unit = sclip_unit("", SCLIP_SPEED);
        long const index = unit - g_edicts;
        G_AddUnitAnimationProperties(unit, "alternate", true);
        sclip_script(rows[i].call);
        sclip_script("call QueueUnitAnimation(u, \"attack\")");
        T_ASSERT(WriteGame(file));
        unit->animation = NULL;
        unit->queued_animation = unit->animation_request = "";
        G_SetUnitFlag(unit, UNIT_FLAG_SCRIPT_CLIP, false);
        T_ASSERT(ReadGame(file));
        unit = g_edicts + index;
        T_ASSERT(G_UnitHasFlag(unit, UNIT_FLAG_SCRIPT_CLIP));
        sclip_shows(unit, rows[i].shows);
        T_STREQ(unit->queued_animation, "attack");
    }
    remove(file);
    reset_entities();
}

#endif
