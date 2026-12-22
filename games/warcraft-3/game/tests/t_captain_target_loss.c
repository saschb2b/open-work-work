#ifdef BZ_TESTS
#include "t_captain_fixture.h"
#include "ai/bot_captain.h"

/* The same listeners see direct and acquired attacks. A nested move from the unit callback must win. */
static char const ctl_script[] =
    "globals\n"
    "  unit watched\n"
    "  unit victim\n"
    "  integer replaceAt\n"
    "  string seen = \"\"\n"
    "endglobals\n"
    "function Record takes nothing returns nothing\n"
    "  local integer id = GetIssuedOrderId()\n"
    "  if GetTriggerUnit() == watched then\n"
    "    call BJassAssert(GetUnitCurrentOrder(watched) == id, \"current order\")\n"
    "    call BJassAssert(GetOrderTarget() == null, \"no widget\")\n"
    "    set seen = seen + I2S(id) + \" \"\n"
    "    if id == 851983 then\n"
    "      call BJassAssert(GetOrderPointX() == 240.0 and GetOrderPointY() == 60.0, \"last point\")\n"
    "    elseif id == 851988 then\n"
    "      call BJassAssert(GetOrderPointX() == 600.0 and GetOrderPointY() == 0.0, \"route\")\n"
    "    endif\n"
    "    if id == 851974 and GetTriggerEventId() == EVENT_UNIT_ISSUED_ORDER then\n"
    "      call KillUnit(victim)\n"
    "    endif\n"
    "    if id == replaceAt and (GetTriggerEventId() == EVENT_UNIT_ISSUED_ORDER or "
    "GetTriggerEventId() == ConvertUnitEvent(76)) then\n"
    "      call BJassAssert(IssuePointOrder(watched, \"move\", -300.0, 0.0), \"replace\")\n"
    "    endif\n"
    "  endif\n"
    "endfunction\n"
    "function Lose takes unit u, unit foe, integer redirect, string expected returns boolean\n"
    "  local trigger t = CreateTrigger()\n"
    "  set watched = u\n"
    "  set victim = foe\n"
    "  set replaceAt = redirect\n"
    "  call TriggerRegisterPlayerUnitEvent(t, Player(2), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)\n"
    "  call TriggerRegisterPlayerUnitEvent(t, Player(2), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)\n"
    "  call TriggerRegisterUnitEvent(t, u, EVENT_UNIT_ISSUED_ORDER)\n"
    /* The fixture omits EVENT_UNIT_ISSUED_POINT_ORDER. */
    "  call TriggerRegisterUnitEvent(t, u, ConvertUnitEvent(76))\n"
    "  call TriggerAddAction(t, function Record)\n"
    "  call KillUnit(foe)\n"
    "  return seen == expected\n"
    "endfunction\n"
    "function main takes nothing returns nothing\nendfunction\n";

