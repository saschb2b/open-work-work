#ifdef BZ_TESTS

/* Where a follow stops, #1571 and #1595. 1.29.2, measured with tools/parity/probes/follow-stop.j, follow-stop-2.j and
 * follow-near.j (FollowRange 200, 300 and 450 through a war3mapMisc.txt): a unit of player 0 given
 * IssueTargetOrder(u, "move", mate) at a paused own Footman due south stops on a gap between the two collision edges.
 * Begun beyond FollowRange, edge to edge, it stops on FollowRange: 356 to 362 between Footman centres (collisions 31)
 * with FollowRange 300, 255 with 200, 506 with 450. Begun inside, it walks half the gap whatever FollowRange: a
 * Footman 190 from 320, 128 from 200, 102 from 150; a Peasant (collision 16) 183 from 320. The engine stopped at
 * FollowRange + 64 between centres from far, at FollowRange from 320 and stood still from 200. */

#include "../g_local.h"
#include "jass/jass.h"
#include "shared/test.h"
#include "t_utils.h"

#define FST_RANGE 300.0f // world units; MiscData FollowRange, retail's and the default
#define FST_FOOT 31.0f // world units; 1.29.2's UnitBalance collision of hfoo (the fixture's row has none)
#define FST_PEASANT 16.0f // world units; 1.29.2's UnitBalance collision of hpea
#define FST_LINE 1.0f // world units; the step that would cross the line lands on it, so it stands within this
#define FST_FRAMES 60 // frames; the bound of the walk, above the 24 a Footman needs from 1000 away

void G_RunEntities(void);
bool check_jass(cstring_t func);
bool WriteGame(cstring_t filename);
bool ReadGame(cstring_t filename);

/* A follower `u` (a Footman or a Peasant) facing south and its paused Footman mate `dist` south of it; `go` follows. */
static cstring_t const fst_jass =
    "globals\n"
    "  unit u = null\n"
    "  unit mate = null\n"
    "endglobals\n"
    "function main takes nothing returns nothing\n"
    "endfunction\n"
    "function place takes integer id, real dist returns nothing\n"
    "  set u = CreateUnit(Player(0), id, 0.0, 0.0, 270.0)\n"
    "  set mate = CreateUnit(Player(0), 'hfoo', 0.0, -dist, 90.0)\n"
    "  call PauseUnit(mate, true)\n"
    "endfunction\n"
    "function go takes nothing returns nothing\n"
    "  call BJassAssert(IssueTargetOrder(u, \"move\", mate), \"the follow was refused\")\n"
    "endfunction\n"
    "function f150 takes nothing returns nothing\n"
    "  call place('hfoo', 150.0)\n"
    "endfunction\n"
    "function f200 takes nothing returns nothing\n"
    "  call place('hfoo', 200.0)\n"
    "endfunction\n"
    "function f320 takes nothing returns nothing\n"
    "  call place('hfoo', 320.0)\n"
    "endfunction\n"
    "function f400 takes nothing returns nothing\n"
    "  call place('hfoo', 400.0)\n"
    "endfunction\n"
    "function f700 takes nothing returns nothing\n"
    "  call place('hfoo', 700.0)\n"
    "endfunction\n"
    "function f1000 takes nothing returns nothing\n"
    "  call place('hfoo', 1000.0)\n"
    "endfunction\n"
    "function p320 takes nothing returns nothing\n"
    "  call place('hpea', 320.0)\n"
    "endfunction\n";

static edict_t *fst_find(float y) {
    FOR_LOOP(i, globals.num_edicts)
        if (g_edicts[i].inuse && g_edicts[i].unit_state && g_edicts[i].s.origin2.y == y)
            return &g_edicts[i];
    return NULL;
}

/* Places the follower and its mate `dist` south by the script's `place` with 1.29.2's collisions, under FollowRange
 * `range`, and gives the follow; the follower, or NULL. */
static edict_t *fst_place(cstring_t place, float dist, float range) {
    edict_t *u, *mate;
    reset_entities();
    setup_test_world();
    memset(level.alliances, 0, sizeof(level.alliances));
    level.time = 5000;
    game.constants.followRange = range;
    g_edicts[0].client->ps.number = 0;
    if (!run_test_jass(fst_jass) || !check_jass(place) || !(u = fst_find(0.0f)) || !(mate = fst_find(-dist)))
        return NULL;
    u->collision = u->class_id == MAKEFOURCC('h','p','e','a') ? FST_PEASANT : FST_FOOT;
    mate->collision = FST_FOOT;
    return check_jass("go") ? u : NULL;
}

