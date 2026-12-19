#ifdef BZ_TESTS
/* t_attack_target_lost.c -- an Attack order whose target dies or is removed before the attacker reaches it, and a
 * computer's unit without an AI script after its own attack (#1737). Every scene is one of
 * tools/parity/probes/attack-target-lost.j's: the paused target stands 500 east of the middle. */
#include "t_utils.h"
#include "guard_terrain.h"

#define AL_CPU 2 // player slot; the computer
#define AL_USER 3 // player slot; a user
#define AL_FOOT MAKEFOURCC('h','f','o','o')
#define AL_REACH 152.0f // world units; a Footman's range 90 and both collisions, 31 each
#define AL_MARGIN 16.0f // world units; how far short of that reach 1.29.2's Footmen stopped for a body

typedef struct {
    uint32_t owner, kill_at; // ms after the order; 0 leaves the killing to the attacker
    float from; // x the attacker is made at
    bool removed, unguarded;
    float attack_to; // x of a point attack; 0 orders the attack on the target
} lostScene_t;

typedef struct {
    float body; // distance from the target's spot when the order ended
    float place; // x nine seconds after the order
    uint32_t nameless, homeward, ended; // 851974 and point attacks to the start; ms after which no order was left
    bool early; // an order event or a stop before the target was gone
} lostResult_t;

/* The fixture's Footman has neither size nor weapon range. */
static edict_t *al_footman(uint32_t owner, float x) {
    static UnitWeapons_t const weapons = { .attacksEnabled = 1 };
    edict_t *unit = unit_create(owner, AL_FOOT, &MAKE(vec2_t, x, 0), 0);
    unit->data.UnitWeapons = &weapons;
    unit->targtype = TARG_GROUND;
    unit->collision = 31;
    unit->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = WPN_NORMAL, .damageBase = 11,
        .numberOfDice = 1, .sidesPerDie = 2, .cooldown = 1.35f, .damagePoint = 0.5f, .backswingPoint = 0.5f, .range = 90,
        .targetsAllowed = WC3_TARGET_FLAG_GROUND);
    return unit;
}

static lostResult_t al_run(lostScene_t const *scene) {
    lostResult_t res = { 0 };
    reset_entities();
    setup_test_world();
    guard_terrain();
    level.time = 1000;
    mapInfo_t *map = (mapInfo_t *)level.mapinfo;
    map->players[AL_CPU].playerType = kPlayerTypeComputer;
    map->players[AL_USER].playerType = kPlayerTypeHuman;
    game.clients[AL_CPU].jass.controller = 1;
    game.clients[AL_CPU].ps.number = AL_CPU, game.clients[AL_USER].ps.number = AL_USER;
    T_ASSERT(run_test_jass("function main takes nothing returns nothing\nendfunction\n"));
    level.started = level.scriptsStarted = true;
    edict_t *victim = al_footman(0, 500);
    edict_t *unit = al_footman(scene->owner, scene->from);
    G_SetUnitFlag(victim, UNIT_FLAG_PAUSED, true);
    if (!scene->kill_at) victim->health.value = 1;
    if (scene->unguarded) G_BotRemoveGuardPosition(unit);
    vec2_t const spot = victim->s.origin2, to = { scene->attack_to, 0 };
    uint32_t first = level.events.write;
    uint32_t const start = level.time;
    T_ASSERT(scene->attack_to ? unit_issueorder(unit, "attack", &to) : unit_issuetargetorder(unit, "attack", victim));
    first = level.events.write;
    bool gone = false;
    while (level.time < start + 9000) {
        level.time += FRAMETIME;
        if (scene->kill_at && level.time == start + scene->kill_at) {
            if (scene->removed) G_DeferScriptUnitRemoval(victim);
            else unit_die(victim, NULL);
        }
        globals.RunFrame();
        gone |= scene->removed ? level.time >= start + scene->kill_at : M_IsDead(victim);
        for (; first < level.events.write; ++first) {
            gameEvent_t const *event = G_QueuedEvent(first);
            vec2_t at;
            if (event->edict != unit) continue;
            if (event->type == EVENT_PLAYER_UNIT_ISSUED_ORDER && event->value == 851974) res.nameless++, res.early |= !gone;
            if (event->type == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER && event->value == (int32_t)G_OrderId("attack") &&
                G_GetIssuedOrderPoint(unit, &at) && fabsf(at.x - scene->from) < 1) res.homeward++;
        }
        if (!res.ended && G_GetCurrentOrderId(unit) != G_OrderId("attack"))
            res.ended = level.time - start, res.body = Vector2_distance(&unit->s.origin2, &spot), res.early |= !gone;
    }
    res.place = unit->s.origin2.x;
    game.clients[AL_CPU].jass.controller = 0;
    reset_entities();
    return res;
}

/* Where its order ended: in reach of the body and no nearer than one frame's walk takes it. */
static bool al_at_body(lostResult_t const *res) {
    return !res->early && res->body <= AL_REACH + AL_MARGIN && res->body > AL_REACH + AL_MARGIN - 30;
}

