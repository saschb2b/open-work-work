/*
 * t_computer_unit_walk_back.c -- a computer's new unit walks home again once when a script's order ends (#1006).
 * Measured in 1.29.2 on Plunder Isle with Player 2 a Human computer running the melee AI, Footmen made 1780 from its
 * home (p8 back and walkback probes, in the AI workers' notes): one moved 200 by a script at 1.2 s, while its walk
 * home was still its order at the AI's look at 1.102 s, issued 851974 and the walk's "move" on the home widget again
 * as the move ended, and a second move after that ended in nothing. A move at 1.0 s or 1.102 s, before the look, ended
 * in nothing; so did a move at 2.0 s after a stop at 1.0 s, while a stop at 1.2 s ended in nothing itself and its
 * move at 2.0 s in the walk. The engine never walked back.
 */
#ifdef BZ_TESTS
#include "test.h"
#include "../g_local.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
bool run_test_jass(cstring_t src);
void unit_stand(edict_t *self);

#define CWB_BOT 2 // player slot; the computer, Player(2) in JASS
#define CWB_MOVE_FRAMES 15 // frames; 1.5 s, past the 0.74 s a 270-speed Footman takes for the script's 200

static UnitAbilities_t const cwb_mine_abilities = { .abilList = "Agld" };

/* Player CWB_BOT is a computer running its AI with a Town Hall at (0, 0) and a Gold Mine at (512, 576), so its home is
 * (256, 288). A Footman is made 1780 from it at 1.0 s, a whole game second as in the probes, and the log forgets its
 * creation orders; it then holds each order id and, for a target order, where its target stood. */
static void cwb_begin(void) {
    edict_t *hall, *mine;
    reset_entities();
    setup_test_world();
    level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[CWB_BOT].playerType = kPlayerTypeComputer;
    game.clients[CWB_BOT].jass.controller = 1; /* MAP_CONTROL_COMPUTER */
    game.clients[CWB_BOT].ps.number = CWB_BOT;
    hall = alloc_test_unit(MAKEFOURCC('h','t','o','w'), 0, 0);
    hall->s.player = CWB_BOT; hall->svflags |= SVF_MONSTER; hall->stand = unit_stand;
    hall->script_unit_types |= 1u << WC3_UNIT_TYPE_TOWNHALL;
    mine = alloc_test_unit(MAKEFOURCC('n','g','o','l'), 512, 576);
    mine->s.player = PLAYER_NEUTRAL_PASSIVE; mine->data.UnitAbilities = &cwb_mine_abilities; mine->resources = 10000;
    T_ASSERT(run_test_jass(
        "globals\n"
        "  string log = \"\"\n"
        "  unit made = null\n"
        "endglobals\n"
        "function Record takes nothing returns nothing\n"
        "  local widget w = GetOrderTarget()\n"
        "  set log = log + I2S(GetIssuedOrderId())\n"
        "  if w != null then\n"
        "    set log = log + \":\" + I2S(R2I(GetWidgetX(w))) + \",\" + I2S(R2I(GetWidgetY(w)))\n"
        "  endif\n"
        "  set log = log + \" \"\n"
        "endfunction\n"
        "function Make takes nothing returns nothing\n"
        "  set made = CreateUnit(Player(2), 'hfoo', -1500., 0., 0.)\n"
        "endfunction\n"
        "function Away takes nothing returns nothing\n"
        "  call IssuePointOrder(made, \"move\", GetUnitX(made), GetUnitY(made) - 200.)\n"
        "endfunction\n"
        "function Halt takes nothing returns nothing\n"
        "  call IssueImmediateOrder(made, \"stop\")\n"
        "endfunction\n"
        "function Clear takes nothing returns nothing\n"
        "  set log = \"\"\n"
        "endfunction\n"
        "function Expect takes string want returns nothing\n"
        "  call BJassAssert(log == want, \"[\" + log + \"] wanted [\" + want + \"]\")\n"
        "  set log = \"\"\n"
        "endfunction\n"
        "function Moved takes nothing returns nothing\n"
        "  call Expect(\"851986 \")\n"
        "endfunction\n"
        "function Back takes nothing returns nothing\n"
        "  call Expect(\"851986 851974 851986:256,288 \")\n"
        "endfunction\n"
        "function Halted takes nothing returns nothing\n"
        "  call Expect(\"851972 \")\n"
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
    T_ASSERT(G_BotStart(&game.clients[CWB_BOT].ps, "test_idle.ai", BOT_MELEE));
    level.started = level.scriptsStarted = true;
}

static void cwb_end(void) {
    G_BotStop(CWB_BOT);
    game.clients[CWB_BOT].jass.controller = 0;
    reset_entities();
}

/* Runs a function of the test script, then the triggers it raised. */
static void cwb_call(cstring_t name) {
    G_RunEvents();
    jass_runevents(level.vm);
    jass_callbyname(level.vm, name, true);
    jass_runevents(level.vm);
    G_RunEvents();
    jass_runevents(level.vm);
    if (jass_rterror_pending(level.vm)) fprintf(stderr, "computer unit walk back: %s\n", jass_rterror_message(level.vm));
    T_ASSERT(!jass_rterror_pending(level.vm));
}

/* Runs the game on to `ms` after the Footman was made at 1.0 s. */
static void cwb_until(uint32_t ms) {
    while (level.time < 1000 + ms) {
        level.time += FRAMETIME;
        globals.RunFrame();
    }
}

static void cwb_make(void) {
    cwb_call("Make");
    cwb_call("Clear");
}

TEST(wc3_computer_unit_walk_back, a_move_after_the_ais_look_ends_in_the_walk_once) {
    cwb_begin();
    cwb_make();
    cwb_until(1200);
    cwb_call("Away");
    cwb_until(1200 + CWB_MOVE_FRAMES * FRAMETIME);
    cwb_call("Back");
    cwb_call("Away");
    cwb_until(1200 + 2 * CWB_MOVE_FRAMES * FRAMETIME);
    cwb_call("Moved");
    cwb_end();
}

TEST(wc3_computer_unit_walk_back, a_move_before_the_ais_look_ends_in_nothing) {
    cwb_begin();
    cwb_make();
    cwb_until(1000);
    cwb_call("Away");
    cwb_until(1000 + CWB_MOVE_FRAMES * FRAMETIME);
    cwb_call("Moved");
    cwb_end();
}

TEST(wc3_computer_unit_walk_back, a_stop_after_the_look_keeps_the_walk_for_the_next_move) {
    cwb_begin();
    cwb_make();
    cwb_until(1200);
    cwb_call("Halt");
    cwb_until(2000);
    cwb_call("Halted");
    cwb_call("Away");
    cwb_until(2000 + CWB_MOVE_FRAMES * FRAMETIME);
    cwb_call("Back");
    cwb_end();
}

TEST(wc3_computer_unit_walk_back, a_stop_before_the_look_drops_it) {
    cwb_begin();
    cwb_make();
    cwb_until(1000);
    cwb_call("Halt");
    cwb_until(2000);
    cwb_call("Halted");
    cwb_call("Away");
    cwb_until(2000 + CWB_MOVE_FRAMES * FRAMETIME);
    cwb_call("Moved");
    cwb_end();
}
#endif
