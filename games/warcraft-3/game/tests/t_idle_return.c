#ifdef BZ_TESTS
/* t_idle_return.c -- an idle unit that took a fight on by itself goes back to where it stood (#3014, #3013). The
 * scenes are those of tools/parity/probes/guard-home.j, guard-home-far.j, guard-place.j and guard-next-target.j. */
#include "t_utils.h"
#include "guard_terrain.h"

#define IDR_USER 3 // player slot; a user
#define IDR_CPU 2 // player slot; the computer
#define IDR_SHORT 48.0f // world units; how far short of its place 1.29.2's Footmen stopped
#define IDR_SLACK 3.0f // world units

/* The fixture's Footman has neither size nor weapon range. */
static edict_t *idr_footman(uint32_t owner, float x, float y) {
    static UnitWeapons_t const weapons = { .attacksEnabled = 1 };
    edict_t *unit = unit_create(owner, MAKEFOURCC('h','f','o','o'), &MAKE(vec2_t, x, y), 0);
    unit->data.UnitWeapons = &weapons;
    unit->targtype = TARG_GROUND;
    unit->collision = 31;
    unit->runtime.acquisition_range = 500;
    unit->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = WPN_NORMAL, .damageBase = 11,
        .numberOfDice = 1, .sidesPerDie = 2, .cooldown = 1.35f, .damagePoint = 0.5f, .backswingPoint = 0.5f, .range = 90,
        .targetsAllowed = WC3_TARGET_FLAG_GROUND);
    return unit;
}

static edict_t *idr_enemy(float x, float y) {
    edict_t *unit = idr_footman(0, x, y);
    G_SetUnitFlag(unit, UNIT_FLAG_PAUSED, true);
    return unit;
}

static void idr_setup(void) {
    reset_entities();
    setup_test_world();
    guard_terrain();
    level.time = 1000;
    mapInfo_t *map = (mapInfo_t *)level.mapinfo;
    map->players[IDR_CPU].playerType = kPlayerTypeComputer;
    map->players[IDR_USER].playerType = kPlayerTypeHuman;
    game.clients[IDR_CPU].jass.controller = 1;
    game.clients[IDR_CPU].ps.number = IDR_CPU, game.clients[IDR_USER].ps.number = IDR_USER;
    T_ASSERT(run_test_jass("function main takes nothing returns nothing\nendfunction\n"));
    level.started = level.scriptsStarted = true;
}

static void idr_done(void) {
    game.clients[IDR_CPU].jass.controller = 0;
    reset_entities();
    setup_test_world();
}

static void idr_run(uint32_t ms) {
    FOR_LOOP(i, ms / FRAMETIME) {
        level.time += FRAMETIME;
        globals.RunFrame();
    }
}

static bool idr_fights(edict_t const *unit, edict_t const *foe) {
    return unit->goalentity == foe && unit->currentmove && unit->currentmove->proc == CAbilityAttack;
}

/* Until it has walked to `x` on its way to the enemy. */
static void idr_run_to(edict_t *unit, float x) {
    for (uint32_t i = 0; i < 60 && unit->s.origin2.x < x; i++) idr_run(FRAMETIME);
    T_ASSERT(unit->s.origin2.x >= x);
}

static bool idr_home(edict_t const *unit, float place) {
    return fabsf(unit->s.origin2.x - place - IDR_SHORT) <= IDR_SLACK && unit->currentmove->think == ai_stand;
}

/* guard-home.j. Ours went back only after a Stop. The target dies on the way, as in #3013, or beside the unit. */
TEST(wc3_idle_return, it_goes_back_to_where_the_fight_began) {
    for (uint32_t owner = IDR_CPU; owner <= IDR_USER; owner++) FOR_LOOP(removed, 2) {
        idr_setup();
        edict_t *unit = idr_footman(owner, -200, 0), *foe = idr_enemy(250, 0);
        idr_run_to(unit, removed ? 0 : 50);
        uint32_t const events = level.events.write;
        if (removed) G_DeferScriptUnitRemoval(foe);
        else unit_die(foe, NULL);
        idr_run(3000);
        T_ASSERT(idr_home(unit, -200));
        T_EQ(G_GetCurrentOrderId(unit), 0u);
        for (uint32_t i = events; i < level.events.write; i++) { /* no order takes it home */
            gameEvent_t const *event = G_QueuedEvent(i);
            T_ASSERT(event->edict != unit || (event->type != EVENT_PLAYER_UNIT_ISSUED_ORDER &&
                event->type != EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER));
        }
        idr_done();
    }
}

/* guard-home-far.j, rounds 1 and 2: 80 away stayed, 88 went. */
TEST(wc3_idle_return, a_short_way_is_not_walked) {
    FOR_LOOP(far, 2) {
        idr_setup();
        edict_t *unit = idr_footman(IDR_USER, 0, 0), *foe = idr_enemy(far ? 250 : 200, 0);
        idr_run(2500);
        T_ASSERT(idr_fights(unit, foe));
        float const at = unit->s.origin2.x;
        T_ASSERT(far ? at > 84 && at < 110 : at > 50 && at < 80);
        unit_die(foe, NULL);
        idr_run(2000);
        if (far) T_ASSERT(idr_home(unit, 0));
        else T_FEQ(unit->s.origin2.x, at, 0.1f);
        idr_done();
    }
}

