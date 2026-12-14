#ifdef BZ_TESTS

/* Where a follow stops, #1571. 1.29.2, measured with tools/parity/probes/follow-stop.j and follow-stop-2.j: a Footman of
 * player 0 given IssueTargetOrder(u, "move", mate) at a paused own Footman due south 366 to 1000 away stood 356 to 362
 * from it (centre to centre), with MiscData FollowRange 300; a Knight follower and a Knight mate the same. The engine
 * walked to FollowRange and stood 276 to 299 from it. */

#include "../g_local.h"
#include "jass/jass.h"
#include "shared/test.h"
#include "t_utils.h"

#define FST_RANGE 300.0f // world units; MiscData FollowRange, retail's and the default
#define FST_NEAR 356.0f // world units; the nearest 1.29.2's followers stood from 366 to 1000 away
#define FST_FAR 364.0f // world units; FollowRange + 64, the farthest start 1.29.2 still stopped from (362 walked in)
#define FST_FRAMES 60 // frames; the bound of the walk, above the 24 a Footman needs from 1000 away

void G_RunEntities(void);
bool check_jass(cstring_t func);

/* A Footman `u` facing south and its paused mate `mate` `dist` south of it. */
static cstring_t const fst_jass =
    "globals\n"
    "  unit u = null\n"
    "  unit mate = null\n"
    "endglobals\n"
    "function main takes nothing returns nothing\n"
    "endfunction\n"
    "function place takes real dist returns nothing\n"
    "  set u = CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 270.0)\n"
    "  set mate = CreateUnit(Player(0), 'hfoo', 0.0, -dist, 90.0)\n"
    "  call PauseUnit(mate, true)\n"
    "  call BJassAssert(IssueTargetOrder(u, \"move\", mate), \"the follow was refused\")\n"
    "endfunction\n"
    "function place400 takes nothing returns nothing\n"
    "  call place(400.0)\n"
    "endfunction\n"
    "function place1000 takes nothing returns nothing\n"
    "  call place(1000.0)\n"
    "endfunction\n";

static edict_t *fst_find(float y) {
    FOR_LOOP(i, globals.num_edicts)
        if (g_edicts[i].inuse && g_edicts[i].class_id == MAKEFOURCC('h','f','o','o') && g_edicts[i].s.origin2.y == y)
            return &g_edicts[i];
    return NULL;
}

/* The centre distance at which the follower stands once it stopped moving, or -1 when it was refused or never
 * stopped within FST_FRAMES. */
static float fst_stand(cstring_t place, float dist) {
    edict_t *u, *mate;
    vec2_t last;
    reset_entities();
    setup_test_world();
    memset(level.alliances, 0, sizeof(level.alliances));
    level.time = 5000;
    game.constants.followRange = FST_RANGE;
    g_edicts[0].client->ps.number = 0;
    if (!run_test_jass(fst_jass) || !check_jass(place) || !(u = fst_find(0.0f)) || !(mate = fst_find(-dist)))
        return -1.0f;
    FOR_LOOP(i, FST_FRAMES) {
        last = u->s.origin2;
        level.time += FRAMETIME;
        G_RunEntities();
        if (i > 0 && Vector2_distance(&last, &u->s.origin2) < 0.01f)
            return Vector2_distance(&u->s.origin2, &mate->s.origin2);
    }
    return -1.0f;
}

/* From 400 away the follower stops on 1.29.2's line, not at FollowRange. */
TEST(wc3_follow_stop, a_follow_from_400_stops_near_360) {
    float const d = fst_stand("place400", 400.0f);
    T_ASSERT(d >= FST_NEAR && d <= FST_FAR);
}

/* From 1000 away the same line. */
TEST(wc3_follow_stop, a_follow_from_1000_stops_near_360) {
    float const d = fst_stand("place1000", 1000.0f);
    T_ASSERT(d >= FST_NEAR && d <= FST_FAR);
}

#endif
