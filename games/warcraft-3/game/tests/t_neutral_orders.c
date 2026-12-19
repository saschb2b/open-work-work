#ifdef BZ_TESTS
/* #3097: IssueNeutral*Order on units that are no shop. 1.29.2 (tools/parity/probes/neutral-table.j, neutral-orders.j)
 * carries the order out as the plain native does, for a unit of anybody; a stranger's unit refuses its plain commands
 * without a target, its rally point and its production. The engine took a shop's sale and the Tavern's awaken alone and
 * answered false to the rest. */
#include "t_utils.h"
#include "../g_local.h"
#include "../units/neutral_order.h"

#define NOR_STRANGER 1 // player number; gives the orders and owns none of the units
#define NOR_HOLD 851993 // order id; "holdposition"
#define NOR_STOP 851972 // order id; "stop"
#define NOR_MOVE 851986 // order id; "move"
#define NOR_ATTACK 851983 // order id; "attack"
#define NOR_SMART 851971 // order id; "smart"
#define NOR_RALLY 851980 // order id; "setrally"
#define NOR_HARVEST 852018 // order id; "harvest"

static edict_t *nor_unit(uint32_t class_id, UnitProfile_t const *profile) {
    static UnitWeapons_t const weapons = { .attacksEnabled = 1 };
    edict_t *unit = alloc_test_unit(class_id, 0.0f, 0.0f);
    unit->s.player = 0;
    unit->svflags |= SVF_MONSTER;
    unit->data.UnitWeapons = &weapons;
    unit->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = WPN_NORMAL, .damageBase = 10, .range = 100.0f,
        .targetsAllowed = WC3_TARGET_FLAG_GROUND);
    if (profile) unit->data.UnitProfile = profile;
    return unit;
}

static uint32_t nor_forms(uint32_t player, edict_t *unit, uint32_t id) {
    uint32_t forms = 0;
    for (uint32_t form = NEUTRAL_ORDER_IMMEDIATE; form <= NEUTRAL_ORDER_TARGET; form <<= 1)
        if (G_NeutralMayOrder(player, unit, id, (neutralOrderForm_t)form)) forms |= form;
    return forms;
}

TEST(wc3_neutral_orders, what_a_strangers_unit_refuses) {
    static UnitProfile_t const barracks = { .trains = "hfoo", .researches = "Rhde" };
    uint32_t const point = NEUTRAL_ORDER_POINT, target = NEUTRAL_ORDER_TARGET, all = NEUTRAL_ORDER_IMMEDIATE | point | target;
    reset_entities();
    setup_test_world();
    memset(level.alliances, 0, sizeof(level.alliances));
    edict_t *unit = nor_unit(MAKEFOURCC('h','f','o','o'), NULL);
    T_EQ(nor_forms(NOR_STRANGER, unit, NOR_STOP), all);
    T_EQ(nor_forms(NOR_STRANGER, unit, NOR_HARVEST), all); /* an ability's order, with or without a target */
    T_EQ(nor_forms(NOR_STRANGER, unit, NOR_MOVE), point | target);
    T_EQ(nor_forms(NOR_STRANGER, unit, NOR_ATTACK), point | target);
    T_EQ(nor_forms(NOR_STRANGER, unit, NOR_HOLD), point | target);
    T_EQ(nor_forms(NOR_STRANGER, unit, 851990), point | target); /* patrol */
    T_EQ(nor_forms(NOR_STRANGER, unit, 851994), point | target); /* build */
    T_EQ(nor_forms(NOR_STRANGER, unit, NOR_SMART), NEUTRAL_ORDER_IMMEDIATE | target);
    T_EQ(nor_forms(NOR_STRANGER, unit, 851970), NEUTRAL_ORDER_IMMEDIATE);
    T_EQ(nor_forms(NOR_STRANGER, unit, 851975), point | target);
    unit->unit_state->attack1 = MAKE(unitAttack_t, 0);
    T_EQ(nor_forms(NOR_STRANGER, unit, NOR_ATTACK), 0); /* unarmed, its owner's "attack" is a walk */
    T_EQ(nor_forms(NOR_STRANGER, nor_unit(MAKEFOURCC('H','p','a','l'), NULL), 851975), all);
    edict_t *building = nor_unit(MAKEFOURCC('h','b','a','r'), &barracks);
    building->s.flags |= EF_BUILDING;
    T_EQ(nor_forms(NOR_STRANGER, building, NOR_RALLY), 0);
    T_EQ(nor_forms(NOR_STRANGER, building, NOR_SMART), NEUTRAL_ORDER_IMMEDIATE);
    T_ASSERT(!G_NeutralMayOrder(NOR_STRANGER, building, MAKEFOURCC('h','f','o','o'), NEUTRAL_ORDER_IMMEDIATE));
    T_ASSERT(!G_NeutralMayOrder(NOR_STRANGER, building, MAKEFOURCC('R','h','d','e'), NEUTRAL_ORDER_IMMEDIATE));
    T_ASSERT(!G_NeutralMayOrder(NOR_STRANGER, NULL, NOR_STOP, NEUTRAL_ORDER_IMMEDIATE));
    /* Its owner, and a player it shares its control with, ally or not, give it every order. */
    T_EQ(nor_forms(0, building, NOR_RALLY), all);
    T_EQ(nor_forms(0, unit, NOR_HOLD), all);
    level.alliances[0][NOR_STRANGER] = 1u << ALLIANCE_SHARED_CONTROL;
    T_EQ(nor_forms(NOR_STRANGER, unit, NOR_HOLD), all);
    T_EQ(nor_forms(NOR_STRANGER, building, NOR_RALLY), all);
    level.alliances[0][NOR_STRANGER] = 0;
    reset_entities();
}