/* Scenes 1 to 3. The order ended where the unit stood when the target died, 380 and 50 short of it. */
TEST(wc3_attack_target_lost, a_user_s_unit_walks_on_to_the_body) {
    lostResult_t res = al_run(&MAKE(lostScene_t, .owner = AL_USER, .kill_at = 2000, .from = -300));
    T_ASSERT(al_at_body(&res));
    T_ASSERT(res.place > 330 && res.place < 370 && !res.nameless);
    res = al_run(&MAKE(lostScene_t, .owner = AL_USER, .kill_at = 1000, .from = 0));
    T_ASSERT(al_at_body(&res));
    res = al_run(&MAKE(lostScene_t, .owner = AL_USER, .kill_at = 2000, .from = -300, .removed = true));
    T_ASSERT(al_at_body(&res));
}

/* Scenes 7, 8 and 13. The computer's unit does the same, reports 851974 there and attacks back to where it was made.
 * Without its guard position it does neither. */
TEST(wc3_attack_target_lost, a_computer_s_unit_goes_home_from_the_body) {
    lostResult_t res = al_run(&MAKE(lostScene_t, .owner = AL_CPU, .kill_at = 2000, .from = -300));
    T_ASSERT(al_at_body(&res));
    T_EQ(res.nameless, 3u); /* one at the body, two back home */
    T_EQ(res.homeward, 1u);
    T_ASSERT(fabsf(res.place + 300) < 60);
    res = al_run(&MAKE(lostScene_t, .owner = AL_CPU, .kill_at = 2000, .from = -300, .unguarded = true));
    T_ASSERT(al_at_body(&res));
    T_EQ(res.nameless + res.homeward, 0u);
    T_ASSERT(res.place > 330);
}

/* Scenes 10 to 12: after its own kill, from more than GUARD_RETURN_RADIUS away. */
TEST(wc3_attack_target_lost, a_computer_s_unit_goes_home_after_its_kill) {
    lostResult_t res = al_run(&MAKE(lostScene_t, .owner = AL_CPU, .from = 0));
    T_EQ(res.nameless, 3u);
    T_EQ(res.homeward, 1u);
    T_ASSERT(fabsf(res.place) < 60);
    res = al_run(&MAKE(lostScene_t, .owner = AL_CPU, .from = 240));
    T_EQ(res.homeward, 1u);
    res = al_run(&MAKE(lostScene_t, .owner = AL_CPU, .from = 300));
    T_EQ(res.nameless, 1u);
    T_EQ(res.homeward, 0u);
    T_ASSERT(res.place > 330);
}

/* Scenes 14 and 15: an ordered attack-move does the same at its end. */
TEST(wc3_attack_target_lost, a_computer_s_attack_move_comes_back) {
    lostResult_t res = al_run(&MAKE(lostScene_t, .owner = AL_CPU, .kill_at = 100, .from = -300, .attack_to = 300));
    T_EQ(res.nameless, 3u);
    T_EQ(res.homeward, 1u);
    T_ASSERT(fabsf(res.place + 300) < 60);
    res = al_run(&MAKE(lostScene_t, .owner = AL_CPU, .kill_at = 100, .from = -300, .attack_to = -240));
    T_EQ(res.nameless, 1u);
    T_EQ(res.homeward, 0u);
    res = al_run(&MAKE(lostScene_t, .owner = AL_USER, .kill_at = 100, .from = -300, .attack_to = 300));
    T_EQ(res.nameless + res.homeward, 0u);
    T_ASSERT(res.place > 270);
}

/* Ten Footmen go for one target that dies in front of other enemies. With one point each to walk to, the ones who found
 * it taken circled the fight or ended in Move's hold, which looks for no enemy. In 1.29.2 all ten had turned to the next
 * enemies by then: the walk is over wherever a unit comes in reach of the body. */
TEST(wc3_attack_target_lost, a_crowd_s_walk_on_ends_in_a_stand) {
    edict_t *unit[10];
    FOR_LOOP(shift, 6) {
        reset_entities();
        setup_test_world();
        guard_terrain();
        level.time = 1000;
        ((mapInfo_t *)level.mapinfo)->players[AL_USER].playerType = kPlayerTypeHuman;
        game.clients[AL_USER].ps.number = AL_USER;
        T_ASSERT(run_test_jass("function main takes nothing returns nothing\nendfunction\n"));
        level.started = level.scriptsStarted = true;
        edict_t *victim = al_footman(0, 500);
        G_SetUnitFlag(victim, UNIT_FLAG_PAUSED, true);
        FOR_LOOP(i, 8) {
            edict_t *next = al_footman(0, 680);
            next->s.origin2.y = -350 + 100.0f * i, next->health.value = next->health.max_value = 5000;
            G_SetUnitFlag(next, UNIT_FLAG_PAUSED, true);
            gi.LinkEntity(next);
        }
        FOR_LOOP(i, 10) {
            unit[i] = al_footman(AL_USER, 0);
            unit[i]->unitinfo.TurnSpeed = 0.6f, unit[i]->runtime.acquisition_range = 500;
            unit[i]->s.origin2 = MAKE(vec2_t, -100 - 100.0f * (i % 2) - 7.0f * shift, -200 + 100.0f * (i / 2));
            gi.LinkEntity(unit[i]);
            T_ASSERT(unit_issuetargetorder(unit[i], "attack", victim));
        }
        uint32_t const start = level.time;
        while (level.time < start + 8000) {
            level.time += FRAMETIME;
            if (level.time == start + 1500) unit_die(victim, NULL);
            globals.RunFrame();
        }
        FOR_LOOP(i, 10) T_ASSERT(!G_GetCurrentOrderId(unit[i]) && !move_is_terminal_hold(unit[i]));
    }
    reset_entities();
}
#endif
