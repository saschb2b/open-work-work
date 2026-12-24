#ifdef BZ_TESTS
/* #3218: 1.29.2 holds a script's order to a stunned unit: it answers true (smart at a point false, as always), raises
 * no event, the unit reads 851973, and the order is issued with its event once the stun is over. A paused unit refuses
 * every order but "stop", which waits for the unpause; without one the order it had goes on there and its event comes
 * again (tools/parity/probes/held-orders.j). Ours took or lost the stunned unit's orders at once and the paused unit's
 * too. A stun has an event as well, 851973, and the order that goes on after it its event again (#3368, stun-events.j,
 * t_stun_orders.c). Each order event appends o, p or t and its id. See docs/games/warcraft-3/held-orders.md. */
#include "t_utils.h"

#define HO_STUN 1.0f // seconds; long enough for the script's checks inside it, short enough for a few frames

static cstring_t const ho_script =
    "globals\n"
    "  unit u = null\n"
    "  unit foe = null\n"
    "  string seen = \"\"\n"
    "  integer stuns = 0\n"
    "endglobals\n"
    "function ho_order takes nothing returns nothing\n"
    "  local eventid e = GetTriggerEventId()\n"
    "  local string s = \"o\"\n"
    "  if GetTriggerUnit() != u then\n"
    "    return\n"
    "  endif\n"
    /* a stun's and a pause's own: the unit has that order already */
    "  if GetIssuedOrderId() == 851973 then\n"
    "    call BJassAssert(GetUnitCurrentOrder(u) == 851973, \"reads 851973 in its event\")\n"
    "    set stuns = stuns + 1\n"
    "    return\n"
    "  endif\n"
    "  if e == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER then\n"
    "    set s = \"p\"\n"
    "  elseif e == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER then\n"
    "    set s = \"t\"\n"
    "  endif\n"
    /* an order that comes after a stun or a pause reads itself, "undefend" too (stun-events.j, scene 9, #3368) */
    "  if GetUnitCurrentOrder(u) == 851973 then\n"
    "    set s = \"held \" + s\n"
    "  endif\n"
    "  set seen = seen + s + I2S(GetIssuedOrderId()) + \" \"\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    "  local trigger t = CreateTrigger()\n"
    "  call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)\n"
    "  call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)\n"
    "  call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)\n"
    "  call TriggerAddAction(t, function ho_order)\n"
    "endfunction\n"
    "function ho_make takes nothing returns nothing\n"
    "  set u = CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 0.0)\n"
    "  set foe = CreateUnit(Player(1), 'hfoo', 300.0, 0.0, 180.0)\n"
    "  call PauseUnit(foe, true)\n"
    "  call SetUnitInvulnerable(foe, false)\n"
    "  set seen = \"\"\n"
    "endfunction\n"
    "function ho_check takes string expected returns nothing\n"
    "  call BJassAssert(seen == expected, \"seen \" + seen)\n"
    "endfunction\n"
    "function ho_reads takes integer order returns nothing\n"
    "  call BJassAssert(GetUnitCurrentOrder(u) == order, \"reads \" + I2S(GetUnitCurrentOrder(u)))\n"
    "endfunction\n"
    "function ho_stunned_move takes nothing returns nothing\n"
    "  call BJassAssert(IssuePointOrder(u, \"move\", 400.0, 0.0), \"move taken\")\n"
    "  call ho_check(\"\")\n"
    "  call ho_reads(851973)\n"
    "endfunction\n"
    "function ho_after_move takes nothing returns nothing\n"
    "  call ho_check(\"p851986 \")\n"
    "  call ho_reads(851986)\n"
    "endfunction\n"
    "function ho_stunned_hold takes nothing returns nothing\n"
    "  call BJassAssert(IssueImmediateOrder(u, \"holdposition\"), \"holdposition taken\")\n"
    "  call ho_check(\"\")\n"
    "  call ho_reads(851973)\n"
    "endfunction\n"
    "function ho_after_hold takes nothing returns nothing\n"
    "  call ho_check(\"o851993 \")\n"
    "  call ho_reads(0)\n" /* 1.29.2's Paladin read 0 after it too */
    "endfunction\n"
    "function ho_stunned_follow takes nothing returns nothing\n"
    "  call BJassAssert(IssueTargetOrder(u, \"move\", foe), \"move at a unit taken\")\n"
    "  call ho_check(\"\")\n"
    "  call ho_reads(851973)\n"
    "endfunction\n"
    "function ho_after_follow takes nothing returns nothing\n"
    "  call ho_check(\"t851986 \")\n"
    "  call ho_reads(851986)\n"
    "endfunction\n"
    "function ho_stunned_smart takes nothing returns nothing\n"
    "  call BJassAssert(not IssuePointOrder(u, \"smart\", 400.0, 0.0), \"smart at a point answers false\")\n"
    "  call ho_check(\"\")\n"
    "endfunction\n"
    "function ho_after_smart takes nothing returns nothing\n"
    "  call ho_check(\"p851971 \")\n"
    "  call ho_reads(851971)\n"
    "endfunction\n"
    "function ho_stunned_twice takes nothing returns nothing\n"
    "  call BJassAssert(IssueImmediateOrder(u, \"holdposition\"), \"holdposition taken\")\n"
    "  call BJassAssert(IssuePointOrder(u, \"move\", 400.0, 0.0), \"move taken\")\n"
    "endfunction\n"
    "function ho_stunned_idle takes nothing returns nothing\n"
    "  call ho_reads(851973)\n"
    "endfunction\n"
    "function ho_after_idle takes nothing returns nothing\n"
    "  call ho_check(\"\")\n"
    "  call ho_reads(0)\n"
    "endfunction\n"
    "function ho_walk takes nothing returns nothing\n"
    "  call BJassAssert(IssuePointOrder(u, \"move\", 400.0, 0.0), \"walks\")\n"
    "  set seen = \"\"\n"
    "endfunction\n"
    "function ho_told takes nothing returns nothing\n"
    "  call BJassAssert(stuns == 1, \"stuns \" + I2S(stuns))\n"
    "  call ho_check(\"\")\n"
    "  call ho_reads(851973)\n"
    "endfunction\n"
    /* Lost Temple's Footman has Defend: its "undefend" comes at the pause and the unpause (#3199) */
    "function ho_walk_paused takes nothing returns nothing\n"
    "  call BJassAssert(GetUnitAbilityLevel(u, 'Adef') == 1, \"defends\")\n"
    "  call BJassAssert(IssuePointOrder(u, \"move\", -400.0, 0.0), \"walks\")\n"
    "  call PauseUnit(u, true)\n"
    "  set seen = \"\"\n"
    "endfunction\n"
    "function ho_paused_refuses takes nothing returns nothing\n"
    "  call ho_walk_paused()\n"
    "  call BJassAssert(not IssuePointOrder(u, \"move\", 400.0, 0.0), \"move refused\")\n"
    "  call BJassAssert(not IssueImmediateOrder(u, \"holdposition\"), \"holdposition refused\")\n"
    "  call BJassAssert(not IssueTargetOrder(u, \"attack\", foe), \"attack refused\")\n"
    "  call ho_check(\"\")\n"
    "  call PauseUnit(u, false)\n"
    "  call ho_check(\"\")\n"
    "endfunction\n"
    "function ho_paused_stop takes nothing returns nothing\n"
    "  call ho_walk_paused()\n"
    "  call BJassAssert(IssueImmediateOrder(u, \"stop\"), \"stop taken\")\n"
    "  call ho_check(\"\")\n"
    "  call PauseUnit(u, false)\n"
    "  call ho_check(\"\")\n"
    "endfunction\n"
    "function ho_after_stop takes nothing returns nothing\n"
    "  call ho_check(\"o851972 \")\n" /* no "undefend": 1.29.2's held stop took its place */
    "  call ho_reads(0)\n"
    "endfunction\n"
    "function ho_after_walk takes nothing returns nothing\n"
    "  call ho_check(\"o852056 p851986 \")\n"
    "  call ho_reads(851986)\n"
    "endfunction\n"
    "function ho_paused_follow takes nothing returns nothing\n"
    "  call BJassAssert(IssueTargetOrder(u, \"move\", foe), \"follows\")\n"
    "  call PauseUnit(u, true)\n"
    "  set seen = \"\"\n"
    "  call PauseUnit(u, false)\n"
    "endfunction\n"
    "function ho_after_paused_follow takes nothing returns nothing\n"
    "  call ho_check(\"o852056 t851986 \")\n"
    "  call ho_reads(851986)\n"
    "endfunction\n";