/* The centre distance at which the follower stands once it stopped moving, or -1 when it was refused or never
 * stopped within FST_FRAMES. FollowRange is put back after. */
static float fst_stand(cstring_t place, float dist, float range) {
    edict_t *u = fst_place(place, dist, range), *mate = fst_find(-dist);
    vec2_t last;
    float d = -1.0f;
    FOR_LOOP(i, u && mate ? FST_FRAMES : 0) {
        last = u->s.origin2;
        level.time += FRAMETIME;
        G_RunEntities();
        if (i > 0 && Vector2_distance(&last, &u->s.origin2) < 0.01f) {
            d = Vector2_distance(&u->s.origin2, &mate->s.origin2);
            break;
        }
    }
    game.constants.followRange = FST_RANGE;
    return d;
}

/* From far the follower stops with FollowRange between the collision edges: 362 between Footman centres
 * (1.29.2 356 to 362), from 400 and 1000 alike. */
TEST(wc3_follow_stop, a_far_follow_stops_on_followrange_edge_to_edge) {
    T_FEQ(fst_stand("f400", 400.0f, FST_RANGE), FST_RANGE + 2 * FST_FOOT, FST_LINE);
    T_FEQ(fst_stand("f1000", 1000.0f, FST_RANGE), FST_RANGE + 2 * FST_FOOT, FST_LINE);
}

/* The line moves with FollowRange: 262 with 200 and 512 with 450 (1.29.2 255 and 506), from 700. */
TEST(wc3_follow_stop, the_far_line_follows_followrange) {
    T_FEQ(fst_stand("f700", 700.0f, 200.0f), 200.0f + 2 * FST_FOOT, FST_LINE);
    T_FEQ(fst_stand("f700", 700.0f, 450.0f), 450.0f + 2 * FST_FOOT, FST_LINE);
}

/* From inside FollowRange the follower walks half the gap: 191 from 320, 131 from 200 and 106 from 150 (1.29.2 190,
 * 128 and 102). Before, it stopped at FollowRange from 320 and stood still from 200 and 150. */
TEST(wc3_follow_stop, a_near_follow_walks_half_the_gap) {
    static float const start[] = { 320.0f, 200.0f, 150.0f };
    static cstring_t const place[] = { "f320", "f200", "f150" };
    FOR_LOOP(i, 3)
        T_FEQ(fst_stand(place[i], start[i], FST_RANGE), (start[i] + 2 * FST_FOOT) / 2, FST_LINE);
}

/* The half gap does not depend on FollowRange: from 320 under 450 the same 191 (1.29.2 190); under 200, 320 is a far
 * start and stops on that line, 262 (1.29.2 255). */
TEST(wc3_follow_stop, the_half_gap_ignores_followrange) {
    T_FEQ(fst_stand("f320", 320.0f, 450.0f), (320.0f + 2 * FST_FOOT) / 2, FST_LINE);
    T_FEQ(fst_stand("f320", 320.0f, 200.0f), 200.0f + 2 * FST_FOOT, FST_LINE);
}

/* The gap is between the collisions: a Peasant (16) stops 183.5 from 320 (1.29.2 183). */
TEST(wc3_follow_stop, the_gap_is_between_collision_edges) {
    T_FEQ(fst_stand("p320", 320.0f, FST_RANGE), (320.0f + FST_PEASANT + FST_FOOT) / 2, FST_LINE);
}

/* Where a follow stops is set as it begins and survives a save. */
TEST(wc3_follow_stop, the_stop_gap_round_trips_a_save) {
    cstring_t filename = Test_TempPath("wc3-follow-stop-save.bin");
    edict_t *u = fst_place("f320", 320.0f, FST_RANGE);
    uint32_t const index = u ? (uint32_t)(u - g_edicts) : 0;
    T_NOT_NULL(u);
    if (u) {
        T_FEQ(u->orders->follow_gap, (320.0f - 2 * FST_FOOT) / 2, 0.001f);
        T_ASSERT(WriteGame(filename));
        u->orders->follow_gap = 0.0f; /* only the save can bring it back */
        T_ASSERT(ReadGame(filename));
        T_FEQ(g_edicts[index].orders->follow_gap, (320.0f - 2 * FST_FOOT) / 2, 0.001f);
        remove(filename);
    }
    game.constants.followRange = FST_RANGE;
}

#endif
