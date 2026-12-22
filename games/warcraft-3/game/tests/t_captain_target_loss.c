#ifdef BZ_TESTS
#include "t_captain_fixture.h"
#include "ai/bot_captain.h"

/* The same listeners see direct and acquired attacks. One of them can send the member somewhere else. */
static char const ctl_script[] =
    "globals\n"
    "  unit watched\n"
    "  unit victim\n"
    "  integer replaceAt\n"
    "  boolean dies\n"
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
    "    if id == 851974 and GetTriggerEventId() == EVENT_UNIT_ISSUED_ORDER and dies then\n"
    "      call KillUnit(victim)\n"
    "    endif\n"
    "    if id == replaceAt and (GetTriggerEventId() == EVENT_UNIT_ISSUED_ORDER or "
    "GetTriggerEventId() == ConvertUnitEvent(76)) then\n"
    "      call BJassAssert(IssuePointOrder(watched, \"move\", -300.0, 0.0), \"replace\")\n"
    "    endif\n"
    "  endif\n"
    "endfunction\n"
    "function Lose takes unit u, unit foe, integer redirect, integer way returns nothing\n"
    "  local trigger t = CreateTrigger()\n"
    "  set watched = u\n"
    "  set victim = foe\n"
    "  set replaceAt = redirect\n"
    "  set dies = way == 0\n"
    "  call TriggerRegisterPlayerUnitEvent(t, Player(2), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)\n"
    "  call TriggerRegisterPlayerUnitEvent(t, Player(2), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)\n"
    "  call TriggerRegisterUnitEvent(t, u, EVENT_UNIT_ISSUED_ORDER)\n"
    /* The fixture omits EVENT_UNIT_ISSUED_POINT_ORDER. */
    "  call TriggerRegisterUnitEvent(t, u, ConvertUnitEvent(76))\n"
    "  call TriggerAddAction(t, function Record)\n"
    "  if way == 0 then\n"
    "    call KillUnit(foe)\n"
    "  elseif way == 1 then\n"
    "    call RemoveUnit(foe)\n"
    "  elseif way == 2 then\n"
    "    call SetUnitInvulnerable(foe, true)\n"
    "  endif\n"
    "endfunction\n"
    "function Heard takes string expected returns boolean\n"
    "  return seen == expected\n"
    "endfunction\n"
    "function main takes nothing returns nothing\nendfunction\n";

/* What the watched member hears, each order once from the player's event and once from its own. */
#define CTL_ENDED "851974 851974 " // its enemy is gone
#define CTL_THERE "851983 851983 " // "attack" at his place
#define CTL_AWAY "851986 851986 " // "move": the group's home or the listener's own
#define CTL_ON "851988 851988 " // AImove to the goal

/* How the captain loses its enemy, as the script's Lose reads it. Nobody strikes the one that is given up. */
typedef enum { CTL_KILLED, CTL_REMOVED, CTL_INVULNERABLE, CTL_GIVEN_UP } ctlWay_t;

typedef struct {
    ctlWay_t way;
    bool last; /* nobody else is left to fight, so the group goes home. Else a peer still fights, and it goes on */
    bool direct; /* a script ordered the watched member at its enemy */
    int redirect; /* the order that the listener answers with a "move" of its own */
    cstring_t events;
    bool kept; /* the listener's "move" outlasts the group's order */
} ctlLoss_t;

static void ctl_call(cstring_t function, uint32_t args) {
    jass_call(level.vm, args);
    if (jass_rterror_pending(level.vm)) fprintf(stderr, "%s: %s\n", function, jass_rterror_message(level.vm));
    T_ASSERT(!jass_rterror_pending(level.vm));
}

