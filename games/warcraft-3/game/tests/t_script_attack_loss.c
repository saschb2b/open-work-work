#ifdef BZ_TESTS
#include "t_utils.h"

/* #1737. A script kills the target while two computer units stand in reach of it between their swings. Units still on
 * their way walk on instead (t_attack_target_lost.c). Both end their order before the first event of the death, which is
 * the widget's (script-kill-order.j). */
static char const loss_script[] =
    "globals\n"
    "  unit first = null\n"
    "  integer hits = 0\n"
    "  integer deaths = 0\n"
    "endglobals\n"
    "function completion takes nothing returns nothing\n"
    "  if GetIssuedOrderId() == 851974 then\n"
    "    call BJassAssert(deaths == 0, \"completion precedes death\")\n"
    "    call BJassAssert(GetUnitCurrentOrder(GetTriggerUnit()) == 851974, \"completion current\")\n"
    "    set hits = hits + 1\n"
    "    if GetTriggerUnit() == first then\n"
    "      call BJassAssert(IssuePointOrder(first, \"move\", -300.0, 0.0), \"redirect\")\n"
    "    endif\n"
    "  endif\n"
    "endfunction\n"
    "function death takes nothing returns nothing\n"
    "  set deaths = deaths + 1\n"
    "  call BJassAssert(hits == 2, \"both chasers finished before death\")\n"
    "endfunction\n"
    "function lose takes unit a, unit victim returns nothing\n"
    "  local trigger orders = CreateTrigger()\n"
    "  local trigger dying = CreateTrigger()\n"
    "  set first = a\n"
    "  call TriggerRegisterPlayerUnitEvent(orders, Player(1), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)\n"
    "  call TriggerAddAction(orders, function completion)\n"
    "  call TriggerRegisterUnitEvent(dying, victim, EVENT_UNIT_DEATH)\n"
    "  call TriggerRegisterDeathEvent(dying, victim)\n"
    "  call TriggerAddAction(dying, function death)\n"
    "  call KillUnit(victim)\n"
    "  call BJassAssert(deaths == 2 and hits == 2, \"synchronous callbacks\")\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    "endfunction\n";

static edict_t *loss_unit(uint32_t owner, float x) {
    edict_t *unit = make_combat_unit(MAKEFOURCC('h','f','o','o'), 500, x, 0);
    unit->s.player = owner;
    unit->s.flags |= EF_UNIT;
    unit->die = unit_die;
    unit->targtype = TARG_GROUND;
    unit->unitinfo.MoveSpeed = 270;
    unit->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = WPN_NORMAL,
        .range = 100, .targetsAllowed = WC3_TARGET_FLAG_GROUND);
    gi.LinkEntity(unit);
    return unit;
}

TEST(wc3_script_attack_loss, kill_notifies_direct_attackers_before_death_and_keeps_replacements) {
    setup_test_world();
    level.time = 1000;
    game.clients[1].jass.controller = 1;
    T_ASSERT(run_test_jass(loss_script));
    edict_t *victim = loss_unit(0, 500);
    edict_t *first = loss_unit(1, 420), *second = loss_unit(1, 430), *swing = loss_unit(1, 450);
    T_ASSERT(unit_issuetargetorder(first, "attack", victim));
    T_ASSERT(unit_issuetargetorder(second, "attack", victim));
    T_ASSERT(unit_issuetargetorder(swing, "attack", victim));
    swing->unit_state->attack_backswing_end_time = level.time + FRAMETIME;
    jass_pushfunction(level.vm, jass_functionbyname(level.vm, "lose"));
    jass_pushlighthandle(level.vm, first, "unit");
    jass_pushlighthandle(level.vm, victim, "unit");
    jass_call(level.vm, 2);
    if (jass_rterror_pending(level.vm)) fprintf(stderr, "%s\n", jass_rterror_message(level.vm));
    T_ASSERT(!jass_rterror_pending(level.vm));
    T_EQ(G_GetCurrentOrderId(first), G_OrderId("move"));
    T_EQ(G_GetCurrentOrderId(second), 0u);
    T_EQ(G_GetCurrentOrderId(swing), G_OrderId("attack"));
}
#endif
