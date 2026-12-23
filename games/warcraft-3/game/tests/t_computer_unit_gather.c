/*
 * t_computer_unit_gather.c -- a computer's AI gathers its new units at its home with AImove (#1008). Measured in
 * 1.29.2 on Plunder Isle with Player 2 a Human computer, its home (256, 288) from its Town Hall (p8 take, back, guard
 * and range probes, in the AI workers' notes): at whole game seconds + 0.008 s each unit made since the AI started and
 * within 855 of the home got the point order AImove (851988) to it once, a Footman 858 away none; a script's stop at
 * creation did not keep it out. Arriving, the unit issued 851974 twice. A Peasant was never gathered, and while a unit
 * still on its way was out of range or hidden nobody was (#2139), unless RemoveGuardPosition had dropped it. The engine
 * never gathered.
 */
#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "../skills/s_skills.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
bool run_test_jass(cstring_t src);
void unit_stand(edict_t *self);

#define CUG_BOT 2 // player slot; the computer, Player(2) in JASS
#define CUG_SECONDS 50 // frames; 5 s, for a 270-speed Footman to cover the 855 to its home and stop

static UnitAbilities_t const cug_mine_abilities = { .abilList = "Agld" };

/* Player CUG_BOT is a computer running its AI with a Town Hall at (0, 0) and a Gold Mine at (512, 576), so its home is
 * (256, 288); a JASS log holds its units' orders, a point order with its point. Units are made half a second into a
 * game second, so the gathering waits for the next whole one as 1.29.2's did for a unit made at 0.5 s. */
static void cug_begin(void) {
    edict_t *hall, *mine;
    reset_entities();
    setup_test_world();
    level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[CUG_BOT].playerType = kPlayerTypeComputer;
    game.clients[CUG_BOT].jass.controller = 1; /* MAP_CONTROL_COMPUTER */
    game.clients[CUG_BOT].ps.number = CUG_BOT;
    hall = alloc_test_unit(MAKEFOURCC('h','t','o','w'), 0, 0);
    hall->s.player = CUG_BOT; hall->svflags |= SVF_MONSTER; hall->stand = unit_stand;
    hall->script_unit_types |= 1u << WC3_UNIT_TYPE_TOWNHALL;
    mine = alloc_test_unit(MAKEFOURCC('n','g','o','l'), 512, 576);
    mine->s.player = PLAYER_NEUTRAL_PASSIVE; mine->svflags |= SVF_MONSTER;
    mine->data.UnitAbilities = &cug_mine_abilities; mine->resources = 10000;
    T_ASSERT(run_test_jass(
        "globals\n"
        "  string log = \"\"\n"
        "  unit made = null\n"
        "  unit far = null\n"
        "endglobals\n"
        "function Record takes nothing returns nothing\n"
        "  set log = log + I2S(GetIssuedOrderId())\n"
        "  if GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER then\n"
        "    set log = log + \"@\" + I2S(R2I(GetOrderPointX())) + \",\" + I2S(R2I(GetOrderPointY()))\n"
        "  endif\n"
        "  set log = log + \" \"\n"
        "endfunction\n"
        "function Near takes nothing returns nothing\n"
        "  set made = CreateUnit(Player(2), 'hfoo', 256. - 855., 288., 0.)\n"
        "  call IssueImmediateOrder(made, \"stop\")\n"
        "endfunction\n"
        "function Beyond takes nothing returns nothing\n"
        "  set made = CreateUnit(Player(2), 'hfoo', 256. - 860., 288., 0.)\n"
        "  call IssueImmediateOrder(made, \"stop\")\n"
        "endfunction\n"
        "function Worker takes nothing returns nothing\n"
        "  set made = CreateUnit(Player(2), 'hpea', 256. - 600., 288., 0.)\n"
        "endfunction\n"
        "function Paused takes nothing returns nothing\n"
        "  set far = CreateUnit(Player(2), 'hfoo', -1500., -1000., 0.)\n"
        "  call PauseUnit(far, true)\n"
        "endfunction\n"
        "function Dropped takes nothing returns nothing\n"
        "  set far = CreateUnit(Player(2), 'hfoo', -1500., -1000., 0.)\n"
        "  call RemoveGuardPosition(far)\n"
        "  call PauseUnit(far, true)\n"
        "endfunction\n"
        "function Late takes nothing returns nothing\n"
        "  set far = CreateUnit(Player(2), 'hfoo', 256. - 1100., 400., 0.)\n"
        "  call IssueImmediateOrder(far, \"stop\")\n"
        "endfunction\n"
        "function Closer takes nothing returns nothing\n"
        "  call SetUnitPosition(far, 256. - 600., 400.)\n"
        "endfunction\n"
        "function Hidden takes nothing returns nothing\n"
        "  set far = CreateUnit(Player(2), 'hfoo', 256. - 600., 400., 0.)\n"
        "  call IssueImmediateOrder(far, \"stop\")\n"
        "  call ShowUnit(far, false)\n"
        "endfunction\n"
        "function Shown takes nothing returns nothing\n"
        "  call ShowUnit(far, true)\n"
        "endfunction\n"
        "function PausedNear takes nothing returns nothing\n"
        "  set far = CreateUnit(Player(2), 'hfoo', 256. - 600., 400., 0.)\n"
        "  call PauseUnit(far, true)\n"
        "endfunction\n"
        "function Expect takes string want returns nothing\n"
        "  call BJassAssert(log == want, \"[\" + log + \"] wanted [\" + want + \"]\")\n"
        "  set log = \"\"\n"
        "endfunction\n"
        "function Clear takes nothing returns nothing\n"
        "  set log = \"\"\n"
        "endfunction\n"
        "function Nothing takes nothing returns nothing\n"
        "  call Expect(\"\")\n"
        "endfunction\n"
        "function Gathered takes nothing returns nothing\n"
        "  call Expect(\"851988@256,288 \")\n"
        "endfunction\n"
        "function BothGathered takes nothing returns nothing\n"
        "  call Expect(\"851988@256,288 851988@256,288 \")\n"
        "endfunction\n"
        "function Arrived takes nothing returns nothing\n"
        "  call Expect(\"851974 851974 \")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local trigger t = CreateTrigger()\n"
        "  call TriggerRegisterPlayerUnitEvent(t, Player(2), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)\n"
        "  call TriggerRegisterPlayerUnitEvent(t, Player(2), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)\n"
        "  call TriggerRegisterPlayerUnitEvent(t, Player(2), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)\n"
        "  call TriggerAddAction(t, function Record)\n"
        "endfunction\n"));
    G_RunEvents();
    jass_runevents(level.vm);
    T_ASSERT(G_BotStart(&game.clients[CUG_BOT].ps, "test_idle.ai", BOT_MELEE));
    level.started = level.scriptsStarted = true;
    level.time = 1500;
}

