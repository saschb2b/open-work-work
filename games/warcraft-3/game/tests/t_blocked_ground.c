#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "../skills/s_skills.h"
#include "../units/blocked_ground.h"

/* #3126: a unit a script puts on ground it cannot stand on. In 1.29.2 (tools/parity/probes/blocked-setxy.j, -2, -3) it
 * stays there until its next order or fight, which first puts it on a free spot at most 4 cells away; with none it stays
 * and its move is soon over. Ours moved it on the next step, up to 31 cells away. */

#define BGR_CELLS 64 // pathmap cells per side, 32 world units each, the origin in the middle
#define BGR_FOOT MAKEFOURCC('h','f','o','o')

/* An open map but for `closed` by `closed` cells whose middle is the origin's cell (its centre is 16, 16). */
static edict_t *bgr_begin(uint32_t closed, float collision) {
    static uint8_t cells[BGR_CELLS * BGR_CELLS];
    uint32_t const from = BGR_CELLS / 2 - closed / 2;
    float const half = BGR_CELLS * 16.0f;
    reset_entities();
    setup_test_world();
    memset(cells, 0, sizeof(cells));
    FOR_LOOP(y, closed) FOR_LOOP(x, closed) cells[(from + y) * BGR_CELLS + from + x] = CM_PATHING_UNWALKABLE;
    CM_SetupTestPathmap(BGR_CELLS, BGR_CELLS, cells);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = { -half, -half }, .max = { half, half }));
    edict_t *unit = alloc_test_unit(BGR_FOOT, 700.0f, 700.0f);
    unit->svflags |= SVF_MONSTER, unit->s.player = 0, unit->stand = unit_stand, unit->think = monster_think;
    unit->movetype = MOVETYPE_STEP, unit->collision = collision, unit->targtype = TARG_GROUND, unit->s.model = 1;
    unit->unitinfo.MoveSpeed = 270, unit->unitinfo.TurnSpeed = 1.0f;
    unit_stand(unit);
    gi.LinkEntity(unit);
    return unit;
}

static void bgr_put(edict_t *unit, float x, float y) {
    vec2_t const old = unit->s.origin2;
    unit->s.origin2 = (vec2_t){ x, y };
    G_UnitPositionChanged(unit, &old);
}

static void bgr_run(uint32_t frames) {
    FOR_LOOP(i, frames) {
        level.time += FRAMETIME;
        G_RunEntities();
        CM_ProcessPathJobs(65536);
    }
}

static bool bgr_at(edict_t const *unit, float x, float y) {
    return fabsf(unit->s.origin2.x - x) < 0.01f && fabsf(unit->s.origin2.y - y) < 0.01f;
}

TEST(wc3_blocked_ground, an_idle_unit_stays_until_its_next_order) {
    static cstring_t const orders[] = { "stop", "holdposition", "move", "patrol" };
    FOR_LOOP(i, 4) {
        edict_t *unit = bgr_begin(5, 31.0f);
        bgr_put(unit, 16.0f, 16.0f);
        bgr_run(20);
        T_ASSERT(bgr_at(unit, 16.0f, 16.0f));
        if (i < 2) T_ASSERT(unit_issueimmediateorder(unit, orders[i]));
        else T_ASSERT(unit_issueorder(unit, orders[i], &MAKE(vec2_t, 600.0f, 16.0f)));
        T_ASSERT(bgr_at(unit, -48.0f, -80.0f)); /* 2 west and 3 south, 1.29.2's cell for a Footman, inside the call */
        if (strcmp(orders[i], "move")) continue;
        bgr_run(60);
        T_ASSERT(unit->s.origin2.x > 560.0f); /* the move goes on from there */
    }
}

/* A fight it takes on by itself moves it too: it stood in the closed ground and struck from there. */
TEST(wc3_blocked_ground, a_fight_of_its_own_takes_it_out) {
    edict_t *unit = bgr_begin(5, 31.0f);
    bgr_put(unit, 16.0f, 16.0f);
    bgr_run(1);
    abilityCall_t const call = { 0 };
    CAbilityStop(unit, A_AUTO_COMBAT_START, &call);
    T_ASSERT(bgr_at(unit, -48.0f, -80.0f));
}

