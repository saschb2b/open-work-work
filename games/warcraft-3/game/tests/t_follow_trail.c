#ifdef BZ_TESTS

/* How a follower trails a unit that moves off, #1571. 1.29.2, tools/parity/probes/follow-trail.j and
 * follow-restart.j: a Footman following a Footman and standing at its line (362 between centres) looks at its unit
 * every 0.5 s from its order and takes the unit's place again only when the unit stands in another 64-unit square
 * than at the last look; it then walks to FollowRange short of that place, edge to edge, and stands there however far
 * the unit has gone on, until a look finds it moved square again. A mate put 16 off into the next square brought it
 * back to the line at the next look; one put 56 off inside its square did not, nor (FollowRange 450) a mate that left
 * a follow begun inside FollowRange, whose gap was still inside it. Walking off at 270, the mate was trailed at 499. */

#include "../g_local.h"
#include "jass/jass.h"
#include "shared/test.h"
#include "t_utils.h"

#define FTR_RANGE 300.0f // world units; MiscData FollowRange, retail's and the default
#define FTR_FOOT 31.0f // world units; 1.29.2's UnitBalance collision of hfoo (the fixture's row has none)
#define FTR_LINE (FTR_RANGE + 2 * FTR_FOOT) // world units; 362, where two Footmen stand following at FollowRange
#define FTR_SPEED 270.0f // world units per second; hfoo's UnitBalance spd, set on both
#define FTR_START 5000 // ms; level.time of the follow order, so its looks come at 5500, 6000, ...
#define FTR_SETTLED 6100 // ms; the follower stands at its line by then (88 to walk from 450)
#define FTR_EPS 1.0f // world units; the step that would cross the line lands on it

void G_RunEntities(void);
bool check_jass(cstring_t func);
bool WriteGame(cstring_t filename);
bool ReadGame(cstring_t filename);

/* A Footman `u` and its Footman mate 450 south, the mate `off` above a multiple of 64 (y -448); `go` follows. */
static cstring_t const ftr_jass =
    "globals\n"
    "  unit u = null\n"
    "  unit mate = null\n"
    "endglobals\n"
    "function main takes nothing returns nothing\n"
    "endfunction\n"
    "function place takes real off returns nothing\n"
    "  set u = CreateUnit(Player(0), 'hfoo', 0.0, 2.0 + off, 270.0)\n"
    "  set mate = CreateUnit(Player(0), 'hfoo', 0.0, -448.0 + off, 270.0)\n"
    "endfunction\n"
    "function a10 takes nothing returns nothing\n"
    "  call place(10.0)\n"
    "endfunction\n"
    "function a40 takes nothing returns nothing\n"
    "  call place(40.0)\n"
    "endfunction\n"
    "function go takes nothing returns nothing\n"
    "  call BJassAssert(IssueTargetOrder(u, \"move\", mate), \"the follow was refused\")\n"
    "endfunction\n"
    "function put16 takes nothing returns nothing\n"
    "  call SetUnitY(mate, GetUnitY(mate) - 16.0)\n"
    "endfunction\n"
    "function put30 takes nothing returns nothing\n"
    "  call SetUnitY(mate, GetUnitY(mate) - 30.0)\n"
    "endfunction\n"
    "function walk takes nothing returns nothing\n"
    "  call BJassAssert(IssuePointOrder(mate, \"move\", 0.0, GetUnitY(mate) - 800.0), \"the walk was refused\")\n"
    "endfunction\n";

static edict_t *ftr_find(float y) {
    FOR_LOOP(i, globals.num_edicts)
        if (g_edicts[i].inuse && g_edicts[i].unit_state && g_edicts[i].s.origin2.y == y)
            return &g_edicts[i];
    return NULL;
}

/* Places the pair by `place` under FollowRange `range` with 1.29.2's collisions and speeds, gives the follow at
 * FTR_START and runs to FTR_SETTLED; the follower, or NULL. `mate` gets the mate. */
static edict_t *ftr_settle(cstring_t place, float off, float range, edict_t **mate) {
    edict_t *u;
    reset_entities();
    setup_test_world();
    memset(level.alliances, 0, sizeof(level.alliances));
    level.time = FTR_START;
    game.constants.followRange = range;
    g_edicts[0].client->ps.number = 0;
    if (!run_test_jass(ftr_jass) || !check_jass(place) || !(u = ftr_find(2.0f + off)) || !(*mate = ftr_find(-448.0f + off)))
        return NULL;
    u->collision = (*mate)->collision = FTR_FOOT;
    u->unitinfo.MoveSpeed = (*mate)->unitinfo.MoveSpeed = FTR_SPEED;
    if (!check_jass("go"))
        return NULL;
    while (level.time < FTR_SETTLED) {
        level.time += FRAMETIME;
        G_RunEntities();
    }
    return u;
}

/* Runs frames up to `until` (ms); the greatest distance between the pair in that time. */
static float ftr_run(edict_t *u, edict_t *mate, uint32_t until) {
    float most = 0.0f;
    while (level.time < until) {
        level.time += FRAMETIME;
        G_RunEntities();
        most = MAX(most, Vector2_distance(&u->s.origin2, &mate->s.origin2));
    }
    return most;
}

