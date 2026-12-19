#ifdef BZ_TESTS
/* #3175: SetUnitRescuable and SetUnitRescueRange did nothing and nothing raised EVENT_PLAYER_UNIT_RESCUED. The numbers
 * are 1.29.2's (tools/parity/probes/rescue-events.j, rescue-range.j, rescue-marks.j; docs/games/warcraft-3/rescue.md). */
#include "../g_local.h"
#include "core/map_control.h"
#include "t_utils.h"

#define URS_REACH 415 // world units; the default range of 384 and a Footman's collision of 31

/* Player 11's Peon at 0 and Player 0's Footman out of reach. */
static char const urs_script[] =
    "globals\n"
    "  constant playerunitevent EVENT_PLAYER_UNIT_RESCUED = ConvertPlayerUnitEvent(19)\n"
    "  constant unitevent EVENT_UNIT_RESCUED = ConvertUnitEvent(63)\n"
    "  string urs_log = \"\"\n"
    "  unit urs_peon = null\n"
    "  unit urs_foot = null\n"
    "endglobals\n"
    "function urs_owner takes nothing returns nothing\n"
    "  call BJassAssert(GetTriggerUnit() == urs_peon, \"trigger unit\")\n"
    "  call BJassAssert(GetTriggerPlayer() == GetOwningPlayer(urs_peon), \"trigger player\")\n"
    "  call BJassAssert(GetUnitAbilityLevel(urs_peon, 'Arsc') == 1, \"marked while its event runs\")\n"
    "  set urs_log = urs_log + \"owner \" + UnitId2String(GetUnitTypeId(GetRescuer())) + \"|\"\n"
    "  call SetUnitRescuable(urs_peon, Player(0), true)\n"
    "endfunction\n"
    "function urs_unit takes nothing returns nothing\n"
    "  set urs_log = urs_log + \"unit \" + UnitId2String(GetUnitTypeId(GetRescuer())) + \"|\"\n"
    "endfunction\n"
    "function urs_filter takes nothing returns boolean\n"
    "  set urs_log = urs_log + \"asks \" + UnitId2String(GetUnitTypeId(GetFilterUnit())) + \"|\"\n"
    "  return false\n"
    "endfunction\n"
    "function urs_mark takes nothing returns nothing\n"
    "  call SetUnitRescuable(urs_peon, Player(0), true)\n"
    "endfunction\n"
    "function urs_mark_one takes nothing returns nothing\n"
    "  call SetUnitRescuable(urs_peon, Player(1), true)\n"
    "endfunction\n"
    "function urs_unmark takes nothing returns nothing\n"
    "  call SetUnitRescuable(urs_peon, Player(0), false)\n"
    "endfunction\n"
    "function urs_unmark_one takes nothing returns nothing\n"
    "  call SetUnitRescuable(urs_peon, Player(1), false)\n"
    "endfunction\n"
    "function urs_range_100 takes nothing returns nothing\n"
    "  call SetUnitRescueRange(urs_peon, 100.0)\n"
    "endfunction\n"
    "function urs_range_0 takes nothing returns nothing\n"
    "  call SetUnitRescueRange(urs_peon, 0.0)\n"
    "endfunction\n"
    "function urs_at_414 takes nothing returns nothing\n  call SetUnitX(urs_foot, 414.0)\nendfunction\n"
    "function urs_at_416 takes nothing returns nothing\n  call SetUnitX(urs_foot, 416.0)\nendfunction\n"
    "function urs_at_130 takes nothing returns nothing\n  call SetUnitX(urs_foot, 130.0)\nendfunction\n"
    "function urs_at_132 takes nothing returns nothing\n  call SetUnitX(urs_foot, 132.0)\nendfunction\n"
    "function urs_pause takes nothing returns nothing\n  call PauseUnit(urs_peon, true)\nendfunction\n"
    "function urs_resume takes nothing returns nothing\n  call PauseUnit(urs_peon, false)\nendfunction\n"
    "function urs_hide takes nothing returns nothing\n  call ShowUnit(urs_foot, false)\nendfunction\n"
    "function urs_show takes nothing returns nothing\n  call ShowUnit(urs_foot, true)\nendfunction\n"
    "function urs_kill takes nothing returns nothing\n  call KillUnit(urs_foot)\nendfunction\n"
    "function urs_give takes nothing returns nothing\n  call SetUnitOwner(urs_foot, Player(1), true)\nendfunction\n"
    "function urs_unfiltered takes nothing returns nothing\n"
    "  local trigger t = CreateTrigger()\n"
    "  call TriggerRegisterPlayerUnitEvent(t, Player(11), EVENT_PLAYER_UNIT_RESCUED, null)\n"
    "  call TriggerAddAction(t, function urs_owner)\n"
    "  set t = CreateTrigger()\n"
    "  call TriggerRegisterUnitEvent(t, urs_peon, EVENT_UNIT_RESCUED)\n"
    "  call TriggerAddAction(t, function urs_unit)\n"
    "endfunction\n"
    "function urs_hand_over takes nothing returns nothing\n"
    "  set urs_log = urs_log + \"p\" + I2S(GetPlayerId(GetTriggerPlayer())) + \"|\"\n"
    "  call SetUnitOwner(urs_peon, Player(0), true)\n"
    "endfunction\n"
    "function urs_both_owners takes nothing returns nothing\n"
    "  local trigger t = CreateTrigger()\n"
    "  call TriggerRegisterPlayerUnitEvent(t, Player(11), EVENT_PLAYER_UNIT_RESCUED, null)\n"
    "  call TriggerAddAction(t, function urs_hand_over)\n"
    "  set t = CreateTrigger()\n"
    "  call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_RESCUED, null)\n"
    "  call TriggerAddAction(t, function urs_hand_over)\n"
    "  set t = CreateTrigger()\n"
    "  call TriggerRegisterUnitEvent(t, urs_peon, EVENT_UNIT_RESCUED)\n"
    "  call TriggerAddAction(t, function urs_unit)\n"
    "endfunction\n"
    "function urs_filtered takes nothing returns nothing\n"
    "  local trigger t = CreateTrigger()\n"
    "  call TriggerRegisterPlayerUnitEvent(t, Player(11), EVENT_PLAYER_UNIT_RESCUED, Filter(function urs_filter))\n"
    "  call TriggerAddAction(t, function urs_owner)\n"
    "endfunction\n"
    "function urs_verify takes nothing returns nothing\n"
    "  call BJassAssert(urs_log == \"%s\", \"[\" + urs_log + \"] not [%s]\")\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    "  set urs_peon = CreateUnit(Player(11), 'opeo', 0.0, 0.0, 0.0)\n"
    "  set urs_foot = CreateUnit(Player(0), 'hfoo', 900.0, 0.0, 0.0)\n"
    "endfunction\n";