static void ho_call(cstring_t function) {
    jass_callbyname(level.vm, function, false);
    T_STREQ(jass_rterror_pending(level.vm) ? jass_rterror_message(level.vm) : "", "");
}

static void ho_frames(uint32_t count) {
    FOR_LOOP(i, count) level.time += FRAMETIME, globals.RunFrame();
}

/* The script's unit: Player 0's Footman. */
static edict_t *ho_unit(void) {
    FOR_LOOP(i, globals.num_edicts) {
        edict_t *ent = g_edicts + i;
        if (ent->inuse && ent->class_id == MAKEFOURCC('h','f','o','o') && ent->s.player == 0) return ent;
    }
    return NULL;
}

void free_slk_rows(slkTestData_t *rows);

static slkTestData_t *ho_rows, *ho_old; /* Defend's AbilityData row, and the one it replaced */

static void ho_begin(void) {
    reset_entities();
    setup_test_world();
    FOR_LOOP(i, 2) {
        g_edicts[i].client = &game.clients[i];
        game.clients[i].ps.number = (uint32_t)i;
    }
    currentplayer = NULL;
    ho_rows = parse_slk_string("ID;PWXL;N;E\nB;X3;Y2;D0\nC;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\n"
                               "C;X1;Y2;K\"Adef\"\nC;X2;K\"Adef\"\nC;X3;K1\nE\n");
    ho_old = G_SetSLKRows("AbilityData", ho_rows);
    T_ASSERT(G_TestPushAbilityConfig("[Adef]\nOrder=defend\nUnorder=undefend\n"));
    level.started = level.scriptsStarted = true;
    T_ASSERT(run_test_jass(ho_script));
    ho_call("ho_make");
}

