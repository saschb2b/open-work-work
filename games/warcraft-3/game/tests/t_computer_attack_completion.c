#ifdef BZ_TESTS
#include "t_utils.h"

enum { ATTACK_COMPLETION_USER, ATTACK_COMPLETION_CPU };

static animation_t attack_completion_swing = { .name = "attack", .interval = { 0, 1000 } };

static char const attack_completion_script[] =
    "globals\n"
    "  unit observed = null\n"
    "  integer playerHits = 0\n"
    "  integer unitHits = 0\n"
    "  boolean redirect = false\n"
    "endglobals\n"
    "function OnPlayerOrder takes nothing returns nothing\n"
    "  if GetTriggerUnit() == observed and GetIssuedOrderId() == 851974 then\n"
    "    set playerHits = playerHits + 1\n"
    "    call BJassAssert(GetUnitCurrentOrder(observed) == 851974, \"player callback sees current order\")\n"
    "    call BJassAssert(GetOrderTarget() == null, \"completion is an immediate order\")\n"
    "    if redirect then\n"
    "      call BJassAssert(IssuePointOrder(observed, \"move\", -320.0, 0.0), \"callback can order a move\")\n"
    "    endif\n"
    "  endif\n"
    "endfunction\n"
    "function OnUnitOrder takes nothing returns nothing\n"
    "  if GetIssuedOrderId() == 851974 then\n"
    "    set unitHits = unitHits + 1\n"
    "    if not redirect then\n"
    "      call BJassAssert(GetUnitCurrentOrder(observed) == 851974, \"unit callback sees current order\")\n"
    "    endif\n"
    "  endif\n"
    "endfunction\n"
    "function Watch takes unit u, boolean moveOnCompletion returns nothing\n"
    "  local trigger playerOrder = CreateTrigger()\n"
    "  local trigger unitOrder = CreateTrigger()\n"
    "  set observed = u\n"
    "  set redirect = moveOnCompletion\n"
    "  call TriggerRegisterPlayerUnitEvent(playerOrder, GetOwningPlayer(u), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)\n"
    "  call TriggerAddAction(playerOrder, function OnPlayerOrder)\n"
    "  call TriggerRegisterUnitEvent(unitOrder, u, EVENT_UNIT_ISSUED_ORDER)\n"
    "  call TriggerAddAction(unitOrder, function OnUnitOrder)\n"
    "endfunction\n"
    "function SawOrderCallbacks takes integer count returns boolean\n"
    "  return playerHits == count and unitHits == count\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    "endfunction\n";

static edict_t *attack_completion_unit(uint32_t owner, float x, float y, float life) {
    edict_t *unit = alloc_test_unit(MAKEFOURCC('h','f','o','o'), x, y);
    unit->s.player = owner;
    unit->svflags |= SVF_MONSTER;
    unit->s.flags |= EF_UNIT;
    unit->stand = unit_stand;
    unit->die = unit_die;
    unit->think = monster_think;
    unit->targtype = TARG_GROUND;
    unit->collision = 16.0f;
    unit->health.value = unit->health.max_value = life;
    unit->unitinfo.MoveSpeed = 270.0f;
    unit->animation_speed = 1.0f;
    unit->unit_state->armor_value = 0.0f;
    unit->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NONE);
    unit->unit_state->attack2 = MAKE(unitAttack_t, .type = ATK_NONE);
    gi.LinkEntity(unit);
    unit_stand(unit);
    return unit;
}

static void attack_completion_world(void) {
    reset_entities();
    setup_test_world();
    level.time = 1000;
    mapInfo_t *map = (mapInfo_t *)level.mapinfo;
    map->players[ATTACK_COMPLETION_USER].playerType = kPlayerTypeHuman;
    map->players[ATTACK_COMPLETION_CPU].playerType = kPlayerTypeComputer;
    game.clients[ATTACK_COMPLETION_USER].mapplayer = &map->players[ATTACK_COMPLETION_USER];
    game.clients[ATTACK_COMPLETION_CPU].mapplayer = &map->players[ATTACK_COMPLETION_CPU];
    game.clients[ATTACK_COMPLETION_CPU].jass.controller = 1; /* MAP_CONTROL_COMPUTER */
    T_ASSERT(run_test_jass(attack_completion_script));
}

static edict_t *attack_completion_start(uint32_t owner, edict_t *target, bool redirect) {
    edict_t *attacker = attack_completion_unit(owner, 0.0f, 0.0f, 500.0f);
    attacker->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = WPN_NORMAL, .damageBase = 10,
        .numberOfDice = 1, .sidesPerDie = 1, .cooldown = 1.35f, .damagePoint = 0.5f, .backswingPoint = 0.5f,
        .range = 100.0f, .targetsAllowed = WC3_TARGET_FLAG_GROUND);
    jass_pushfunction(level.vm, jass_functionbyname(level.vm, "Watch"));
    jass_pushlighthandle(level.vm, attacker, "unit");
    jass_pushboolean(level.vm, redirect);
    jass_call(level.vm, 2);
    T_ASSERT(unit_issuetargetorder(attacker, "attack", target));
    return attacker;
}

