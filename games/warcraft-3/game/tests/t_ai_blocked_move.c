/* 1.29.2 Plunder Isle #1164. The blocked move itself publishes 851974 for a creep or computer.
 * Only the AI with an active guard follows it with a new walk home. */
#ifdef BZ_TESTS
#include "test.h"
#include "guard_terrain.h"

void reset_entities(void);
void setup_test_world(void);
bool run_test_jass(cstring_t src);

#define BM_COMPUTER 2 // Player slot running the probe
#define BM_FOOTMAN MAKEFOURCC('h','f','o','o')

static void bm_run(uint32_t owner, bool ai, bool remove, bool blocked) {
    player_t *player = &game.clients[BM_COMPUTER].ps;
    reset_entities();
    setup_test_world();
    guard_terrain();
    level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[BM_COMPUTER].playerType = kPlayerTypeComputer;
    game.clients[BM_COMPUTER].jass.controller = 1;
    player->number = BM_COMPUTER;
    T_ASSERT(run_test_jass("function main takes nothing returns nothing\nendfunction\n"));
    if (ai) {
        T_ASSERT(G_BotStart(player, "test_idle.ai", BOT_MELEE));
        G_BotSetCaptainHome(player, 2, 256, 288);
    }
    level.started = level.scriptsStarted = true;
    edict_t *unit = unit_create(owner, BM_FOOTMAN, &MAKE(vec2_t, -1500, 500), 270);
    if (remove) G_BotRemoveGuardPosition(unit);
    uint32_t first = level.events.write, guards = 0, walks = 0;
    vec2_t point = blocked ? MAKE(vec2_t, -998, 426) : MAKE(vec2_t, -1300, 200);
    T_ASSERT(unit_issueorder(unit, "move", &point));
    while (level.time < 4000) {
        level.time += FRAMETIME;
        globals.RunFrame();
        for (; first < level.events.write; ++first) {
            gameEvent_t const *event = G_QueuedEvent(first);
            if (event->edict != unit) continue;
            guards += event->type == EVENT_PLAYER_UNIT_ISSUED_ORDER && event->value == 851974;
            walks += event->type == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER && event->value == (int32_t)G_OrderId("move");
        }
    }
    T_EQ(guards, blocked && owner != 0 ? 1u : 0u);
    T_EQ(walks, blocked && ai && !remove ? 1u : 0u);
    if (ai) G_BotStop(BM_COMPUTER);
    game.clients[BM_COMPUTER].jass.controller = 0;
    reset_entities();
}

TEST(wc3_ai_blocked_move, removed_guard_publishes_only_for_trees) {
    bm_run(BM_COMPUTER, true, true, false);
    bm_run(BM_COMPUTER, true, true, true);
}

TEST(wc3_ai_blocked_move, active_guard_publishes_one_pair) {
    bm_run(BM_COMPUTER, true, false, true);
}

TEST(wc3_ai_blocked_move, creep_publishes_only_for_trees) {
    bm_run(PLAYER_NEUTRAL_AGGRESSIVE, false, false, false);
    bm_run(PLAYER_NEUTRAL_AGGRESSIVE, false, false, true);
}

TEST(wc3_ai_blocked_move, user_never_publishes_guard) {
    bm_run(0, false, false, true);
}

TEST(wc3_ai_blocked_move, computer_without_script) {
    bm_run(BM_COMPUTER, false, false, true);
}
#endif
