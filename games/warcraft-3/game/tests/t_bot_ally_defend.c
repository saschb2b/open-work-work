/* #1627. A computer ally with SetDefendPlayer answers a hit on an allied building, measured in 1.29.2 with
 * tools/parity/probes/ally-defend.j (one scene per game): its gathered and idle home units get AImove to the attacker
 * on the frame of the hit, a hit on an allied unit gets nothing, a unit still walking home gets an attack at the
 * attacker on its gathering tick when the attacker is near enough to the home, and a unit that arrives issues an
 * attack where the attacker stands. Ours never answered. */
#ifdef BZ_TESTS
#include "test.h"
#include "guard_terrain.h"
#include "../skills/s_skills.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void unit_stand(edict_t *self);

#define BAD_BOT 2 // the computer ally's player slot
#define BAD_ALLY 1 // the attacked ally's player slot

static edict_t *bad_unit(uint32_t player, uint32_t class_id, float x, float y) {
    edict_t *unit = alloc_test_unit(class_id, x, y);
    unit->s.player = player;
    unit->svflags |= SVF_MONSTER;
    unit->health.value = 1000; /* survives the test's hits */
    gi.LinkEntity(unit);
    return unit;
}

/* The computer's town at (0, 0) with its mine at (512, 576), so its home is (256, 288), allied both ways with
 * BAD_ALLY and defending it. */
static void bad_world(void) {
    static UnitAbilities_t const gold = { .abilList = "Agld" };
    reset_entities();
    setup_test_world();
    guard_terrain();
    level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[BAD_BOT].playerType = kPlayerTypeComputer;
    game.clients[BAD_BOT].jass.controller = 1;
    game.clients[BAD_BOT].ps.number = BAD_BOT;
    game.clients[BAD_ALLY].ps.number = BAD_ALLY;
    edict_t *hall = bad_unit(BAD_BOT, MAKEFOURCC('h','t','o','w'), 0, 0);
    hall->stand = unit_stand;
    hall->script_unit_types |= 1u << WC3_UNIT_TYPE_TOWNHALL;
    edict_t *mine = bad_unit(PLAYER_NEUTRAL_PASSIVE, MAKEFOURCC('n','g','o','l'), 512, 576);
    mine->data.UnitAbilities = &gold;
    mine->resources = 10000;
    T_ASSERT(G_BotStart(&game.clients[BAD_BOT].ps, "test_idle.ai", BOT_MELEE));
    level.bots[BAD_BOT].flags |= BOT_DEFEND_PLAYER;
    G_SetPlayerAlliance(&game.clients[BAD_BOT].ps, &game.clients[BAD_ALLY].ps, ALLIANCE_PASSIVE, true);
    G_SetPlayerAlliance(&game.clients[BAD_ALLY].ps, &game.clients[BAD_BOT].ps, ALLIANCE_PASSIVE, true);
}

static void bad_done(void) {
    G_SetPlayerAlliance(&game.clients[BAD_BOT].ps, &game.clients[BAD_ALLY].ps, ALLIANCE_PASSIVE, false);
    G_SetPlayerAlliance(&game.clients[BAD_ALLY].ps, &game.clients[BAD_BOT].ps, ALLIANCE_PASSIVE, false);
    G_BotStop(BAD_BOT);
    game.clients[BAD_BOT].jass.controller = 0;
    reset_entities();
}

static bool bad_order_at(edict_t *unit, cstring_t order, float x, float y) {
    vec2_t point;
    return G_GetIssuedOrderId(unit) == G_OrderId(order) && G_GetIssuedOrderPoint(unit, &point) &&
        fabsf(point.x - x) < 1.0f && fabsf(point.y - y) < 1.0f;
}

/* A gathered unit: AImove to the attacker on the frame its ally's Farm is hit, nothing for a hit on its ally's
 * Footman (scenes 4 to 7). */