static void attack_completion_frame(edict_t *attacker) {
    level.time += FRAMETIME;
    level.framenum++;
    G_RunEntities();
    if (attacker->currentmove && attacker->currentmove->proc == CAbilityAttack &&
        attacker->currentmove->endfunc && !attacker->animation) {
        attacker->animation = &attack_completion_swing;
        attacker->s.frame = attack_completion_swing.interval[0];
    }
    G_RunEvents();
    jass_runevents(level.vm);
}

static void attack_completion_expect_callbacks(int32_t count) {
    T_ASSERT(!jass_rterror_pending(level.vm));
    jass_pushfunction(level.vm, jass_functionbyname(level.vm, "SawOrderCallbacks"));
    jass_pushinteger(level.vm, count);
    jass_call(level.vm, 1);
    T_ASSERT(jass_popboolean(level.vm));
}

static void attack_completion_wait_hit(edict_t *attacker, edict_t *target) {
    float const starting_life = target->health.value;
    FOR_LOOP(i, 30) {
        attack_completion_frame(attacker);
        if (target->health.value < starting_life) break;
    }
    T_ASSERT(target->health.value < starting_life);
    T_EQ(G_GetCurrentOrderId(attacker), G_OrderId("attack"));
}

static void attack_completion_wait_end(edict_t *attacker) {
    uint32_t const deadline = attacker->unit_state->attack_backswing_end_time;
    T_ASSERT(deadline > level.time && deadline - level.time <= 500);
    while (level.time + FRAMETIME < deadline) attack_completion_frame(attacker);
    attack_completion_expect_callbacks(0);
    T_EQ(G_GetCurrentOrderId(attacker), G_OrderId("attack"));
    attack_completion_frame(attacker);
}

TEST(wc3_computer_attack_completion, both_listeners_see_the_immediate_order_at_backswing_end) {
    attack_completion_world();
    edict_t *target = attack_completion_unit(ATTACK_COMPLETION_USER, 90.0f, 0.0f, 5.0f);
    edict_t *attacker = attack_completion_start(ATTACK_COMPLETION_CPU, target, false);
    attack_completion_wait_hit(attacker, target);
    T_ASSERT(M_IsDead(target));
    attack_completion_wait_end(attacker);
    attack_completion_expect_callbacks(1);
    T_EQ(G_GetCurrentOrderId(attacker), 0u);
    FOR_LOOP(i, 10) attack_completion_frame(attacker);
    attack_completion_expect_callbacks(1);
}

TEST(wc3_computer_attack_completion, only_the_current_target_ends_the_order_and_a_callback_can_replace_it) {
    attack_completion_world();
    edict_t *target = attack_completion_unit(ATTACK_COMPLETION_USER, 90.0f, 0.0f, 500.0f);
    edict_t *nearby = attack_completion_unit(ATTACK_COMPLETION_USER, 90.0f, 150.0f, 5.0f);
    edict_t *attacker = attack_completion_start(ATTACK_COMPLETION_CPU, target, true);
    attack_completion_wait_hit(attacker, target);
    nearby->die(nearby, NULL);
    T_EQ(attacker->goalentity, target);
    attack_completion_expect_callbacks(0);
    target->die(target, NULL); /* the current target dies from another cause during the CPU's backswing */
    attack_completion_wait_end(attacker);
    attack_completion_expect_callbacks(1);
    T_EQ(G_GetCurrentOrderId(attacker), G_OrderId("move"));
    FOR_LOOP(i, 4) attack_completion_frame(attacker);
    T_ASSERT(attacker->s.origin2.x < 0.0f);
    attack_completion_expect_callbacks(1);
}

TEST(wc3_computer_attack_completion, human_and_superseded_orders_do_not_publish_the_completion) {
    attack_completion_world();
    edict_t *target = attack_completion_unit(ATTACK_COMPLETION_CPU, 90.0f, 0.0f, 5.0f);
    edict_t *attacker = attack_completion_start(ATTACK_COMPLETION_USER, target, false);
    attack_completion_wait_hit(attacker, target);
    attack_completion_wait_end(attacker);
    attack_completion_expect_callbacks(0);

    attack_completion_world();
    target = attack_completion_unit(ATTACK_COMPLETION_USER, 90.0f, 0.0f, 5.0f);
    attacker = attack_completion_start(ATTACK_COMPLETION_CPU, target, false);
    attack_completion_wait_hit(attacker, target);
    vec2_t const dest = { -320.0f, 0.0f };
    vec2_t last = attacker->s.origin2;
    T_ASSERT(unit_issueorder(attacker, "move", &dest));
    FOR_LOOP(i, 30) {
        vec2_t const before = attacker->s.origin2;
        attack_completion_frame(attacker);
        if (Vector2_distance(&before, &attacker->s.origin2) > 0) last = before;
    }
    attack_completion_expect_callbacks(0);
    /* #1601: the replacement order ends on its first update within 16. After the turn and
     * twelve ticks, one more 30 ms step at 270 gets there. A snap to -320 would overshoot. */
    T_ASSERT(Vector2_distance(&last, &dest) > 16.0f);
    T_FEQ(Vector2_distance(&last, &attacker->s.origin2), 8.1f, 0.01f);
    T_ASSERT(Vector2_distance(&attacker->s.origin2, &dest) <= 16.0f);
    T_EQ(G_GetCurrentOrderId(attacker), 0u);
}
#endif