static edict_t *urs_find(uint32_t class_id) {
    FOR_LOOP(i, globals.num_edicts)
        if (g_edicts[i].inuse && g_edicts[i].class_id == class_id) return g_edicts + i;
    return NULL;
}

static void urs_call(cstring_t function) {
    jass_callbyname(level.vm, function, false);
    if (jass_rterror_pending(level.vm)) fprintf(stderr, "t_unit_rescue: %s: %s\n", function, jass_rterror_message(level.vm));
    T_ASSERT(!jass_rterror_pending(level.vm));
}

/* The server moves the clock between frames. */
static void urs_frames(uint32_t count) { FOR_LOOP(i, count) level.time += FRAMETIME, globals.RunFrame(); }

static void urs_begin(cstring_t want) {
    static char script[sizeof(urs_script) + 512];
    reset_entities();
    /* A test may run more than one script: the triggers of the one before went with its program. */
    G_FreeEventQueue(); memset(level.events.handlers, 0, sizeof(level.events.handlers));
    setup_test_world();
    level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    level.started = level.scriptsStarted = true;
    snprintf(script, sizeof(script), urs_script, want, want);
    T_ASSERT(run_test_jass(script));
    edict_t *peon = urs_find(MAKEFOURCC('o','p','e','o')), *foot = urs_find(MAKEFOURCC('h','f','o','o'));
    T_NOT_NULL(peon); T_NOT_NULL(foot);
    if (!peon || !foot) return;
    peon->collision = foot->collision = 31.0f;
    peon->think = foot->think = NULL;
}

/* Runs each step and `frames` after it (a look comes every five), and holds the log against `want`. */
static void urs_run(cstring_t want, uint32_t frames, cstring_t const *steps, uint32_t count) {
    urs_begin(want);
    FOR_LOOP(i, count) {
        urs_call(steps[i]);
        urs_frames(frames);
    }
    urs_call("urs_verify");
    reset_entities();
}

