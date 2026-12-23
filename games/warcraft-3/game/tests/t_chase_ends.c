#ifdef BZ_TESTS
/* t_chase_ends.c -- when the Attack order of a unit ends that cannot reach its target (#3160). The scenes are those of
 * tools/parity/probes/chase-ends.j: a paused Footman stands in a closed room of 8x8 cells whose walls are two cells
 * thick, so that no Footman's weapon reaches him from outside, and another gets the order from the east. */
#include "t_utils.h"

#define CEN_CELLS 128 // pathmap cells per side; 4096 world units, -2048 .. 2048
#define CEN_ROOM 128.0f // world units; half the room's side
#define CEN_WALL 64.0f // world units; two cells
#define CEN_FOOT MAKEFOURCC('h','f','o','o')
#define CEN_SECONDS 8 // s; how long a scene runs, twice 1.29.2's longest walk here

typedef struct {
    vec2_t from; // where the attacker stands
    bool open; // the west wall is missing
    bool runs; // the target is not paused and walks off to the west
    bool idle; // the attacker gets no order and sees 800 far
    cstring_t to_point; // an order at a point past the room instead of the one at the target
} cenScene_t;

typedef struct {
    uint32_t ended; // ms after the order; 0 while it goes on
    vec2_t place; // where the attacker stood then, else at the scene's end
    bool struck; // the target lost life
    uint32_t homeward; // how often he turned away from the wall
} cenResult_t;

static void cen_room(bool open) {
    static uint8_t cells[CEN_CELLS * CEN_CELLS];
    float const out = CEN_ROOM + CEN_WALL;
    FOR_LOOP(i, CEN_CELLS * CEN_CELLS) {
        float const x = ((int)(i % CEN_CELLS) - CEN_CELLS / 2) * 32.0f + 16, y = ((int)(i / CEN_CELLS) - CEN_CELLS / 2) * 32.0f + 16;
        bool const wall = fabsf(x) < out && fabsf(y) < out && (fabsf(x) > CEN_ROOM || fabsf(y) > CEN_ROOM);
        cells[i] = wall && !(open && x < -CEN_ROOM && fabsf(y) < CEN_ROOM) ? CM_PATHING_UNWALKABLE : 0;
    }
    CM_SetupTestPathmap(CEN_CELLS, CEN_CELLS, cells);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = {-CEN_CELLS * 16.0f, -CEN_CELLS * 16.0f}, .max = {CEN_CELLS * 16.0f, CEN_CELLS * 16.0f}));
    gi.ClearWorld();
}

/* The fixture's Footman has neither size, speed nor weapon range. */
static edict_t *cen_footman(uint32_t owner, vec2_t at) {
    static UnitWeapons_t const weapons = { .attacksEnabled = 1 };
    edict_t *unit = unit_create(owner, CEN_FOOT, &at, 180);
    unit->data.UnitWeapons = &weapons;
    unit->targtype = TARG_GROUND;
    unit->collision = 31;
    unit->unitinfo.MoveSpeed = 270;
    unit->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = WPN_NORMAL, .damageBase = 11,
        .numberOfDice = 1, .sidesPerDie = 2, .cooldown = 1.35f, .damagePoint = 0.5f, .backswingPoint = 0.5f, .range = 90,
        .targetsAllowed = WC3_TARGET_FLAG_GROUND);
    return unit;
}

/* The room with the paused Footman of the other player in its middle. */
static edict_t *cen_begin(bool open) {
    reset_entities();
    setup_test_world();
    cen_room(open);
    level.time = 1000;
    T_ASSERT(run_test_jass("function main takes nothing returns nothing\nendfunction\n"));
    level.started = level.scriptsStarted = true;
    edict_t *target = cen_footman(1, MAKE(vec2_t, 0, 0));
    G_SetUnitFlag(target, UNIT_FLAG_PAUSED, true);
    return target;
}

static void cen_frame(void) {
    level.time += FRAMETIME;
    globals.RunFrame();
}

