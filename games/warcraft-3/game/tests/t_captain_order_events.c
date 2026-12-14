#ifdef BZ_TESTS

/* #1623: the attack captain's own orders fire issued-order events. 1.29.2, measured on the Plunder Isle walkback kit
 * (docs/games/warcraft-3/player-ai-captain-measured.md, "Order events"): a trigger on Player 2's issued point orders
 * saw `AImove` (851988) to the CaptainAttack goal for each member, and `move` (851986) home when the captain
 * retreated or its goal was cleared. Ours fired none of them, and the members' current order still read `move`. */

#include "test.h"
#include "t_captain_fixture.h"

#define COE_FRAMES 600 // frames; 60 s, past the retreat and the cleared goal
#define COE_WEAK 30.0f // hit points; a foe that dies to the first blows, so the goal clears early

/* Whether every member fired a point order event of `order` at a point within 150 of `x` (on y = 0) since queue index
 * `from`: the members' own spots differ, but each walks toward that point. */
static bool coe_fired(botCaptain_t const *captain, uint32_t from, cstring_t order, float x) {
    FOR_EACH_ARRAY(edict_t *, member, captain->units) {
        bool found = false;
        for (uint32_t i = from; i < level.events.write && !found; i++) {
            gameEvent_t const *evt = G_QueuedEvent(i);
            found = evt->edict == *member && evt->type == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER &&
                evt->value == (int32_t)G_OrderId(order) && fabsf(evt->point.x - x) < 150.0f;
        }
        if (!found) return false;
    }
    return true;
}

/* CaptainAttack issues each member AImove to the goal, as its current order too. */
TEST(wc3_captain_order_events, captain_attack_issues_aimove) {
    botCaptain_t *captain = level.bots[CAPT_BOT].captains + BOT_CAPTAIN_ATTACK;
    uint32_t from;
    reset_entities();
    setup_test_world();
    from = level.events.write;
    capt_attack();
    T_ASSERT(coe_fired(captain, from, "AImove", CAPT_GOAL));
    T_EQ(G_GetIssuedOrderId(captain->units[0]), G_OrderId("AImove"));
}

/* An outnumbered captain's retreat issues each member a move home. */
TEST(wc3_captain_order_events, retreat_issues_move_home) {
    botCaptain_t *captain = level.bots[CAPT_BOT].captains + BOT_CAPTAIN_ATTACK;
    uint32_t from = 0;
    reset_entities();
    setup_test_world();
    FOR_LOOP(i, 12) capt_unit(CAPT_GOAL + 40.0f * (i % 4), -60.0f + 40.0f * (i / 4), CAPT_FOE);
    capt_attack();
    FOR_LOOP(frame, COE_FRAMES) {
        from = level.events.write;
        capt_frame();
        if (captain->state == BOT_CAPTAIN_RETREATING) break;
    }
    T_EQ(captain->state, BOT_CAPTAIN_RETREATING);
    T_ASSERT(coe_fired(captain, from, "move", CAPT_HOME));
}

/* A cleared goal sends the group home with a move each. */
TEST(wc3_captain_order_events, cleared_goal_issues_move_home) {
    botCaptain_t *captain = level.bots[CAPT_BOT].captains + BOT_CAPTAIN_ATTACK;
    edict_t *foe;
    uint32_t from = 0;
    reset_entities();
    setup_test_world();
    foe = capt_unit(CAPT_GOAL, 0, CAPT_FOE);
    foe->health.value = COE_WEAK;
    capt_attack();
    FOR_LOOP(frame, COE_FRAMES) {
        from = level.events.write;
        capt_frame();
        if (foe->health.value <= 0) break;
    }
    T_ASSERT(foe->health.value <= 0);
    T_ASSERT(coe_fired(captain, from, "move", CAPT_HOME));
}
#endif