/* The mate put 16 off into the next square: the follower stands until its look at 6500, then walks back to its line. */
TEST(wc3_follow_trail, a_follower_walks_again_at_its_next_look) {
    edict_t *mate = NULL, *u = ftr_settle("a10", 10.0f, FTR_RANGE, &mate);
    vec2_t at;
    T_NOT_NULL(u);
    if (u) {
        T_FEQ(Vector2_distance(&u->s.origin2, &mate->s.origin2), FTR_LINE, FTR_EPS);
        T_ASSERT(check_jass("put16"));
        at = u->s.origin2;
        ftr_run(u, mate, 6400);
        T_FEQ(Vector2_distance(&at, &u->s.origin2), 0.0f, 0.01f);
        ftr_run(u, mate, 6600);
        T_ASSERT(Vector2_distance(&at, &u->s.origin2) > 1.0f);
        ftr_run(u, mate, 7500);
        T_FEQ(Vector2_distance(&u->s.origin2, &mate->s.origin2), FTR_LINE, FTR_EPS);
    }
    game.constants.followRange = FTR_RANGE;
}

/* The mate put 16 off inside its square (40 above the line below it): the follower stands 378 from it for good. */
TEST(wc3_follow_trail, a_unit_moved_inside_its_square_is_not_followed) {
    edict_t *mate = NULL, *u = ftr_settle("a40", 40.0f, FTR_RANGE, &mate);
    vec2_t at;
    T_NOT_NULL(u);
    if (u) {
        T_ASSERT(check_jass("put16"));
        at = u->s.origin2;
        ftr_run(u, mate, 8000);
        T_FEQ(Vector2_distance(&at, &u->s.origin2), 0.0f, 0.01f);
        T_FEQ(Vector2_distance(&u->s.origin2, &mate->s.origin2), FTR_LINE + 16.0f, FTR_EPS);
    }
}

/* FollowRange 450: from 450 the follow stops at half its gap (256); the mate put 30 off into the next square leaves a
 * gap of 224, inside FollowRange, so the follower stands (1.29.2 stood for mates put 16 to 100 off). */
TEST(wc3_follow_trail, a_look_takes_followrange_not_the_half_gap) {
    edict_t *mate = NULL, *u = ftr_settle("a10", 10.0f, 450.0f, &mate);
    vec2_t at;
    T_NOT_NULL(u);
    if (u) {
        T_FEQ(Vector2_distance(&u->s.origin2, &mate->s.origin2), (450.0f - 2 * FTR_FOOT) / 2 + 2 * FTR_FOOT, FTR_EPS);
        T_ASSERT(check_jass("put30"));
        at = u->s.origin2;
        ftr_run(u, mate, 8000);
        T_FEQ(Vector2_distance(&at, &u->s.origin2), 0.0f, 0.01f);
    }
    game.constants.followRange = FTR_RANGE;
}

/* The mate walks 800 south at the follower's speed: the follower trails it at its line plus what it walks in a look's
 * 0.5 s (1.29.2 499), not at its line, and ends at the line once the mate stops. */
TEST(wc3_follow_trail, a_walking_unit_is_trailed_by_half_a_second) {
    edict_t *mate = NULL, *u = ftr_settle("a10", 10.0f, FTR_RANGE, &mate);
    float most;
    T_NOT_NULL(u);
    if (u) {
        T_ASSERT(check_jass("walk"));
        most = ftr_run(u, mate, 9000);
        T_ASSERT(most > FTR_LINE + 0.5f * FTR_SPEED - 2 * FTR_EPS);
        T_ASSERT(most < FTR_LINE + 0.6f * FTR_SPEED + FTR_EPS);
        ftr_run(u, mate, 11000);
        T_FEQ(Vector2_distance(&u->s.origin2, &mate->s.origin2), FTR_LINE, FTR_EPS);
    }
}

/* Where the mate stood at the last look and when the follow began come back from a save. */
TEST(wc3_follow_trail, the_last_look_round_trips_a_save) {
    cstring_t filename = Test_TempPath("wc3-follow-trail-save.bin");
    edict_t *mate = NULL, *u = ftr_settle("a10", 10.0f, FTR_RANGE, &mate);
    uint32_t const index = u ? (uint32_t)(u - g_edicts) : 0;
    vec2_t goal;
    T_NOT_NULL(u);
    if (u) {
        goal = u->orders->follow_goal;
        T_FEQ(goal.y, mate->s.origin2.y, 0.01f);
        T_EQ(u->orders->follow_since, (uint32_t)FTR_START);
        T_ASSERT(WriteGame(filename));
        u->orders->follow_goal = (vec2_t){ 0 };
        u->orders->follow_since = 0;
        T_ASSERT(ReadGame(filename));
        T_FEQ(g_edicts[index].orders->follow_goal.y, goal.y, 0.01f);
        T_EQ(g_edicts[index].orders->follow_since, (uint32_t)FTR_START);
        remove(filename);
    }
}

#endif
