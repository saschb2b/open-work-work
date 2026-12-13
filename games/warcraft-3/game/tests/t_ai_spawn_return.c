/* #1181. Without a melee script a blocked computer move gives one attack-move back to the spawn
 * point, followed by two arrival events. Removing the guard leaves only the blocked-move event. */
#ifdef BZ_TESTS
#include "test.h"
#include "guard_terrain.h"

void reset_entities(void);
void setup_test_world(void);
bool run_test_jass(cstring_t src);

#define SR_PLAYER 2 // Computer slot

static void sr_move(bool remove_guard, bool blocked, bool script, bool paused) {
    player_t *player = &game.clients[SR_PLAYER].ps;
    reset_entities();
    setup_test_world();
    guard_terrain();
    level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[SR_PLAYER].playerType = kPlayerTypeComputer;
    game.clients[SR_PLAYER].jass.controller = 1;
    player->number = SR_PLAYER;
    T_ASSERT(run_test_jass("function main takes nothing returns nothing\nendfunction\n"));
    if (script) {
        T_ASSERT(G_BotStart(player, "test_idle.ai", BOT_MELEE));
        G_BotSetCaptainHome(player, 2, 256, 288);
        G_BotPause(SR_PLAYER, paused);
    }
    level.started = level.scriptsStarted = true;
    edict_t *unit = unit_create(SR_PLAYER, MAKEFOURCC('h','f','o','o'), &MAKE(vec2_t, -1500, 500), 270);
    vec2_t start = unit->s.origin2;
    if (remove_guard) G_BotRemoveGuardPosition(unit);
    uint32_t first = level.events.write, guards = 0, attacks = 0, walks = 0;
    vec2_t point = blocked ? MAKE(vec2_t, -998, 426) : MAKE(vec2_t, -1300, 200);
    T_ASSERT(unit_issueorder(unit, "move", &point));
    while (level.time < 7000) {
        level.time += FRAMETIME;
        globals.RunFrame();
        for (; first < level.events.write; ++first) {
            gameEvent_t const *event = G_QueuedEvent(first);
            if (event->edict != unit) continue;
            if (event->type == EVENT_PLAYER_UNIT_ISSUED_ORDER && event->value == 851974) ++guards;
            if (event->type == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER && event->value == (int32_t)G_OrderId("move")) ++walks;
            if (event->type != EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER || event->value != (int32_t)G_OrderId("attack")) continue;
            T_EQ(guards, 1u);
            ++attacks;
            T_FEQ(event->point.x, start.x, 0.1f);
            T_FEQ(event->point.y, start.y, 0.1f);
        }
    }
    bool const returns = blocked && !remove_guard && !script;
    T_EQ(attacks, returns ? 1u : 0u);
    T_EQ(walks, script && !paused ? 1u : 0u);
    if (!script) T_EQ(guards, returns ? 3u : blocked ? 1u : 0u);
    if (paused) T_EQ(guards, 0u);
    if (returns) {
        T_ASSERT(Vector2_distance(&unit->s.origin2, &start) < 40);
        T_EQ(G_GetCurrentOrderId(unit), 0u);
    }
    G_BotStop(SR_PLAYER);
    game.clients[SR_PLAYER].jass.controller = 0;
    reset_entities();
}

TEST(wc3_ai_spawn_return, attack_back_once_and_publish_arrival_pair) { sr_move(false, true, false, false); }
TEST(wc3_ai_spawn_return, removed_guard_stays_at_the_trees) { sr_move(true, true, false, false); }
TEST(wc3_ai_spawn_return, clear_ground_stays_put) { sr_move(false, false, false, false); }
TEST(wc3_ai_spawn_return, running_script_keeps_the_captain_walk) { sr_move(false, true, true, false); }
TEST(wc3_ai_spawn_return, paused_script_never_uses_the_spawn_return) { sr_move(false, true, true, true); }
#endif
