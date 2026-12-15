#ifdef BZ_TESTS
#include "t_utils.h"

TEST(wc3_jass_player_state_edges, resource_setter_wraps_tenths_before_clamping) {
    setup_test_world();
    T_ASSERT(run_test_jass(
        "function check takes playerstate state, integer requested, integer expected returns nothing\n"
        "  local player p = Player(0)\n"
        "  call SetPlayerState(p, state, 431)\n"
        "  call BJassAssert(GetPlayerState(p, state) == 431, \"nonzero initial balance\")\n"
        "  call SetPlayerState(p, state, requested)\n"
        "  call BJassAssert(GetPlayerState(p, state) == expected, \"resource value after signed tenths conversion\")\n"
        "endfunction\n"
        "function check_resource takes playerstate state returns nothing\n"
        "  call check(state, -5, 0)\n"
        "  call check(state, 9999999, 9999999)\n"
        "  call check(state, 10000000, 9999999)\n"
        "  call check(state, 214748364, 9999999)\n"
        "  call check(state, 214748365, 0)\n"
        "  call check(state, 429496774, 44)\n"
        "  call check(state, -214748365, 9999999)\n"
        "  call check(state, 2000000000, 0)\n"
        "  call check(state, 2147483647, 0)\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  call check_resource(PLAYER_STATE_RESOURCE_GOLD)\n"
        "  call check_resource(PLAYER_STATE_RESOURCE_LUMBER)\n"
        "endfunction\n"));
}

TEST(wc3_jass_player_state_edges, negative_food_preserves_score_ceiling_and_signed_accounting) {
    setup_test_world();
    T_ASSERT(run_test_jass(
        "globals\n"
        "  unit worker = null\n"
        "endglobals\n"
        "function set_min_food takes nothing returns nothing\n"
        "  call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_FOOD_USED, -2147483647 - 1)\n"
        "  call BJassAssert(GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_FOOD_USED) == -2147483647 - 1, \"INT_MIN food\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local player p = Player(0)\n"
        "  call SetPlayerState(p, PLAYER_STATE_RESOURCE_FOOD_CAP, 1000)\n"
        "  call BJassAssert(GetPlayerState(p, PLAYER_STATE_RESOURCE_FOOD_CAP) == 1000, \"large raw food cap\")\n"
        "  call SetPlayerState(p, PLAYER_STATE_RESOURCE_FOOD_CAP, 40)\n"
        "  call SetPlayerState(p, ConvertPlayerState(6), 120)\n"
        "  call BJassAssert(GetPlayerState(p, ConvertPlayerState(6)) == 120, \"raw food ceiling\")\n"
        "  call SetPlayerState(p, ConvertPlayerState(13), 77)\n"
        "  call BJassAssert(GetPlayerState(p, ConvertPlayerState(13)) == 77, \"manual upkeep still round-trips\")\n"
        "  call SetPlayerState(p, PLAYER_STATE_RESOURCE_FOOD_USED, 10)\n"
        "  call SetPlayerState(p, PLAYER_STATE_RESOURCE_FOOD_USED, -3)\n"
        "  call BJassAssert(GetPlayerState(p, PLAYER_STATE_RESOURCE_FOOD_USED) == -3, \"negative food round trip\")\n"
        "  set worker = CreateUnit(p, 'hpea', 64.0, 64.0, 0.0)\n"
        "  call BJassAssert(GetPlayerState(p, PLAYER_STATE_RESOURCE_FOOD_USED) == -2, \"the peasant adds one food\")\n"
        "endfunction\n"));
    if (jass_rterror_pending(level.vm)) return;
    gameClient_t *client = &game.clients[0];
    T_EQ(G_GetEffectiveFoodCap(client), 40);
    T_FEQ(G_PlayerStateValue(0, PLAYERSTATE_RESOURCE_FOOD_USED), -2.0f, 0.001f);
    T_EQ((int32_t)client->score.values[WC3_PLAYER_SCORE_FOOD_MAXUSED], -2);
    T_ASSERT(G_PlayerHasFoodFor(client, 42));
    T_ASSERT(!G_PlayerHasFoodFor(client, 43));
    T_STREQ(G_FoodCommandErrorKey(client, 43), "Nofood");
    T_STREQ(G_FoodCommandErrorKey(client, 122), "Nofood");
    T_STREQ(G_FoodCommandErrorKey(client, 123), "Maxsupply");

    jass_callbyname(level.vm, "set_min_food", true);
    jass_runevents(level.vm);
    T_ASSERT(!jass_rterror_pending(level.vm));
    T_ASSERT(G_PlayerHasFoodFor(client, INT32_MAX));
    T_STREQ(G_FoodCommandErrorKey(client, INT32_MAX), "Nofood");
    T_EQ((int32_t)client->score.values[WC3_PLAYER_SCORE_FOOD_MAXUSED], -2);
    edict_t *worker = NULL;
    FOR_LOOP(i, globals.num_edicts) {
        edict_t *unit = globals.edicts + i;
        if (unit->inuse && unit->class_id == MAKEFOURCC('h','p','e','a')) worker = unit;
    }
    T_NOT_NULL(worker);
    if (!worker) return;
    G_SetUnitFoodUsed(worker, 0);
    T_EQ((int32_t)client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_USED], INT32_MIN);
    G_SetUnitFoodUsed(worker, 1);
    T_EQ((int32_t)client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_USED], INT32_MIN + 1);
    T_EQ((int32_t)client->score.values[WC3_PLAYER_SCORE_FOOD_MAXUSED], -2);
}

