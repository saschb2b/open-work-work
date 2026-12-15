#ifdef BZ_TESTS
#include "t_ai_cast_boulder.h"
#include "t_utils.h"
#include "guard_terrain.h"

/* unarmed-owner.j swaps the owners of the same disarmed Hero. Both callbacks see the flight. */
static void gho_hit(bool computer, bool blocked) {
    static UnitData_t const data = { .canFlee = true };
    static UnitBalance_t const hero = { .strength = 26 };
    reset_entities();
    setup_test_world();
    guard_terrain();
    level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = computer ? kPlayerTypeComputer : kPlayerTypeHuman;
    game.clients[1].ps.number = 1;
    game.clients[1].jass.controller = computer;
    T_ASSERT(run_test_jass(
        "globals\n"
        " integer point = 0\n"
        " integer seen = 0\n"
        "endglobals\n"
        "function issued takes nothing returns nothing\n"
        " set point = GetIssuedOrderId()\n"
        "endfunction\n"
        "function hit takes nothing returns nothing\n"
        " if point == GetUnitCurrentOrder(GetTriggerUnit()) then\n"
        "  set seen = point\n"
        " endif\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        " local trigger t = CreateTrigger()\n"
        " local unit u = CreateUnit(Player(1), 'hfoo', 100., 0., 0.)\n"
        " call UnitRemoveAbility(u, 'Aatk')\n"
        " call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)\n"
        " call TriggerAddAction(t, function issued)\n"
        " set t = CreateTrigger()\n"
        " call TriggerRegisterUnitEvent(t, u, EVENT_UNIT_DAMAGED)\n"
        " call TriggerAddAction(t, function hit)\n"
        "endfunction\n"
        "function check takes nothing returns nothing\n"
        " call BJassAssert(seen != 0 and seen == point, \"flight before damage\")\n"
        "endfunction\n"));
    edict_t *u = NULL;
    FILTER_EDICTS(e, e->inuse && e->class_id == FS_SLKKey("hfoo")) u = e;
    T_NOT_NULL(u);
    if (!u) return;
    u->data.UnitData = &data;
    u->data.UnitBalance = &hero;
    u->targtype = TARG_GROUND;
    u->health.value = u->health.max_value = 420;
    edict_t *src = boulder_unit("hfoo", 0, 10);
    if (blocked) {
        u->s.origin2 = MAKE(vec2_t, -1188, 426);
        src->s.origin2 = MAKE(vec2_t, -1278, 426);
    }
    S_ResolveAttackHit(src, u, 10);
    vec2_t point = { 0 };
    T_ASSERT(u->health.value < 420);
    T_ASSERT(G_GetIssuedOrderPoint(u, &point));
    T_EQ(G_GetCurrentOrderId(u), G_OrderId(computer ? "move" : "attack"));
    T_FEQ(point.x, u->s.origin2.x + (computer ? 190 : 300), .01f);
    jass_callbyname(level.vm, "check", false);
    T_ASSERT(!jass_rterror_pending(level.vm));
    if (computer && G_GetCurrentOrderId(u) == G_OrderId("move")) {
        if (blocked) G_EndCurrentOrder(u);
        else {
            u->s.origin2 = point;
            u->currentmove->think(u);
        }
        G_BotReturnToSpawn(&level.bots[1]);
        T_EQ(G_GetCurrentOrderId(u), 0u);
    }
    G_BotStop(1);
    game.clients[1].jass.controller = 0;
    reset_entities();
}

TEST(wc3_guard_hit_order, computer_hero) { gho_hit(true, false); }
TEST(wc3_guard_hit_order, blocked_hero) { gho_hit(true, true); }
TEST(wc3_guard_hit_order, human_hero) { gho_hit(false, false); }
#endif