/* Units in the way count: the next free spot is taken, as beside 1.29.2's second Footman. */
TEST(wc3_blocked_ground, a_unit_on_the_spot_sends_it_to_the_next) {
    edict_t *unit = bgr_begin(5, 31.0f), *other = alloc_test_unit(BGR_FOOT, -48.0f, -80.0f);
    other->svflags |= SVF_MONSTER, other->collision = 31.0f, other->s.model = 1, other->movetype = MOVETYPE_STEP;
    gi.LinkEntity(other);
    bgr_put(unit, 16.0f, 16.0f);
    T_ASSERT(unit_issueimmediateorder(unit, "stop"));
    T_ASSERT(bgr_at(unit, 16.0f, -80.0f));
}

/* Too deep to leave: the unit stays under every order, and its move is over within half a second. A patrol goes on. */
TEST(wc3_blocked_ground, a_unit_too_deep_to_leave_stays) {
    edict_t *unit = bgr_begin(13, 31.0f);
    bgr_put(unit, 16.0f, 16.0f);
    T_ASSERT(unit_issueorder(unit, "move", &MAKE(vec2_t, 600.0f, 16.0f)));
    T_EQ(G_GetCurrentOrderId(unit), G_OrderId("move"));
    bgr_run(5);
    T_ASSERT(bgr_at(unit, 16.0f, 16.0f));
    T_EQ(G_GetCurrentOrderId(unit), 0u);
    T_ASSERT(unit_issueorder(unit, "patrol", &MAKE(vec2_t, 600.0f, 16.0f)));
    bgr_run(10);
    T_ASSERT(bgr_at(unit, 16.0f, 16.0f));
    T_EQ(G_GetCurrentOrderId(unit), G_OrderId("patrol"));
}

/* A walker the script puts there is out on the next step, and its order is over. */
TEST(wc3_blocked_ground, a_walker_leaves_at_once_and_its_order_ends) {
    edict_t *unit = bgr_begin(5, 31.0f);
    T_ASSERT(unit_issueorder(unit, "move", &MAKE(vec2_t, 0.0f, 700.0f)));
    bgr_run(3);
    bgr_put(unit, 16.0f, 16.0f);
    bgr_run(1);
    T_ASSERT(bgr_at(unit, -48.0f, -80.0f));
    T_EQ(G_GetCurrentOrderId(unit), 0u);
}

/* Beyond the map's edge there is no cell to be closed. The search put such a unit back onto the map. */
TEST(wc3_blocked_ground, a_unit_beyond_the_edge_is_left_alone) {
    float const x = BGR_CELLS * 16.0f + 40.0f;
    edict_t *unit = bgr_begin(0, 31.0f);
    bgr_put(unit, x, 16.0f);
    T_ASSERT(unit_issueimmediateorder(unit, "stop"));
    T_ASSERT(bgr_at(unit, x, 16.0f));
}

/* Who stands on closed ground by right is not moved: one without pathing, a flyer, a builder at work on its site and a
 * Wisp in the tree it gathers, which a build order set beside it, up to 110 units away, where a move glides out. */
TEST(wc3_blocked_ground, some_units_belong_there) {
    static UnitAbilities_t const wisp = { .abilList = "Awha" };
    pathTex_t *tex = calloc(1, sizeof(*tex) + 16 * sizeof(*tex->map));
    tex->width = tex->height = 4;
    FOR_LOOP(c, 16) tex->map[c].b = 255;
    FOR_LOOP(i, 5) {
        edict_t *unit = bgr_begin(5, 31.0f), *under = alloc_test_unit(MAKEFOURCC('h','h','o','u'), 16.0f, 16.0f);
        bgr_put(unit, 16.0f, 16.0f);
        under->pathtex = tex;
        if (i == 0) G_SetUnitFlag(unit, UNIT_FLAG_NO_PATHING, true);
        if (i == 1) unit->aiflags |= AI_FLYING;
        if (i == 2) under->svflags |= SVF_MONSTER, G_AddConstruction(under);
        if (i >= 3) under->targtype = TARG_TREE;
        if (i == 3) unit->data.UnitAbilities = &wisp;
        G_LeaveBlockedGround(unit);
        T_ASSERT(bgr_at(unit, 16.0f, 16.0f) == (i < 4)); /* the last is no Wisp */
    }
    reset_entities();
    free(tex);
}
#endif
