#ifdef BZ_TESTS
#include "t_ai_cast_boulder.h"
#include "t_utils.h"
#include "guard_terrain.h"

/* #2014. The Shade flees the attacker, then attack-moves to its guard point. */
static void gf_hit(float range, bool armed, bool removed, bool replace) {
    static UnitData_t const data = { .canFlee = true };
    reset_entities();
    setup_test_world();
    guard_terrain();
    level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeComputer;
    game.clients[1].ps.number = 1;
    game.clients[1].jass.controller = 1;
    T_ASSERT(run_test_jass("function main takes nothing returns nothing\nendfunction\n"));
    edict_t *src = boulder_unit("odoc", 0, -400), *u = boulder_unit("ushd", 1, 100);
    src->unit_state->attack1.range = range;
    u->data.UnitData = &data;
    if (!armed) u->data.UnitWeapons = NULL, u->unit_state->attack1.type = ATK_NONE;
    G_CreepGuardInit(u);
    G_BotUnitReady(u);
    if (removed) G_BotRemoveGuardPosition(u);
    T_ASSERT(S_AttackFleeHit(u, src));
    vec2_t point = { 0 };
    T_ASSERT(G_GetIssuedOrderPoint(u, &point));
    T_EQ(G_GetCurrentOrderId(u), G_OrderId(removed ? "attack" : "move"));
    T_FEQ(point.x, removed ? 400 : 200 + range, .01f);
    if (!removed && G_GetCurrentOrderId(u) == G_OrderId("move")) {
        G_BotReturnToSpawn(&level.bots[1]);
        if (replace) T_ASSERT(unit_issueorder(u, "move", &MAKE(vec2_t, 450, 0)));
        u->s.origin2 = u->goalentity->s.origin2;
        u->currentmove->think(u);
        G_BotReturnToSpawn(&level.bots[1]);
        T_EQ(G_GetCurrentOrderId(u), replace ? 0u : G_OrderId("attack"));
        if (!replace) {
            T_ASSERT(G_GetIssuedOrderPoint(u, &point));
            T_FEQ(point.x, 100, .01f);
        }
    }
    G_BotStop(1);
    game.clients[1].jass.controller = 0;
    reset_entities();
}

TEST(wc3_guard_flight, tower) { gf_hit(700, false, false, false); }
TEST(wc3_guard_flight, doctor) { gf_hit(600, false, false, false); }
TEST(wc3_guard_flight, footman) { gf_hit(90, false, false, false); }
TEST(wc3_guard_flight, replacement_move) { gf_hit(400, false, false, true); }
TEST(wc3_guard_flight, removed_guard) { gf_hit(600, false, true, false); }
/* #2139. So does an armed guard whose attacker its weapon cannot hurt (creep-flee.j). It ran 300 under an Attack order. */
TEST(wc3_guard_flight, armed_guard) { gf_hit(90, true, false, false); }
#endif
