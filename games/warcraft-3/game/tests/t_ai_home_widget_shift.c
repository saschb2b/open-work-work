/* #1165. 1.29.2 on Plunder Isle at S = (-3520,-5632), home (-320,-224), Footmen walking in from S + (1500,500)
 * (widgetreleaseb, widgetcrowdfarmb, widgetspotlateb, widgetlog*): the walk target left the home only on an AImove pass
 * that found a building on it, and went to the placement search's free cell from the home, (-336,-272) for a Farm at
 * (-320,-192). Without that pass (a Farm alone), or without a building (Footmen around the home) it stayed, and once
 * moved it stayed after the Farm went. Here the home is (256,288), so the Farm stands at (256,320) and the widget
 * goes to (240,240), the same cells shifted. */
#ifdef BZ_TESTS
#include "test.h"
#include "guard_terrain.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void unit_stand(edict_t *self);

#define HWS_PLAYER 2 // Player slot running the AI

static void hws_begin(void) {
    static UnitAbilities_t const gold = { .abilList = "Agld" };
    reset_entities();
    setup_test_world();
    guard_terrain();
    level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[HWS_PLAYER].playerType = kPlayerTypeComputer;
    game.clients[HWS_PLAYER].jass.controller = 1;
    game.clients[HWS_PLAYER].ps.number = HWS_PLAYER;
    edict_t *hall = alloc_test_unit(MAKEFOURCC('h','t','o','w'), 0, 0);
    hall->s.player = HWS_PLAYER;
    hall->svflags |= SVF_MONSTER;
    hall->stand = unit_stand;
    hall->script_unit_types |= 1u << WC3_UNIT_TYPE_TOWNHALL;
    edict_t *mine = alloc_test_unit(MAKEFOURCC('n','g','o','l'), 512, 576);
    mine->s.player = PLAYER_NEUTRAL_PASSIVE;
    mine->svflags |= SVF_MONSTER;
    mine->data.UnitAbilities = &gold;
    mine->resources = 10000;
    T_ASSERT(G_BotStart(&game.clients[HWS_PLAYER].ps, "test_idle.ai", BOT_MELEE));
}

static void hws_end(void) {
    G_BotStop(HWS_PLAYER);
    game.clients[HWS_PLAYER].jass.controller = 0;
    reset_entities();
}

/* A Farm (UnitBalance collision 72) standing at x,y. */
static edict_t *hws_farm(float x, float y) {
    edict_t *farm = alloc_test_unit(MAKEFOURCC('h','h','o','u'), x, y);
    farm->s.player = HWS_PLAYER;
    farm->s.flags |= EF_BUILDING;
    farm->svflags |= SVF_MONSTER;
    farm->collision = 72;
    farm->s.model = 1; /* a model: the search passes over a hollow edict */
    gi.LinkEntity(farm);
    return farm;
}

/* A new Footman walking home from the west; checks the widget its walk targets. */
static edict_t *hws_walker(float x, float y) {
    edict_t *unit = unit_create(HWS_PLAYER, MAKEFOURCC('h','f','o','o'), &MAKE(vec2_t, -300, 288), 270);
    edict_t const *widget = G_GetIssuedOrderTarget(unit);
    T_ASSERT(widget);
    if (widget) {
        T_FEQ(widget->s.origin2.x, x, 0.1f);
        T_FEQ(widget->s.origin2.y, y, 0.1f);
    }
    return unit;
}

static void hws_gather(edict_t *unit, bool aimove) {
    G_BotGatherHome(&level.bots[HWS_PLAYER]);
    T_EQ(G_GetCurrentOrderId(unit) == G_OrderId("AImove"), aimove);
}

TEST(wc3_ai_home_widget_shift, an_aimove_pass_moves_the_widget_off_a_farm) {
    hws_begin();
    edict_t *unit = hws_walker(256, 288);
    hws_farm(256, 320);
    hws_walker(256, 288); /* the Farm alone leaves it */
    hws_gather(unit, true);
    hws_walker(240, 240);
    hws_end();
}

TEST(wc3_ai_home_widget_shift, the_moved_widget_stays_when_the_farm_goes) {
    hws_begin();
    edict_t *unit = hws_walker(256, 288), *farm = hws_farm(256, 320);
    hws_gather(unit, true);
    G_FreeEdict(farm);
    level.time += 1000;
    unit = hws_walker(240, 240);
    hws_gather(unit, true);
    hws_walker(240, 240);
    hws_end();
}

/* widgetlogfoot4b and widgetcrowdb: units at the home and an AImove pass, no building: the target stayed. */
TEST(wc3_ai_home_widget_shift, units_at_the_home_leave_the_widget) {
    hws_begin();
    edict_t *unit = hws_walker(256, 288), *guard = unit_create(HWS_PLAYER, MAKEFOURCC('h','f','o','o'), &MAKE(vec2_t, 256, 288), 270);
    T_FEQ(guard->s.origin2.x, 256, 0.1f);
    hws_gather(unit, true);
    hws_walker(256, 288);
    hws_end();
}
#endif