static void ho_end(void) {
    G_TestPopAbilityConfig();
    G_SetSLKRows("AbilityData", ho_old);
    free_slk_rows(ho_rows);
    reset_entities();
}

/* Stuns the unit for HO_STUN with a buff that stuns; false when there is none to stun. */
static bool ho_stun(cstring_t buff) {
    edict_t *unit = ho_unit();
    T_NOT_NULL(unit);
    if (!unit) return false;
    T_NOT_NULL(unit_applystatus(unit, &(status_application_t){ .buff = buff, .level = 1, .duration = HO_STUN }));
    T_ASSERT(unit_hasstatusstate(unit, WC3_STATUS_STATE_STUNNED));
    return true;
}

/* A stunned unit's case: `act` gives the order inside the stun, `after` checks once it is over. */
static void ho_under(cstring_t buff, cstring_t act, cstring_t after) {
    ho_begin();
    if (ho_stun(buff)) {
        ho_call(act);
        ho_frames(2);
        ho_call("ho_stunned_idle");
        ho_frames((uint32_t)(HO_STUN * 1000.0f / FRAMETIME));
        T_ASSERT(!unit_hasstatusstate(ho_unit(), WC3_STATUS_STATE_STUNNED));
        ho_call(after);
    }
    ho_end();
}

static void ho_stunned(cstring_t act, cstring_t after) {
    ho_under("Bstu", act, after);
}

TEST(wc3_held_orders, a_stunned_unit_takes_a_move_and_walks_when_the_stun_is_over) {
    ho_stunned("ho_stunned_move", "ho_after_move");
}

/* #3179: 1.29.2's Footman read 851973 under Sleep, Cyclone and Aerial Shackles too, and walked to the point it was told
 * meanwhile when they were over (hold-keeps-order.j, net-on-errands.j). Ours read 0 in a Cyclone and in Shackles, and
 * refused the move. */
TEST(wc3_held_orders, a_sleeping_unit_takes_a_move_and_walks_when_it_wakes) {
    ho_under("BUsl", "ho_stunned_move", "ho_after_move");
}

TEST(wc3_held_orders, a_cycloned_unit_takes_a_move_and_walks_when_it_is_down) {
    ho_under("Bcyc", "ho_stunned_move", "ho_after_move");
}

TEST(wc3_held_orders, a_shackled_unit_takes_a_move_and_walks_when_it_is_free) {
    ho_under("Bmlt", "ho_stunned_move", "ho_after_move");
}

