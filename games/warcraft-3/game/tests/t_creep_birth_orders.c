/*
 * t_creep_birth_orders.c -- a creep made by CreateUnit issues "stop" and order 851974 (#982). Measured in 1.29.2 on
 * Lost Temple (ai-heal-beat-2.j, in the AI workers' notes): inside CreateUnit a Neutral Hostile Ogre ran a trigger
 * for 851972 (stop) and then 851974, which has no name, and a creep Shadow Priest for its creephealon first; a
 * player's Footman and a Neutral Passive Sheep ran none, and each unit had no current order once made. The engine
 * issued nothing, and then ran the creep's triggers after CreateUnit returned (#1256). Each run here counts the creep's orders; which one a run reads is #981's.
 */
#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"

void setup_test_world(void);
bool run_test_jass_reforged(cstring_t src);

#define CB_NAMELESS 851974u // order id; the order 1.29.2's creep issued after "stop" as it was made

TEST(wc3_creep_birth_orders, a_creep_issues_stop_and_851974_as_it_is_made) {
    setup_test_world();
    T_ASSERT(run_test_jass_reforged(
        "globals\n"
        "  string cb_log = \"\"\n"
        "  unit cb_u = null\n"
        "endglobals\n"
        "function CB_Order takes nothing returns nothing\n"
        "  set cb_log = cb_log + \" \" + I2S(GetPlayerId(GetOwningPlayer(GetTriggerUnit())))\n"
        "endfunction\n"
        "function CB_Register takes player p returns nothing\n"
        "  local trigger t = CreateTrigger()\n"
        "  call TriggerRegisterPlayerUnitEvent(t, p, EVENT_PLAYER_UNIT_ISSUED_ORDER, null)\n"
        "  call TriggerAddAction(t, function CB_Order)\n"
        "endfunction\n"
        "function CB_Make takes player p returns nothing\n"
        "  set cb_u = CreateUnit(p, 'hfoo', 0.0, 0.0, 0.0)\n"
        "  set cb_log = cb_log + \" |\" + I2S(GetPlayerId(p)) + \"=\" + I2S(GetUnitCurrentOrder(cb_u))\n"
        "endfunction\n"
        "function CB_Units takes nothing returns nothing\n"
        "  call CB_Make(Player(PLAYER_NEUTRAL_AGGRESSIVE))\n"
        "  call CB_Make(Player(0))\n"
        "  call CB_Make(Player(PLAYER_NEUTRAL_PASSIVE))\n"
        "endfunction\n"
        "function CB_Verify takes nothing returns nothing\n"
        "  local string a = I2S(PLAYER_NEUTRAL_AGGRESSIVE)\n"
        "  call BJassAssert(cb_log == \" \" + a + \" \" + a + \" |\" + a + \"=0 |0=0 |\" + I2S(PLAYER_NEUTRAL_PASSIVE) + \"=0\", \"the orders: \" + cb_log)\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  call CB_Register(Player(PLAYER_NEUTRAL_AGGRESSIVE))\n"
        "  call CB_Register(Player(0))\n"
        "  call CB_Register(Player(PLAYER_NEUTRAL_PASSIVE))\n"
        "endfunction\n"));
    G_RunEvents();
    jass_runevents(level.vm);
    jass_callbyname(level.vm, "CB_Units", true);
    jass_runevents(level.vm); /* the call itself */
    edict_t *creep = NULL;
    FOR_LOOP(i, globals.num_edicts)
        if (g_edicts[i].inuse && g_edicts[i].s.player == PLAYER_NEUTRAL_AGGRESSIVE) creep = g_edicts + i;
    T_NOT_NULL(creep);
    if (creep) T_EQ(G_GetIssuedOrderId(creep), CB_NAMELESS); /* the last of the two */
    G_RunEvents();
    jass_runevents(level.vm); /* the triggers' actions */
    jass_callbyname(level.vm, "CB_Verify", true);
    jass_runevents(level.vm);
    T_ASSERT(!jass_rterror_pending(level.vm));
    if (jass_rterror_pending(level.vm)) printf("%s\n", jass_rterror_message(level.vm));
}

#endif