static void cug_end(void) {
    G_BotStop(CUG_BOT);
    game.clients[CUG_BOT].jass.controller = 0;
    reset_entities();
}

/* Runs a function of the test script, then the triggers it raised. */
static void cug_call(cstring_t name) {
    G_RunEvents();
    jass_runevents(level.vm);
    jass_callbyname(level.vm, name, true);
    jass_runevents(level.vm);
    G_RunEvents();
    jass_runevents(level.vm);
}

/* Makes units through a function of the test script and forgets their orders so far: what comes as they are made
 * is t_computer_unit_walk.c's. */
static void cug_make(cstring_t name) {
    cug_call(name);
    cug_call("Clear");
}

/* The log must hold what the script's Nothing, Gathered or Arrived expects; the log starts over. */
static void cug_expect(cstring_t check) {
    cug_call(check);
    if (jass_rterror_pending(level.vm)) fprintf(stderr, "computer unit gather: %s\n", jass_rterror_message(level.vm));
    T_ASSERT(!jass_rterror_pending(level.vm));
}

static void cug_run(uint32_t frames) {
    FOR_LOOP(i, frames) {
        level.time += FRAMETIME;
        globals.RunFrame();
    }
}

TEST(wc3_computer_unit_gather, a_unit_within_range_is_gathered_on_the_next_second_and_arrives) {
    cug_begin();
    cug_make("Near");
    cug_run(4); /* to 1.9 s */
    cug_expect("Nothing");
    cug_run(1); /* 2.0 s */
    cug_expect("Gathered");
    cug_run(CUG_SECONDS);
    cug_expect("Arrived");
    cug_end();
}

TEST(wc3_computer_unit_gather, a_unit_beyond_range_and_a_worker_are_not_gathered) {
    cug_begin();
    cug_make("Beyond");
    cug_run(CUG_SECONDS);
    cug_expect("Nothing");
    cug_make("Worker");
    cug_run(CUG_SECONDS);
    cug_expect("Nothing");
    cug_end();
}

TEST(wc3_computer_unit_gather, a_paused_unit_on_its_way_holds_the_gathering_back) {
    cug_begin();
    cug_make("Paused");
    cug_make("Near");
    cug_run(CUG_SECONDS);
    cug_expect("Nothing");
    cug_end();
}

TEST(wc3_computer_unit_gather, a_paused_unit_without_its_guard_position_does_not) {
    cug_begin();
    cug_make("Dropped");
    cug_make("Near");
    cug_run(5);
    cug_expect("Gathered");
    cug_end();
}

/* #2139 (tools/parity/probes/ai-gather-held.j): the paused Footman above stands out of range, and that is what holds
 * the gathering back. A stopped one 1210 from the home did too, until it was put 600 away; a paused one 717 away did
 * not. */
TEST(wc3_computer_unit_gather, a_unit_out_of_range_holds_the_gathering_back_until_it_is_near) {
    cug_begin();
    cug_make("Late");
    cug_make("Near");
    cug_run(15); /* to 3.0 s */
    cug_expect("Nothing");
    cug_make("Closer");
    cug_run(10);
    cug_expect("BothGathered");
    cug_end();
}

TEST(wc3_computer_unit_gather, a_hidden_unit_holds_the_gathering_back_until_it_is_shown) {
    cug_begin();
    cug_make("Hidden");
    cug_make("Near");
    cug_run(15);
    cug_expect("Nothing");
    cug_make("Shown");
    cug_run(10);
    cug_expect("BothGathered");
    cug_end();
}

TEST(wc3_computer_unit_gather, a_paused_unit_near_the_home_does_not_hold_it_back) {
    cug_begin();
    cug_make("PausedNear");
    cug_make("Near");
    cug_run(5);
    cug_expect("Gathered");
    cug_end();
}
#endif