/* Use a second engaged member to distinguish loss of this target from a nearby death. */
static void ctl_loss(bool last, bool direct, int redirect) {
    reset_entities();
    setup_test_world();
    level.time = 1000;
    game.clients[CAPT_BOT].jass.controller = 1;
    T_ASSERT(run_test_jass(ctl_script));
    edict_t *foe = capt_unit(240, 60, CAPT_FOE);
    foe->s.flags |= EF_UNIT;
    edict_t *other = last ? NULL : capt_unit(400, 0, CAPT_FOE);
    capt_attack();
    botCaptain_t *cap = level.bots[CAPT_BOT].captains + BOT_CAPTAIN_ATTACK;
    edict_t *unit = cap->units[0], *peer = cap->units[1];
    edict_t *independent = cap->units[2];
    vec2_t point = { 460, -120 };
    T_ASSERT(unit_issueorder(independent, "attack", &point));
    order_attack(independent, foe);
    if (other) order_attack(peer, other);
    if (direct) {
        unit->s.origin2 = MAKE(vec2_t, 180, 60); /* in reach; from farther off it would walk on (#1737) */
        gi.LinkEntity(unit);
        T_ASSERT(unit_issuetargetorder(unit, "attack", foe));
    } else {
        order_attack(unit, foe);
        unit->unit_state->attack_backswing_end_time = level.time + FRAMETIME;
    }
    T_ASSERT(unit->goalentity == foe);
    G_BotCaptainWalk(&level.bots[CAPT_BOT]); /* its look: the captain has the foe, as in the measured scene */
    G_RunEventsNow();
    jass_pushfunction(level.vm, jass_functionbyname(level.vm, "Lose"));
    jass_pushlighthandle(level.vm, unit, "unit");
    jass_pushlighthandle(level.vm, foe, "unit");
    jass_pushinteger(level.vm, redirect);
    cstring_t expected = redirect == 851974 ? "851974 851974 851986 851986 " : direct ? "851974 851974 " :
        last || redirect ? "851974 851974 851983 851983 851986 851986 " : "851974 851974 851983 851983 851988 851988 ";
    jass_pushstring(level.vm, expected);
    jass_call(level.vm, 4);
    if (jass_rterror_pending(level.vm)) fprintf(stderr, "%s\n", jass_rterror_message(level.vm));
    T_ASSERT(!jass_rterror_pending(level.vm));
    T_ASSERT(jass_popboolean(level.vm));
    T_EQ(G_GetCurrentOrderId(independent), G_OrderId("attack"));
    if (redirect) {
        T_ASSERT(unit->goalentity && unit->goalentity->s.origin2.x == -300);
    } else if (direct) {
        T_EQ(G_GetCurrentOrderId(unit), 0u);
    } else if (last) {
        T_EQ(G_GetCurrentOrderId(unit), G_OrderId("move"));
    } else {
        T_EQ(G_GetCurrentOrderId(unit), G_OrderId("AImove"));
    }
    if (other) {
        T_ASSERT(peer->goalentity == other);
        T_EQ(G_GetCurrentOrderId(peer), G_OrderId("AImove"));
    }
}

TEST(wc3_captain_loss, resume_route) { ctl_loss(false, false, 0); }
TEST(wc3_captain_loss, cleared_goal) { ctl_loss(true, false, 0); }
TEST(wc3_captain_loss, replace_resume) { ctl_loss(false, false, 851974); }
TEST(wc3_captain_loss, replace_home) { ctl_loss(true, false, 851974); }
TEST(wc3_captain_loss, replace_point) { ctl_loss(false, false, 851983); }
TEST(wc3_captain_loss, direct_order) { ctl_loss(false, true, 0); }
TEST(wc3_captain_loss, direct_replacement) { ctl_loss(false, true, 851974); }

/* Original retreat scene. A real lethal hit must publish the completion in the death frame, before home. */
TEST(wc3_captain_loss, weapon_kill) {
    reset_entities();
    setup_test_world();
    edict_t *foe = capt_unit(CAPT_GOAL, 0, CAPT_FOE);
    foe->health.value = 1;
    capt_attack();
    uint32_t from = 0;
    for (int i = 0; i < 100 && !M_IsDead(foe); i++) {
        from = level.events.write;
        capt_frame();
    }
    T_ASSERT(M_IsDead(foe));
    edict_t *killer = NULL;
    for (uint32_t i = from; i < level.events.write; i++) {
        gameEvent_t const *evt = G_QueuedEvent(i);
        if (evt->edict == foe && evt->type == EVENT_UNIT_DEATH) killer = evt->source;
    }
    T_ASSERT(killer != NULL);
    uint32_t const ids[] = { 851974, 851983, 851986 };
    uint32_t n = 0;
    for (uint32_t i = from; i < level.events.write; i++) {
        gameEvent_t const *evt = G_QueuedEvent(i);
        if (evt->edict != killer || (evt->type != EVENT_UNIT_ISSUED_ORDER &&
            evt->type != EVENT_UNIT_ISSUED_POINT_ORDER)) continue;
        if (n < 3) T_EQ((uint32_t)evt->value, ids[n]);
        n++;
    }
    T_EQ(n, 3u);
}
#endif