TEST(wc3_held_orders, a_stunned_unit_takes_holdposition_for_after_the_stun) {
    ho_stunned("ho_stunned_hold", "ho_after_hold");
}

/* 1.29.2's attack at a unit went the same way (t851983). The fixture's Footman has no weapon and attacks a unit's
 * place, so the target order here is a move at the unit. */
TEST(wc3_held_orders, a_stunned_unit_takes_an_order_at_a_unit_for_after_the_stun) {
    ho_stunned("ho_stunned_follow", "ho_after_follow");
}

TEST(wc3_held_orders, a_stunned_units_smart_at_a_point_answers_false_and_is_carried_out_after) {
    ho_stunned("ho_stunned_smart", "ho_after_smart");
}

/* Not measured: 1.29.2's second order during one stun. The later one is held, as a later order replaces an order. */
TEST(wc3_held_orders, a_later_order_in_the_stun_replaces_the_held_one) {
    ho_stunned("ho_stunned_twice", "ho_after_move");
}

TEST(wc3_held_orders, a_stunned_unit_without_an_order_reads_851973_and_then_0) {
    ho_stunned("ho_stunned_idle", "ho_after_idle");
}

/* The held order is kept in a save made during the stun. */
TEST(wc3_held_orders, the_held_order_survives_a_save) {
    cstring_t const filename = Test_TempPath("held-orders.bin");
    ho_begin();
    if (ho_stun("Bstu")) {
        ho_call("ho_stunned_move");
        T_ASSERT(WriteGame(filename));
        G_FreeHeldOrder(ho_unit());
        T_ASSERT(ReadGame(filename));
        remove(filename);
        T_NOT_NULL(G_GetHeldOrder(ho_unit()));
        ho_frames((uint32_t)(HO_STUN * 1000.0f / FRAMETIME) + 2);
        T_EQ(G_GetCurrentOrderId(ho_unit()), G_OrderId("move"));
        T_NULL(G_GetHeldOrder(ho_unit()));
    }
    ho_end();
}

/* #3368: a walker that a spell stuns. The event has run when the spell is done. */
static void ho_stunned_walker(void) {
    ho_begin();
    ho_call("ho_walk");
    T_NOT_NULL(S_SpellApplyStun(ho_unit(), NULL, 0, HO_STUN));
    ho_call("ho_told");
}

static void ho_stun_over(cstring_t after) {
    ho_frames((uint32_t)(HO_STUN * 1000.0f / FRAMETIME) + 2);
    ho_call(after);
    ho_end();
}

TEST(wc3_held_orders, a_stunned_walker_is_told_of_both_ends) {
    ho_stunned_walker();
    ho_stun_over("ho_after_move");
}

/* The script's order goes ahead of the one the stun interrupted, whose event does not come. */
TEST(wc3_held_orders, an_order_in_the_stun_takes_the_place_of_the_walk) {
    ho_stunned_walker();
    ho_call("ho_stunned_follow");
    ho_stun_over("ho_after_follow");
}

TEST(wc3_held_orders, the_interrupted_order_survives_a_save) {
    cstring_t const filename = Test_TempPath("stun-orders.bin");
    ho_stunned_walker();
    T_ASSERT(WriteGame(filename));
    G_FreeHeldOrder(ho_unit());
    T_ASSERT(ReadGame(filename));
    remove(filename);
    heldOrder_t const *held = G_GetHeldOrder(ho_unit());
    T_ASSERT(held && held->own && held->order == G_OrderId("move"));
    ho_stun_over("ho_after_move");
}

TEST(wc3_held_orders, a_paused_unit_goes_on_after_another_with_its_event) {
    ho_begin();
    ho_call("ho_paused_follow");
    ho_frames(1);
    ho_call("ho_after_paused_follow");
    ho_end();
}

TEST(wc3_held_orders, a_paused_unit_refuses_orders_and_goes_on_with_its_own_after_the_unpause) {
    ho_begin();
    ho_call("ho_paused_refuses");
    ho_frames(1);
    ho_call("ho_after_walk");
    ho_end();
}

TEST(wc3_held_orders, a_paused_unit_takes_stop_for_the_unpause) {
    ho_begin();
    ho_call("ho_paused_stop");
    ho_frames(1);
    ho_call("ho_after_stop");
    ho_end();
}
#endif