#define URS_RUN(WANT, FRAMES, ...) do { \
    static cstring_t const steps[] = { __VA_ARGS__ }; \
    urs_run(WANT, FRAMES, steps, sizeof(steps) / sizeof(steps[0])); \
} while (0)

#define URS_RESCUED "owner footman|unit footman|"

/* The owner's trigger and then the unit's, once, though the action marks the unit again. */
TEST(wc3_unit_rescue, a_marked_unit_is_rescued_once) {
    URS_RUN(URS_RESCUED, 7, "urs_unfiltered", "urs_mark", "urs_at_414", "urs_at_416", "urs_at_414");
}

TEST(wc3_unit_rescue, a_new_mark_after_it_counts_again) {
    URS_RUN(URS_RESCUED URS_RESCUED, 7, "urs_unfiltered", "urs_at_414", "urs_mark", "urs_mark");
}

TEST(wc3_unit_rescue, the_range_reaches_the_rescuers_edge) {
    T_EQ(URS_REACH, 384 + 31);
    URS_RUN("", 7, "urs_unfiltered", "urs_mark", "urs_at_416");
    URS_RUN("", 7, "urs_unfiltered", "urs_mark", "urs_range_100", "urs_at_132");
    URS_RUN(URS_RESCUED, 7, "urs_unfiltered", "urs_mark", "urs_range_100", "urs_at_132", "urs_at_130");
    URS_RUN("", 7, "urs_unfiltered", "urs_mark", "urs_range_0", "urs_at_130");
    /* Set before the mark, a range is lost. */
    URS_RUN(URS_RESCUED, 7, "urs_unfiltered", "urs_range_100", "urs_mark", "urs_at_414");
}

TEST(wc3_unit_rescue, only_the_first_mark_counts) {
    URS_RUN("", 7, "urs_unfiltered", "urs_mark_one", "urs_mark", "urs_at_130");
    URS_RUN(URS_RESCUED, 7, "urs_unfiltered", "urs_mark", "urs_mark_one", "urs_unmark_one", "urs_at_130");
    URS_RUN("", 7, "urs_unfiltered", "urs_mark", "urs_unmark", "urs_mark", "urs_at_130");
    URS_RUN("", 7, "urs_unfiltered", "urs_at_130");
}

TEST(wc3_unit_rescue, who_does_not_rescue) {
    URS_RUN(URS_RESCUED, 7, "urs_unfiltered", "urs_mark", "urs_hide", "urs_at_130", "urs_show");
    URS_RUN("", 7, "urs_unfiltered", "urs_mark", "urs_kill", "urs_at_130");
    URS_RUN("", 7, "urs_unfiltered", "urs_mark", "urs_give", "urs_at_130");
}

TEST(wc3_unit_rescue, a_paused_unit_waits) {
    URS_RUN("", 7, "urs_unfiltered", "urs_mark", "urs_pause", "urs_at_130", "urs_at_414");
    URS_RUN(URS_RESCUED, 7, "urs_unfiltered", "urs_mark", "urs_pause", "urs_at_130", "urs_resume");
}

/* Blizzard.j hands the unit over in its action; the new owner's own trigger does not run for it. */
TEST(wc3_unit_rescue, the_event_stays_the_old_owners) {
    URS_RUN("p11|unit footman|", 7, "urs_both_owners", "urs_at_130", "urs_mark");
}

TEST(wc3_unit_rescue, the_filter_is_asked_with_the_rescuer) { URS_RUN("asks footman|", 7, "urs_filtered", "urs_at_130", "urs_mark"); }

/* The first look comes 0.5 s after the mark, and a save in between keeps the mark and the moment. */
TEST(wc3_unit_rescue, half_a_second_after_the_mark_also_across_a_save) {
    cstring_t const filename = Test_TempPath("unit-rescue.bin");
    FOR_LOOP(saved, 2) {
        urs_begin("");
        urs_call("urs_at_130");
        urs_call("urs_mark");
        urs_frames(2);
        if (saved) {
            T_ASSERT(WriteGame(filename));
            G_FreeRescue(urs_find(MAKEFOURCC('o','p','e','o')));
            T_ASSERT(ReadGame(filename));
            remove(filename);
        }
        edict_t *peon = urs_find(MAKEFOURCC('o','p','e','o'));
        T_NOT_NULL(peon);
        if (!peon) continue;
        urs_frames(2);
        rescue_t const *rescue = G_GetRescue(peon);
        T_NOT_NULL(rescue);
        if (rescue) T_EQ(rescue->state, RESCUE_WAITING);
        urs_frames(1);
        if (rescue) T_EQ(rescue->state, RESCUE_DONE);
        urs_frames(1);
        T_NULL(G_GetRescue(peon));
        reset_entities();
    }
}