/* guard-home.j: the next fight's place is the new spot, so it ends 97 away after two and not 48. */
TEST(wc3_idle_return, each_fight_begins_at_its_own_place) {
    idr_setup();
    edict_t *unit = idr_footman(IDR_USER, 0, 0), *foe = idr_enemy(350, 0);
    idr_run(2000);
    unit_die(foe, NULL);
    idr_run(2500);
    T_ASSERT(idr_home(unit, 0));
    foe = idr_enemy(400, 0);
    idr_run(2000);
    unit_die(foe, NULL);
    idr_run(2500);
    T_ASSERT(idr_home(unit, IDR_SHORT));
    idr_done();
}

/* guard-home-far.j, round 2: a fight taken on the way back, or an answered hit, keeps the first place. */
TEST(wc3_idle_return, a_fight_on_the_way_back_keeps_the_place) {
    FOR_LOOP(hit, 2) {
        idr_setup();
        edict_t *unit = idr_footman(IDR_USER, -400, 0), *foe = idr_enemy(50, 0);
        idr_run_to(unit, -150);
        unit_die(foe, NULL);
        idr_run(300);
        T_ASSERT(!idr_fights(unit, foe) && unit->s.origin2.x > -300);
        foe = hit ? idr_footman(0, unit->s.origin2.x, 900) : idr_enemy(200, 0);
        if (hit) {
            G_SetUnitFlag(foe, UNIT_FLAG_PAUSED, true);
            T_Damage(unit, foe, 1);
            T_ASSERT(idr_fights(unit, foe));
        }
        idr_run(700);
        T_ASSERT(idr_fights(unit, foe));
        unit_die(foe, NULL);
        idr_run(4000);
        T_ASSERT(Vector2_distance(&unit->s.origin2, &MAKE(vec2_t, -400, 0)) < IDR_SHORT + IDR_SLACK);
        T_ASSERT(unit->currentmove->think == ai_stand);
        idr_done();
    }
}

/* guard-next-target.j: no step towards home while another enemy is in range. */
TEST(wc3_idle_return, the_next_enemy_comes_before_the_way_home) {
    idr_setup();
    edict_t *unit = idr_footman(IDR_USER, -200, 0), *foe = idr_enemy(220, 0), *next = idr_enemy(420, 0);
    idr_run_to(unit, 0);
    unit_die(foe, NULL);
    float const from = unit->s.origin2.x;
    FOR_LOOP(i, 10) {
        idr_run(FRAMETIME);
        T_ASSERT(unit->s.origin2.x >= from - 0.1f);
    }
    T_ASSERT(idr_fights(unit, next));
    idr_run(1500);
    unit_die(next, NULL);
    idr_run(4000);
    T_ASSERT(idr_home(unit, -200)); /* the two are one fight */
    idr_done();
}

/* guard-place.j: an order during the fight or on the way back takes the place away; Hold Position keeps the unit. */
TEST(wc3_idle_return, an_order_takes_the_place_away) {
    static cstring_t const orders[] = { "move", "stop", "holdposition" };
    FOR_LOOP(i, 3) {
        idr_setup();
        edict_t *unit = idr_footman(IDR_USER, -200, 0), *foe = idr_enemy(250, 0);
        vec2_t const point = { 40, 200 };
        idr_run_to(unit, 50);
        unit_die(foe, NULL);
        idr_run(200);
        T_ASSERT(i ? unit_issueimmediateorder(unit, orders[i]) : unit_issueorder(unit, orders[i], &point));
        vec2_t const at = i ? unit->s.origin2 : point;
        idr_run(2500);
        T_ASSERT(Vector2_distance(&unit->s.origin2, &at) < 20);
        idr_done();
    }
}

/* The way back is no order, so a Shift order does not wait for its end. Not measured. */
TEST(wc3_idle_return, a_shift_order_starts_at_once) {
    idr_setup();
    edict_t *unit = idr_footman(IDR_USER, -400, 0), *foe = idr_enemy(50, 0);
    vec2_t const point = { 100, 300 };
    idr_run_to(unit, -120);
    unit_die(foe, NULL);
    idr_run(300);
    T_EQ(unit->orders->guard_state, GUARD_RETURNING);
    T_ASSERT(G_IssueUnitPointOrder(unit, "move", &point, true, IDR_USER, 0.0f));
    T_EQ(G_UnitQueuedOrderCount(unit), 0u);
    idr_run(3000);
    T_ASSERT(Vector2_distance(&unit->s.origin2, &point) < 20);
    idr_done();
}

/* Mass Teleport and the like take the place with them. Nothing measured this; a walk back over the map would undo the
 * spell. */
TEST(wc3_idle_return, a_teleported_unit_stays) {
    idr_setup();
    edict_t *unit = idr_footman(IDR_USER, -200, 0), *foe = idr_enemy(250, 0);
    idr_run_to(unit, 50);
    unit_die(foe, NULL);
    idr_run(800);
    T_ASSERT(unit->s.origin2.x < 40 && unit->orders->guard_state == GUARD_RETURNING);
    S_SpellCommitRelocation(unit, &MAKE(vec2_t, -200, 1000));
    idr_run(2500);
    T_FEQ(unit->s.origin2.y, 1000, 1);
    idr_done();
}
#endif