TEST(wc3_bot_ally_defend, a_hit_on_an_allied_building_sends_the_home_army) {
    bad_world();
    edict_t *unit = unit_create(BAD_BOT, MAKEFOURCC('h','f','o','o'), &MAKE(vec2_t, 300, 288), 270);
    G_BotGatherHome(&level.bots[BAD_BOT]);
    T_ASSERT(bad_order_at(unit, "AImove", 256, 288));
    edict_t *farm = bad_unit(BAD_ALLY, MAKEFOURCC('h','h','o','u'), 1500, 300);
    edict_t *guard = bad_unit(BAD_ALLY, MAKEFOURCC('h','f','o','o'), 1440, 130);
    edict_t *foe = bad_unit(PLAYER_NEUTRAL_AGGRESSIVE, MAKEFOURCC('h','f','o','o'), 1600, 300);
    farm->s.flags |= EF_BUILDING;
    T_Damage(guard, foe, 5);
    T_ASSERT(bad_order_at(unit, "AImove", 256, 288));
    T_Damage(farm, foe, 5);
    T_ASSERT(bad_order_at(unit, "AImove", 1600, 300));
    bad_done();
}

/* Where the AImove ends it attacks where the attacker stands then (scene 4, 18.5 s). */
TEST(wc3_bot_ally_defend, the_army_attacks_where_the_attacker_stands_on_arrival) {
    bad_world();
    edict_t *unit = unit_create(BAD_BOT, MAKEFOURCC('h','f','o','o'), &MAKE(vec2_t, 300, 288), 270);
    G_BotGatherHome(&level.bots[BAD_BOT]);
    edict_t *farm = bad_unit(BAD_ALLY, MAKEFOURCC('h','h','o','u'), 1500, 300);
    edict_t *foe = bad_unit(PLAYER_NEUTRAL_AGGRESSIVE, MAKEFOURCC('h','f','o','o'), 1600, 300);
    farm->s.flags |= EF_BUILDING;
    T_Damage(farm, foe, 5);
    G_EndCurrentOrder(unit); /* arrived */
    foe->s.origin2 = MAKE(vec2_t, 1560, 340);
    level.time += FRAMETIME;
    G_BotGatherHome(&level.bots[BAD_BOT]);
    T_ASSERT(bad_order_at(unit, "attack", 1560, 340));
    bad_done();
}

/* A unit still walking home when the hit came: on its gathering tick an attack at the attacker when the attacker is
 * about 2000 from the home (scene 0), AImove home when it is about 3500 away (scene 3). */
TEST(wc3_bot_ally_defend, a_walking_unit_attacks_on_its_gathering_tick_when_the_fight_is_near) {
    static umove_t attack_move = { "attack", NULL, NULL, CAbilityAttack };
    FOR_LOOP(far, 2) {
        bad_world();
        float const x = far ? 3800.0f : 2200.0f;
        edict_t *unit = unit_create(BAD_BOT, MAKEFOURCC('h','f','o','o'), &MAKE(vec2_t, 700, 288), 270);
        edict_t *farm = bad_unit(BAD_ALLY, MAKEFOURCC('h','h','o','u'), x - 100, 288);
        edict_t *foe = bad_unit(PLAYER_NEUTRAL_AGGRESSIVE, MAKEFOURCC('h','f','o','o'), x, 288);
        farm->s.flags |= EF_BUILDING;
        foe->goalentity = farm; /* the attacker is still at the Farm */
        foe->currentmove = &attack_move;
        T_Damage(farm, foe, 5);
        T_ASSERT(!bad_order_at(unit, "AImove", x, 288)); /* still walking home: nothing on the hit */
        G_BotGatherHome(&level.bots[BAD_BOT]);
        if (far) T_ASSERT(bad_order_at(unit, "AImove", 256, 288));
        else T_ASSERT(bad_order_at(unit, "attack", x, 288));
        bad_done();
    }
}
#endif
