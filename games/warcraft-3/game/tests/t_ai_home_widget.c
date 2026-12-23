/* #1165. Plunder Isle with the Undead starting workers in place, or moved out before the AI starts.
 * The target order uses a free cell chosen at startup. AImove keeps the hall and mine midpoint. */
#ifdef BZ_TESTS
#include "test.h"
#include "guard_terrain.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void unit_stand(edict_t *self);

#define HW_PLAYER 2 // Player slot running the probe AI

static void hw_workers(void) {
    static vec2_t const workers[] = {{257, 304}, {341, 304}, {299, 368}};
    FOR_LOOP(i, sizeof(workers) / sizeof(*workers)) {
        edict_t *worker = alloc_test_unit(MAKEFOURCC('u','a','c','o'), workers[i].x, workers[i].y);
        worker->s.player = HW_PLAYER;
        worker->svflags |= SVF_MONSTER;
        worker->s.model = 1;
        worker->collision = 16;
        gi.LinkEntity(worker);
    }
}

static void hw_run(bool before) {
    static UnitAbilities_t const gold = { .abilList = "Agld" };
    reset_entities();
    setup_test_world();
    guard_terrain();
    level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[HW_PLAYER].playerType = kPlayerTypeComputer;
    game.clients[HW_PLAYER].jass.controller = 1;
    game.clients[HW_PLAYER].ps.number = HW_PLAYER;
    edict_t *hall = alloc_test_unit(MAKEFOURCC('h','t','o','w'), 0, 0);
    hall->s.player = HW_PLAYER;
    hall->svflags |= SVF_MONSTER;
    hall->stand = unit_stand;
    hall->script_unit_types |= 1u << WC3_UNIT_TYPE_TOWNHALL;
    edict_t *mine = alloc_test_unit(MAKEFOURCC('n','g','o','l'), 512, 576);
    mine->s.player = PLAYER_NEUTRAL_PASSIVE;
    mine->svflags |= SVF_MONSTER;
    mine->data.UnitAbilities = &gold;
    mine->resources = 10000;
    if (before) hw_workers();
    T_ASSERT(G_BotStart(&game.clients[HW_PLAYER].ps, "test_idle.ai", BOT_MELEE));
    if (!before) hw_workers();
    edict_t *unit = unit_create(HW_PLAYER, MAKEFOURCC('h','f','o','o'), &MAKE(vec2_t, -300, 288), 270);
    edict_t const *widget = G_GetIssuedOrderTarget(unit);
    T_ASSERT(widget);
    if (widget) {
        T_FEQ(widget->s.origin2.x, before ? 240 : 256, 0.1f);
        T_FEQ(widget->s.origin2.y, before ? 336 : 288, 0.1f);
    }
    G_BotGatherHome(&level.bots[HW_PLAYER]);
    vec2_t point;
    T_EQ(G_GetCurrentOrderId(unit), G_OrderId("AImove"));
    T_ASSERT(G_GetIssuedOrderPoint(unit, &point));
    T_FEQ(point.x, 256, 0.1f);
    T_FEQ(point.y, 288, 0.1f);
    G_BotStop(HW_PLAYER);
    game.clients[HW_PLAYER].jass.controller = 0;
    reset_entities();
}

TEST(wc3_ai_home_widget, occupied_at_start_moves_only_the_widget) { hw_run(true); }
TEST(wc3_ai_home_widget, occupied_later_keeps_the_original_widget) { hw_run(false); }
#endif
