/* #1256. 1.29.2 runs the order triggers of a unit CreateUnit makes before the native returns: on Plunder Isle a
 * computer's Priest logged healon, stop, 851974 and move, and a user's Priest healon, all before the script's next
 * line (createnow probe). The region-enter trigger for the same units ran on the next tick. Ours queued the orders
 * for the frame's pass, after the script had gone on. */
#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
bool run_test_jass(cstring_t src);
void unit_stand(edict_t *self);

#define CUON_BOT 2 // player slot; the computer, Player(2) in JASS

/* Player CUON_BOT is a computer slot without an AI script; its units' orders and the script's own lines share a log. */
static void cuon_begin(void) {
    reset_entities();
    setup_test_world();
    level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[CUON_BOT].playerType = kPlayerTypeComputer;
    game.clients[CUON_BOT].jass.controller = 1; /* MAP_CONTROL_COMPUTER */
    game.clients[CUON_BOT].ps.number = CUON_BOT;
    T_ASSERT(run_test_jass(
        "globals\n"
        "  string log = \"\"\n"
        "  unit made = null\n"
        "endglobals\n"
        "function Record takes nothing returns nothing\n"
        "  set log = log + I2S(GetIssuedOrderId()) + \" \"\n"
        "endfunction\n"
        "function Make takes nothing returns nothing\n"
        "  set made = CreateUnit(Player(2), 'hfoo', -768., 0., 0.)\n"
        "  set log = log + \"made \"\n"
        "endfunction\n"
        "function MakeAtLoc takes nothing returns nothing\n"
        "  set made = CreateUnitAtLoc(Player(2), 'hfoo', Location(-768., 256.), 0.)\n"
        "  set log = log + \"made \"\n"
        "endfunction\n"
        "function Check takes nothing returns nothing\n"
        "  call BJassAssert(log == \"851972 851974 made \", \"[\" + log + \"]\")\n"
        "  set log = \"\"\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local trigger t = CreateTrigger()\n"
        "  call TriggerRegisterPlayerUnitEvent(t, Player(2), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)\n"
        "  call TriggerAddAction(t, function Record)\n"
        "endfunction\n"));
    G_RunEvents();
    jass_runevents(level.vm);
}

/* Runs one script function to its end; the frame's event pass does not run in between. */
static void cuon_call(cstring_t name) {
    jass_callbyname(level.vm, name, true);
    jass_runevents(level.vm);
    if (jass_rterror_pending(level.vm)) fprintf(stderr, "create unit orders now: %s\n", jass_rterror_message(level.vm));
    T_ASSERT(!jass_rterror_pending(level.vm));
}

TEST(wc3_create_unit_orders_now, a_new_units_order_triggers_run_before_create_unit_returns) {
    cuon_begin();
    cuon_call("Make");
    cuon_call("Check");
    cuon_call("MakeAtLoc");
    cuon_call("Check");
    game.clients[CUON_BOT].jass.controller = 0;
    reset_entities();
}
#endif