/* jass_callbyname only queues the function; jass_runevents runs it. A failed BJassAssert names itself. */
static void nor_call(cstring_t function) {
    jass_callbyname(level.vm, function, true);
    jass_runevents(level.vm);
    if (jass_rterror_pending(level.vm)) fprintf(stderr, "%s: %s\n", function, jass_rterror_message(level.vm));
    T_ASSERT(!jass_rterror_pending(level.vm));
}

/* The natives' answers, the events with the unit's owner, and where the units go. */
TEST(wc3_neutral_orders, the_natives_order_anybodys_unit) {
    static UnitProfile_t const worker = { .builds = "hbar" };
    reset_entities();
    setup_test_world();
    memset(level.alliances, 0, sizeof(level.alliances));
    T_ASSERT(run_test_jass(
        "globals\n  string seen = \"\"\n  unit foot = null\n  unit peon = null\nendglobals\n"
        "function Seen takes nothing returns nothing\n"
        "  set seen = seen + \" \" + I2S(GetIssuedOrderId()) + \"/\" + I2S(GetPlayerId(GetTriggerPlayer()))\n"
        "endfunction\n"
        "function Row takes boolean b, string want returns nothing\n"
        "  if b then\n    set seen = \"true\" + seen\n  else\n    set seen = \"false\" + seen\n  endif\n"
        "  call BJassAssert(seen == want, seen + \" for \" + want)\n"
        "  set seen = \"\"\n"
        "endfunction\n"
        "function orders takes nothing returns nothing\n"
        "  local player p = Player(1)\n"
        "  call Row(IssueNeutralPointOrder(p, foot, \"move\", 300.0, 0.0), \"true 851986/0\")\n"
        "  call Row(IssueNeutralImmediateOrder(p, foot, \"holdposition\"), \"false\")\n"
        "  call Row(IssueNeutralImmediateOrderById(p, foot, 851986), \"false\")\n"
        "  call BJassAssert(GetUnitCurrentOrder(foot) == 851986, \"refused orders leave the walk\")\n"
        "  call Row(IssueNeutralTargetOrder(p, foot, \"move\", peon), \"true 851986/0\")\n"
        "  call Row(IssueNeutralTargetOrderById(p, foot, 851986, peon), \"true 851986/0\")\n"
        "  call Row(IssueNeutralPointOrderById(p, foot, 851971, 300.0, 0.0), \"false\")\n"
        "  call Row(IssueNeutralImmediateOrder(p, foot, \"stop\"), \"true 851972/0\")\n"
        "  call Row(IssueNeutralImmediateOrder(Player(0), foot, \"holdposition\"), \"true 851993/0\")\n"
        "  call Row(IssueNeutralPointOrderById(Player(0), foot, 851971, 300.0, 0.0), \"false 851971/0\")\n"
        "  call Row(IssueNeutralImmediateOrderById(Player(0), foot, OrderId(\"holdposition\")), \"true 851993/0\")\n"
        "  call Row(IssueNeutralPointOrderById(Player(0), foot, OrderId(\"move\"), 320.0, 0.0), \"true 851986/0\")\n"
        "  call Row(IssueNeutralPointOrderById(null, foot, 851986, 300.0, 0.0), \"false\")\n"
        "  call Row(IssueNeutralImmediateOrderById(p, null, 851972), \"false\")\n"
        "endfunction\n"
        /* A building is a point order that answers false, whoever gives it, and the worker goes. */
        "function builds takes nothing returns nothing\n"
        "  call Row(IssueNeutralPointOrderById(Player(1), peon, 'hbar', 320.0, 320.0), \"false 1751277938/0\")\n"
        "  call BJassAssert(GetUnitCurrentOrder(peon) == 'hbar', \"the worker goes to build\")\n"
        "  call Row(IssueNeutralPointOrderById(Player(1), foot, 'hbar', 320.0, 320.0), \"false\")\n"
        "  call Row(IssuePointOrderById(peon, 'hbar', 320.0, 320.0), \"false 1751277938/0\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local trigger t = CreateTrigger()\n"
        "  call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)\n"
        "  call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)\n"
        "  call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)\n"
        "  call TriggerAddAction(t, function Seen)\n"
        "  set foot = CreateUnit(Player(0), 'hfoo', -300.0, 0.0, 0.0)\n"
        "  set peon = CreateUnit(Player(0), 'hpea', -300.0, 300.0, 0.0)\n"
        "  set seen = \"\"\n"
        "endfunction\n"));
    edict_t *peon = NULL;
    FILTER_EDICTS(ent, ent->inuse && ent->class_id == MAKEFOURCC('h','p','e','a')) peon = ent;
    T_NOT_NULL(peon);
    peon->data.UnitProfile = &worker;
    player_t *ps = &game.clients[0].ps;
    uint32_t const barracks = MAKEFOURCC('h','b','a','r');
    ps->stats[PLAYERSTATE_RESOURCE_GOLD] = 2 * G_UnitBalance(barracks)->goldCost;
    ps->stats[PLAYERSTATE_RESOURCE_LUMBER] = 2 * G_UnitBalance(barracks)->lumberCost;
    ps->stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = 100;
    nor_call("orders");
    nor_call("builds");
    reset_entities();
}
#endif