/* A flyer does not rescue. Of two Footmen the older one does, also from further away. */
TEST(wc3_unit_rescue, the_oldest_unit_on_the_ground_rescues) {
    urs_begin("");
    edict_t *peon = urs_find(MAKEFOURCC('o','p','e','o')), *foot = urs_find(MAKEFOURCC('h','f','o','o'));
    if (!peon || !foot) return;
    foot->s.origin2 = (vec2_t){ 300.0f, 0.0f };
    edict_t *near = alloc_test_unit(MAKEFOURCC('h','p','e','a'), 90.0f, 0.0f);
    near->svflags |= SVF_MONSTER, near->s.player = 0;
    FOR_LOOP(flies, 2) {
        foot->aiflags = flies ? foot->aiflags | AI_FLYING : foot->aiflags & ~AI_FLYING;
        G_SetUnitRescuable(peon, 0, true);
        uint32_t const mark = level.events.write;
        FOR_LOOP(i, 6) level.time += FRAMETIME, G_RunRescues();
        T_ASSERT(level.events.write == mark + 2);
        if (level.events.write == mark + 2) T_ASSERT(G_QueuedEvent(mark)->source == (flies ? near : foot));
        level.events.read = level.events.write;
        T_NULL(G_GetRescue(peon));
    }
    reset_entities();
}

/* A slot's units are marked as they are made, when it is rescuable and grants the alliance. */
TEST(wc3_unit_rescue, units_of_a_rescuable_slot) {
    uint32_t const grant = 1u << ALLIANCE_RESCUABLE;
    reset_entities();
    setup_test_world();
    memset(level.alliances, 0, sizeof(level.alliances));
    edict_t *unit = alloc_test_unit(MAKEFOURCC('o','p','e','o'), 0.0f, 0.0f);
    unit->s.player = 9;
    G_RescueUnitMade(unit);
    T_NULL(G_GetRescue(unit));
    level.alliances[9][2] = level.alliances[9][4] = grant;
    G_RescueUnitMade(unit);
    T_NULL(G_GetRescue(unit)); /* the alliance alone */
    gameClient_t *slot = G_GetPlayerClientByNumber(9);
    uint32_t const controller = slot->jass.controller;
    slot->jass.controller = MAP_CONTROL_RESCUABLE;
    G_RescueUnitMade(unit);
    rescue_t const *rescue = G_GetRescue(unit);
    T_NOT_NULL(rescue);
    if (rescue) T_EQ(rescue->player, 2);
    slot->jass.controller = controller;
    reset_entities();
}

/* A slot the map or its config() makes rescuable is at peace with everybody; a computer's is not. */
TEST(wc3_unit_rescue, a_rescuable_slot_is_passive) {
    mapPlayer_t *player = &((mapInfo_t *)level.mapinfo)->players[9];
    gameClient_t *slot = G_GetPlayerClientByNumber(9);
    uint32_t const type = player->playerType, controller = slot->jass.controller, passive = 1u << ALLIANCE_PASSIVE;
    player->playerType = kPlayerTypeRescuable;
    G_InitPlayerAlliances(level.mapinfo);
    T_EQ(level.alliances[9][0], passive);
    T_EQ(level.alliances[0][9], passive);
    player->playerType = kPlayerTypeComputer;
    slot->jass.controller = MAP_CONTROL_COMPUTER;
    G_InitPlayerAlliances(level.mapinfo);
    G_ConfiguredSlotAlliances();
    T_EQ(level.alliances[9][0], 0);
    slot->jass.controller = MAP_CONTROL_RESCUABLE;
    G_ConfiguredSlotAlliances();
    T_EQ(level.alliances[9][0], passive);
    T_EQ(level.alliances[0][9], passive);
    player->playerType = type, slot->jass.controller = controller;
    G_InitPlayerAlliances(level.mapinfo);
}
#endif
