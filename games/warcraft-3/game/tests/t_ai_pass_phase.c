/* #1230. Plunder Isle, Human computer, a script looping ClearHarvestAI, HarvestWood(0, 20) and Sleep(1.0): 1.29.2
 * ran the first pass inside StartMeleeAI (its smart orders logged before the map script's next line, "ai started"),
 * and the later passes at whole seconds after it (treeorder, workerwood probes). Ours ran the script's main a frame
 * after StartMeleeAI and dispatched its orders a frame after that: the passes landed 0.2 s late. A unit near the home
 * got AImove at whole seconds (5.008 s in 1.29.2, widgetreleaseb); ours reached its triggers a frame later (#1006). */
#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
bool run_test_jass(cstring_t src);
void unit_stand(edict_t *self);

#define APP_BOT 2 // player slot; the computer, Player(2) in JASS

static UnitAbilities_t const app_mine_abilities = { .abilList = "Agld" };
static UnitAbilities_t const app_peasant_abilities = { .abilList = "Ahar" };

/* An idle Peasant of the computer, made without any order of its own. */
static edict_t *app_peasant(float x, float y) {
    edict_t *unit = alloc_test_unit(MAKEFOURCC('h','p','e','a'), x, y);
    unit->s.player = APP_BOT; unit->svflags |= SVF_MONSTER; unit->stand = unit_stand;
    unit->data.UnitAbilities = &app_peasant_abilities;
    unit->script_unit_types |= 1u << WC3_UNIT_TYPE_PEON;
    unit->health.value = unit->health.max_value = 220;
    return unit;
}

/* Player APP_BOT is a computer slot with a Town Hall at (0, 0) and a Gold Mine at (512, 576); the map script logs each
 * target order its units issue with the milliseconds since Start, and the line after StartMeleeAI. */
static mapPlayer_t const *app_begin(void) {
    edict_t *hall, *mine;
    mapPlayer_t const *previous_seat = game.clients[APP_BOT].mapplayer;
    reset_entities();
    setup_test_world();
    level.time = 1000;
    mapPlayer_t *seat = &((mapInfo_t *)level.mapinfo)->players[APP_BOT];
    seat->playerType = kPlayerTypeComputer;
    game.clients[APP_BOT].mapplayer = seat;
    game.clients[APP_BOT].jass.controller = 1; /* MAP_CONTROL_COMPUTER */
    game.clients[APP_BOT].ps.number = APP_BOT;
    hall = alloc_test_unit(MAKEFOURCC('h','t','o','w'), 0, 0);
    hall->s.player = APP_BOT; hall->svflags |= SVF_MONSTER; hall->stand = unit_stand;
    hall->script_unit_types |= 1u << WC3_UNIT_TYPE_TOWNHALL;
    mine = alloc_test_unit(MAKEFOURCC('n','g','o','l'), 512, 576);
    mine->s.player = PLAYER_NEUTRAL_PASSIVE; mine->svflags |= SVF_MONSTER;
    mine->data.UnitAbilities = &app_mine_abilities; mine->resources = 10000;
    T_ASSERT(run_test_jass(
        "globals\n"
        "  string log = \"\"\n"
        "  string points = \"\"\n"
        "  timer clock = CreateTimer()\n"
        "endglobals\n"
        "function Record takes nothing returns nothing\n"
        "  set log = log + I2S(GetIssuedOrderId()) + \"@\" + I2S(R2I(TimerGetElapsed(clock) * 1000. + 0.5)) + \" \"\n"
        "endfunction\n"
        "function RecordPoint takes nothing returns nothing\n"
        "  set points = points + I2S(GetIssuedOrderId()) + \"@\" + I2S(R2I(TimerGetElapsed(clock) * 1000. + 0.5)) + \" \"\n"
        "endfunction\n"
        "function Footman takes nothing returns nothing\n"
        "  call CreateUnit(Player(2), 'hfoo', -200., 300., 0.)\n"
        "  set points = \"\"\n"
        "endfunction\n"
        "function Gathered takes nothing returns nothing\n"
        "  call BJassAssert(points == \"851988@1000 \", \"[\" + points + \"]\")\n"
        "endfunction\n"
        "function Start takes nothing returns nothing\n"
        "  call TimerStart(clock, 1000., false, null)\n"
        "  call StartMeleeAI(Player(2), \"test_harvest_loop.ai\")\n"
        "  set log = log + \"started \"\n"
        "endfunction\n"
        "function First takes nothing returns nothing\n"
        "  call BJassAssert(log == \"852018@0 started \", \"[\" + log + \"]\")\n"
        "  set log = \"\"\n"
        "endfunction\n"
        "function Second takes nothing returns nothing\n"
        "  call BJassAssert(log == \"852018@1000 \", \"[\" + log + \"]\")\n"
        "  set log = \"\"\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local trigger t = CreateTrigger()\n"
        "  call TriggerRegisterPlayerUnitEvent(t, Player(2), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)\n"
        "  call TriggerAddAction(t, function Record)\n"
        "  set t = CreateTrigger()\n"
        "  call TriggerRegisterPlayerUnitEvent(t, Player(2), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)\n"
        "  call TriggerAddAction(t, function RecordPoint)\n"
        "endfunction\n"));
    G_RunEvents();
    jass_runevents(level.vm);
    level.started = level.scriptsStarted = true;
    return previous_seat;
}

static void app_end(mapPlayer_t const *previous_seat) {
    G_BotStop(APP_BOT);
    game.clients[APP_BOT].jass.controller = 0;
    game.clients[APP_BOT].mapplayer = previous_seat;
    reset_entities();
}

static void app_call(cstring_t name) {
    jass_callbyname(level.vm, name, true);
    jass_runevents(level.vm);
    if (jass_rterror_pending(level.vm)) fprintf(stderr, "ai pass phase: %s\n", jass_rterror_message(level.vm));
    T_ASSERT(!jass_rterror_pending(level.vm));
}

static void app_frames(uint32_t count) {
    FOR_LOOP(i, count) {
        level.time += FRAMETIME;
        globals.RunFrame();
    }
}

TEST(wc3_ai_pass_phase, the_first_pass_runs_inside_start_melee_ai_and_the_next_a_second_later) {
    mapPlayer_t const *previous_seat = app_begin();
    app_peasant(-256, 256);
    app_call("Start");
    app_call("First");
    app_frames(5);
    app_peasant(-256, 320); /* idle until the next pass */
    app_frames(5);
    app_call("Second");
    app_end(previous_seat);
}

TEST(wc3_ai_pass_phase, aimove_reaches_its_triggers_in_the_whole_second_frame) {
    mapPlayer_t const *previous_seat = app_begin();
    app_call("Start");
    app_frames(5);
    app_call("Footman"); /* at 0.5 s */
    app_frames(15); /* to 2.0 s; gathered at 1.0 s, with no event pass of the test's own in between */
    app_call("Gathered");
    app_end(previous_seat);
}
#endif