TEST(wc3_jass_player_state_edges, positive_food_score_and_ceiling) {
    setup_test_world();
    gameClient_t *client = &game.clients[0];
    client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = 40;
    client->ps.stats[PLAYERSTATE_FOOD_CAP_CEILING] = 120;
    client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_USED] = 39;
    G_PlayerScoreObserveFood(client);
    T_ASSERT(G_PlayerHasFoodFor(client, 1));
    T_ASSERT(!G_PlayerHasFoodFor(client, 2));
    T_EQ(client->score.values[WC3_PLAYER_SCORE_FOOD_MAXUSED], 39);
    T_STREQ(G_FoodCommandErrorKey(client, 2), "Nofood");
    T_STREQ(G_FoodCommandErrorKey(client, 82), "Maxsupply");
}

TEST(wc3_jass_player_state_edges, negative_food_comparisons_keep_the_sign) {
    setup_test_world();
    T_ASSERT(run_test_jass(
        "globals\n"
        "  integer low = 0\n"
        "  integer high = 0\n"
        "endglobals\n"
        "function low_food takes nothing returns nothing\n"
        "  set low = low + 1\n"
        "endfunction\n"
        "function high_food takes nothing returns nothing\n"
        "  set high = high + 1\n"
        "endfunction\n"
        "function check_limits takes nothing returns nothing\n"
        "  call BJassAssert(low == 1 and high == 0, \"negative food only qualifies for the negative limit\")\n"
        "endfunction\n"
        "function check_frame_limits takes nothing returns nothing\n"
        "  call BJassAssert(low == 2 and high == 0, \"the frame also compares signed food\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local player p = Player(0)\n"
        "  local trigger less = CreateTrigger()\n"
        "  local trigger greater = CreateTrigger()\n"
        "  call SetPlayerState(p, PLAYER_STATE_RESOURCE_FOOD_USED, 0)\n"
        "  call TriggerRegisterPlayerStateEvent(less, p, PLAYER_STATE_RESOURCE_FOOD_USED, LESS_THAN, 0.0)\n"
        "  call TriggerRegisterPlayerStateEvent(greater, p, PLAYER_STATE_RESOURCE_FOOD_USED, GREATER_THAN, 10.0)\n"
        "  call TriggerAddAction(less, function low_food)\n"
        "  call TriggerAddAction(greater, function high_food)\n"
        "  call SetPlayerState(p, PLAYER_STATE_RESOURCE_FOOD_USED, -3)\n"
        "  call check_limits()\n"
        "endfunction\n"));
    G_CheckPlayerStateEvents();
    G_RunEvents();
    jass_callbyname(level.vm, "check_limits", true);
    jass_runevents(level.vm);
    T_ASSERT(!jass_rterror_pending(level.vm));
    T_FEQ(level.events.handlers[0].limit_seen, -3.0f, 0.001f);
    T_FEQ(level.events.handlers[1].limit_seen, -3.0f, 0.001f);

    uint32_t *used = &game.clients[0].ps.stats[PLAYERSTATE_RESOURCE_FOOD_USED];
    *used = 0;
    G_CheckPlayerStateEvents();
    *used = (uint32_t)-3;
    G_CheckPlayerStateEvents();
    G_RunEvents();
    jass_callbyname(level.vm, "check_frame_limits", true);
    jass_runevents(level.vm);
    T_ASSERT(!jass_rterror_pending(level.vm));
}

