/* #1170. The Peasant's two guard assignments both order a harvest, independently of the melee script. */
#ifdef BZ_TESTS
#include "test.h"
#include "../g_local.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void unit_stand(edict_t *self);

#define WR_PLAYER 2 // Computer slot
#define WR_PEASANT MAKEFOURCC('h','p','e','a')

static edict_t *wr_begin(bool ai, bool gold) {
    static UnitAbilities_t const deposit = { .abilList = "Agld" };
    static UnitAbilities_t const gather = { .abilList = "Ahar" };
    reset_entities();
    setup_test_world();
    level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[WR_PLAYER].playerType = kPlayerTypeComputer;
    game.clients[WR_PLAYER].jass.controller = 1;
    game.clients[WR_PLAYER].ps.number = WR_PLAYER;
    edict_t *hall = alloc_test_unit(MAKEFOURCC('h','t','o','w'), 0, 0);
    hall->s.player = WR_PLAYER;
    hall->svflags |= SVF_MONSTER;
    hall->stand = unit_stand;
    hall->script_unit_types |= 1u << WC3_UNIT_TYPE_TOWNHALL;
    if (gold) {
        edict_t *mine = alloc_test_unit(MAKEFOURCC('n','g','o','l'), 512, 576);
        mine->s.player = PLAYER_NEUTRAL_PASSIVE;
        mine->svflags |= SVF_MONSTER;
        mine->data.UnitAbilities = &deposit;
        mine->resources = 10000;
    }
    if (ai) T_ASSERT(G_BotStart(&game.clients[WR_PLAYER].ps, "test_idle.ai", BOT_MELEE));
    edict_t *worker = unit_create(WR_PLAYER, WR_PEASANT, &MAKE(vec2_t, -768, 0), 270);
    worker->data.UnitAbilities = &gather;
    worker->script_unit_types |= 1u << WC3_UNIT_TYPE_PEON;
    return worker;
}

static void wr_end(void) {
    G_BotStop(WR_PLAYER);
    game.clients[WR_PLAYER].jass.controller = 0;
    reset_entities();
}

static void wr_check(edict_t *worker, bool removed, bool gold) {
    uint32_t const ids[] = {851972, 851974, 852018, 851972, 851974, 852018};
    uint32_t next = removed ? 1 : 0;
    uint32_t from = level.events.write;
    G_BotRecycleGuardPosition(worker);
    for (uint32_t i = from; i < level.events.write; ++i) {
        gameEvent_t const *event = G_QueuedEvent(i);
        if (event->edict != worker || (event->type != EVENT_PLAYER_UNIT_ISSUED_ORDER &&
            event->type != EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER)) continue;
        T_ASSERT(next < 6);
        if (next < 6) T_EQ((uint32_t)event->value, ids[next]);
        ++next;
        if (!gold && (next == 2 || next == 5)) ++next;
    }
    T_EQ(next, 6u);
    T_EQ(ARRAY_COUNT(level.bots[WR_PLAYER].homing), 0u);
    if (gold) {
        T_EQ(G_GetCurrentOrderId(worker), G_OrderId("harvest"));
        T_EQ(G_GetIssuedOrderTarget(worker), G_BotTownMine(&game.clients[WR_PLAYER].ps, 0));
    }
}

TEST(wc3_ai_worker_recycle, reassigns_gold_without_a_script) {
    edict_t *worker = wr_begin(false, true);
    wr_check(worker, false, true);
    G_BotRemoveGuardPosition(worker);
    wr_check(worker, true, true);
    wr_end();
}

TEST(wc3_ai_worker_recycle, reassigns_gold_with_a_script) {
    edict_t *worker = wr_begin(true, true);
    T_ASSERT(unit_issueimmediateorder(worker, "stop"));
    wr_check(worker, false, true);
    wr_end();
}

TEST(wc3_ai_worker_recycle, no_mine_leaves_two_guard_orders) {
    edict_t *worker = wr_begin(false, false);
    wr_check(worker, false, false);
    wr_end();
}

TEST(wc3_ai_worker_recycle, a_reused_slot_has_a_fresh_guard) {
    edict_t *worker = wr_begin(false, true);
    G_BotRemoveGuardPosition(worker);
    ++worker->spawn_time;
    wr_check(worker, false, true);
    wr_end();
}

TEST(wc3_ai_worker_recycle, stopping_the_bot_clears_removal_even_without_a_script) {
    edict_t *worker = wr_begin(false, true);
    G_BotRemoveGuardPosition(worker);
    G_BotStop(WR_PLAYER);
    wr_check(worker, false, true);
    wr_end();
}

TEST(wc3_ai_worker_recycle, loading_the_same_worker_clears_a_later_removal) {
    cstring_t path = Test_TempPath("worker-recycle.bin");
    edict_t *worker = wr_begin(false, false);
    uint32_t spawn = worker->spawn_time;
    T_ASSERT(WriteGame(path));
    G_BotRemoveGuardPosition(worker);
    T_ASSERT(ReadGame(path));
    T_EQ(worker->spawn_time, spawn);
    wr_check(worker, false, false);
    remove(path);
    wr_end();
}
#endif