/* The captain loses its enemy. Two of its members and one with an attack order of its own fight him. */
static void ctl_loss(ctlLoss_t const *loss) {
    reset_entities();
    setup_test_world();
    level.time = 1000;
    game.clients[CAPT_BOT].jass.controller = 1;
    T_ASSERT(run_test_jass(ctl_script));
    edict_t *foe = capt_unit(240, 60, CAPT_FOE);
    foe->s.flags |= EF_UNIT;
    edict_t *other = loss->last ? NULL : capt_unit(400, 0, CAPT_FOE);
    capt_attack();
    botCaptain_t *cap = level.bots[CAPT_BOT].captains + BOT_CAPTAIN_ATTACK;
    edict_t *unit = cap->units[0], *peer = cap->units[1];
    edict_t *independent = cap->units[2];
    vec2_t point = { 460, -120 };
    T_ASSERT(unit_issueorder(independent, "attack", &point));
    order_attack(independent, foe);
    if (other) order_attack(peer, other);
    if (loss->direct) {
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
    jass_pushinteger(level.vm, loss->redirect);
    jass_pushinteger(level.vm, loss->way);
    ctl_call("Lose", 4);
    if (loss->way >= CTL_INVULNERABLE) { /* the captain notices these two by itself */
        level.time += loss->way == CTL_GIVEN_UP ? 6000 : FRAMETIME;
        G_BotCaptainWalk(&level.bots[CAPT_BOT]);
    }
    jass_pushfunction(level.vm, jass_functionbyname(level.vm, "Heard"));
    jass_pushstring(level.vm, loss->events);
    ctl_call("Heard", 1);
    T_ASSERT(jass_popboolean(level.vm));
    /* 1.29.2's group order goes to everybody, those that still fight somebody else too (ai-captain-kills.j). */
    bool const home = loss->last && loss->way != CTL_REMOVED && loss->way != CTL_GIVEN_UP;
    cstring_t const order = home ? "move" : "AImove";
    float const way = home ? CAPT_HOME : CAPT_GOAL;
    T_EQ(G_BotCaptainRetreating(&game.clients[CAPT_BOT].ps), home);
    T_ASSERT(loss->kept ? capt_issued(unit, "move", -300, 0) : capt_issued(unit, order, way, 0));
    T_ASSERT(capt_issued(peer, order, way, 0) && capt_issued(independent, order, way, 0));
}

TEST(wc3_captain_loss, resume_route) { ctl_loss(&MAKE(ctlLoss_t, .events = CTL_ENDED CTL_THERE CTL_ON)); }
TEST(wc3_captain_loss, cleared_goal) { ctl_loss(&MAKE(ctlLoss_t, .last = true, .events = CTL_ENDED CTL_THERE CTL_AWAY)); }

/* 1.29.2's members report an enemy that is taken off the map, turns invulnerable or is given up just as they do a dead one
 * (ai-captain-creeps.j, scenes 9 and 10; ai-captain-fight.j, scenes 7 and 9). Ours heard only the group's order. */
TEST(wc3_captain_loss, removed) {
    ctl_loss(&MAKE(ctlLoss_t, .way = CTL_REMOVED, .last = true, .events = CTL_ENDED CTL_THERE CTL_ON));
}
TEST(wc3_captain_loss, invulnerable) {
    ctl_loss(&MAKE(ctlLoss_t, .way = CTL_INVULNERABLE, .last = true, .events = CTL_ENDED CTL_THERE CTL_AWAY));
}
TEST(wc3_captain_loss, given_up) {
    ctl_loss(&MAKE(ctlLoss_t, .way = CTL_GIVEN_UP, .last = true, .events = CTL_ENDED CTL_THERE CTL_ON));
}

/* The listener sends the member somewhere else. The group's AImove overrides that, its "move" home does not (1.29.2,
 * ai-captain-replaced.j, scenes 2 to 5). */
TEST(wc3_captain_loss, replace_resume) {
    ctl_loss(&MAKE(ctlLoss_t, .redirect = 851974, .events = CTL_ENDED CTL_AWAY CTL_ON));
}
TEST(wc3_captain_loss, replace_home) {
    ctl_loss(&MAKE(ctlLoss_t, .last = true, .redirect = 851974, .events = CTL_ENDED CTL_AWAY, .kept = true));
}
TEST(wc3_captain_loss, replace_point) {
    ctl_loss(&MAKE(ctlLoss_t, .redirect = 851983, .events = CTL_ENDED CTL_THERE CTL_AWAY CTL_ON));
}
TEST(wc3_captain_loss, replace_point_home) {
    ctl_loss(&MAKE(ctlLoss_t, .last = true, .redirect = 851983, .events = CTL_ENDED CTL_THERE CTL_AWAY, .kept = true));
}

/* A script's own order at the enemy reports nothing here, and the group's order takes the member along like the others. */
TEST(wc3_captain_loss, direct_order) { ctl_loss(&MAKE(ctlLoss_t, .direct = true, .events = CTL_ON)); }
TEST(wc3_captain_loss, direct_replacement) {
    ctl_loss(&MAKE(ctlLoss_t, .direct = true, .redirect = 851988, .events = CTL_ON CTL_AWAY, .kept = true));
}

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