TEST(wc3_jass_player_state_edges, handicap_unlimited_tech_and_self_alliance) {
    setup_test_world();
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  local player p = Player(0)\n"
        "  local player other = Player(1)\n"
        "  call SetPlayerHandicap(p, -1.0)\n"
        "  call BJassAssert(GetPlayerHandicap(p) == 0.01, \"minimum handicap\")\n"
        "  call SetPlayerHandicap(p, 0.005)\n"
        "  call BJassAssert(GetPlayerHandicap(p) == 0.01, \"positive value below minimum\")\n"
        "  call SetPlayerHandicap(p, 0.5)\n"
        "  call BJassAssert(GetPlayerHandicap(p) == 0.5, \"ordinary handicap\")\n"
        "  call SetPlayerHandicap(p, 5.0)\n"
        "  call BJassAssert(GetPlayerHandicap(p) == 5.0, \"high multiplier\")\n"
        "  call BJassAssert(GetPlayerTechMaxAllowed(p, 'hfoo') == 2147483647, \"default is unlimited\")\n"
        "  call SetPlayerTechMaxAllowed(p, 'hfoo', 3)\n"
        "  call BJassAssert(GetPlayerTechMaxAllowed(p, 'hfoo') == 3, \"explicit tech limit\")\n"
        "  call SetPlayerTechMaxAllowed(p, 'hfoo', -1)\n"
        "  call BJassAssert(GetPlayerTechMaxAllowed(p, 'hfoo') == 2147483647, \"negative limit restores unlimited\")\n"
        "  call SetPlayerTechResearched(p, 'Rhme', 2)\n"
        "  call BJassAssert(GetPlayerTechCount(p, 'Rhme', true) == 2, \"ordinary tech level\")\n"
        "  call SetPlayerTechResearched(p, 'Rhme', 9)\n"
        "  call BJassAssert(GetPlayerTechCount(p, 'Rhme', true) == 3, \"upgrade stays at its authored maximum\")\n"
        "  call SetPlayerTechResearched(p, 'Rhme', -1)\n"
        "  call BJassAssert(GetPlayerTechCount(p, 'Rhme', true) == 0, \"negative tech level clears it\")\n"
        "  call SetPlayerAlliance(p, p, ALLIANCE_PASSIVE, false)\n"
        "  call BJassAssert(GetPlayerAlliance(p, p, ALLIANCE_PASSIVE) and IsPlayerAlly(p, p), \"self remains allied\")\n"
        "  call SetPlayerAlliance(p, other, ALLIANCE_PASSIVE, true)\n"
        "  call SetPlayerAlliance(p, other, ConvertAllianceType(5), true)\n"
        "  call BJassAssert(GetPlayerAlliance(p, other, ALLIANCE_PASSIVE) and IsPlayerAlly(p, other), \"other can be allied\")\n"
        "  call SetPlayerAlliance(p, other, ALLIANCE_PASSIVE, false)\n"
        "  call BJassAssert(IsPlayerEnemy(p, other), \"other passive alliance can be cleared\")\n"
        "  call BJassAssert(GetPlayerAlliance(p, other, ConvertAllianceType(5)), \"shared vision is independent\")\n"
        "endfunction\n"));
}
#endif