static cenResult_t cen_run(cenScene_t const *scene) {
    cenResult_t res = { 0 };
    edict_t *target = cen_begin(scene->open), *unit = cen_footman(0, scene->from);
    float const life = target->health.value;
    float last = scene->from.x;
    bool near = false;
    vec2_t const past = { -scene->from.x, scene->from.y }, away = { -1400, 0 };
    if (scene->runs) {
        G_SetUnitFlag(target, UNIT_FLAG_PAUSED, false);
        T_ASSERT(unit_issueorder(target, "move", &away));
    }
    if (scene->idle) unit->runtime.acquisition_range = 800;
    else T_ASSERT(scene->to_point ? unit_issueorder(unit, scene->to_point, &past) : unit_issuetargetorder(unit, "attack", target));
    uint32_t const start = level.time, order = G_GetCurrentOrderId(unit);
    T_EQ(order == 0, scene->idle);
    while (!res.ended && level.time < start + CEN_SECONDS * 1000) {
        cen_frame();
        if (G_GetCurrentOrderId(unit) != order) res.ended = level.time - start;
        near |= unit->s.origin2.x < 270;
        if (near && last < 280 && unit->s.origin2.x >= 280) res.homeward++;
        last = unit->s.origin2.x;
    }
    res.place = unit->s.origin2, res.struck = target->health.value < life;
    reset_entities();
    return res;
}

/* Case attack: the order was over at 1.4 s, as he arrived at (254, 17). Ours kept it for good. */
TEST(wc3_chase_ends, a_chase_ends_where_its_way_ends) {
    cenResult_t const res = cen_run(&MAKE(cenScene_t, .from = { 560, 40 }));
    T_ASSERT(res.ended >= 1000 && res.ended <= 1800);
    T_FEQ(res.place.x, 254, 32);
    T_FEQ(res.place.y, 17, 32);
    T_ASSERT(!res.struck);
}

/* Case near: he stands at the end of his way already, and his order is over after 0.6 s without a step. */
TEST(wc3_chase_ends, one_that_starts_at_the_end_waits_half_a_second) {
    cenResult_t const res = cen_run(&MAKE(cenScene_t, .from = { 250, 16 }));
    T_ASSERT(res.ended >= 500 && res.ended <= 700);
    T_FEQ(res.place.x, 250, 2);
    T_FEQ(res.place.y, 16, 2);
}

/* Case three: they end on three sides of the room, since nobody goes to a place that somebody stands on. */
TEST(wc3_chase_ends, three_end_on_three_sides) {
    edict_t *target = cen_begin(false), *unit[3];
    FOR_LOOP(i, 3) unit[i] = cen_footman(0, MAKE(vec2_t, 560, 40 + (i == 1 ? 100 : i == 2 ? -100 : 0)));
    FOR_LOOP(i, 3) T_ASSERT(unit_issuetargetorder(unit[i], "attack", target));
    FOR_LOOP(i, CEN_SECONDS * 10) cen_frame();
    FOR_LOOP(i, 3) {
        vec2_t const at = unit[i]->s.origin2, next = unit[(i + 1) % 3]->s.origin2;
        T_EQ(G_GetCurrentOrderId(unit[i]), 0u);
        T_FEQ(MAX(fabsf(at.x), fabsf(at.y)), 240, 34);
        T_ASSERT(Vector2_distance(&at, &next) > 200);
    }
    reset_entities();
}

/* Case idle: a Footman without an order goes back to where he stood, sees the enemy again and comes back, for good.
 * Ours stayed at the wall. */
TEST(wc3_chase_ends, one_without_an_order_goes_to_and_fro) {
    cenResult_t const res = cen_run(&MAKE(cenScene_t, .from = { 560, 40 }, .idle = true));
    T_ASSERT(res.homeward >= 2);
    T_ASSERT(!res.struck);
}

/* The way round to the open side is long, but it leads to the target. */
TEST(wc3_chase_ends, a_target_round_the_corner_is_reached) {
    cenResult_t const res = cen_run(&MAKE(cenScene_t, .from = { 560, 40 }, .open = true));
    T_EQ(res.ended, 0u);
    T_ASSERT(res.struck);
}

/* The route to one that walks is renewed only now and then, so the chaser comes to the end of the old one. Nothing is
 * over there. */
TEST(wc3_chase_ends, a_target_that_walks_off_is_followed) {
    cenResult_t const res = cen_run(&MAKE(cenScene_t, .from = { 560, 40 }, .open = true, .runs = true));
    T_EQ(res.ended, 0u);
    T_ASSERT(res.place.x < -900);
}

/* Cases amove and patrol: the order at a point past the room stays. */
TEST(wc3_chase_ends, an_attack_move_and_a_patrol_keep_their_order) {
    FOR_LOOP(i, 2) {
        cenResult_t const res = cen_run(&MAKE(cenScene_t, .from = { 560, 40 }, .to_point = i ? "patrol" : "attack"));
        T_ASSERT(!res.ended || res.place.x < -500); /* the attack-move ends at its point */
        T_ASSERT(!res.struck);
    }
}

#endif
