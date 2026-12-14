#ifdef BZ_TESTS

/* #1620: a follow whose target it cannot reach walks toward the nearest ground it can, and the follow line stops it.
 * 1.29.2, tools/parity/probes/follow-stop.j case f450 on (4)LostTemple: the Footman at (1800, -1200) stands in a pocket
 * whose only way out is a corridor 32 wide that ends 48 short of its paused mate's ground at (1776, -1680), so the
 * mate cannot be reached at collision 31 in either game. 1.29.2's follower walked east to the corridor and down it,
 * and stood 358 from the mate at 0.9 s. The engine's stood at 481: the follow restarted its walk on every tick its
 * unit played stand, so the route and the closest-reachable approach worked out each tick were dropped on the next.
 * Here the same shape: a pocket round the follower, a corridor east of it down toward the mate, two blocked rows
 * between its end and the mate's ground. */

#include "../g_local.h"
#include "jass/jass.h"
#include "shared/test.h"
#include "t_utils.h"

#define FUR_RANGE 300.0f // world units; MiscData FollowRange, retail's and the default
#define FUR_FOOT 31.0f // world units; 1.29.2's UnitBalance collision of hfoo (the fixture's row has none)
#define FUR_DIST 480.0f // world units; the mate due south, 481 in 1.29.2's f450 once placed
#define FUR_SIDE 256 // pathing cells; 8192 world units of 32 a side round the origin, open ground round the walls
#define FUR_FRAMES 40 // frames; the bound of the walk, 1.29.2's stood after 9

bool check_jass(cstring_t func);
void CM_SetupTestWorldBounds(box2_t const *bounds);

/* The model's sequences: the fixture's has none, so each frame the follower plays what it asked for, as a Footman's
 * model would. A placed unit stands, and the follow begins in that stand. */
static animation_t fur_stand = { .name = "stand" }, fur_walk = { .name = "walk" };

static cstring_t const fur_jass =
    "globals\n"
    "  unit u = null\n"
    "  unit mate = null\n"
    "endglobals\n"
    "function main takes nothing returns nothing\n"
    "endfunction\n"
    "function place takes nothing returns nothing\n"
    "  set u = CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 270.0)\n"
    "  set mate = CreateUnit(Player(0), 'hfoo', 0.0, -480.0, 90.0)\n"
    "  call PauseUnit(mate, true)\n"
    "endfunction\n"
    "function go takes nothing returns nothing\n"
    "  call BJassAssert(IssueTargetOrder(u, \"move\", mate), \"the follow was refused\")\n"
    "endfunction\n";

/* Sets the cells of world rectangle [x0, x1) x [y0, y1) to `flags`. */
static void fur_fill(uint8_t *cells, uint8_t flags, int x0, int y0, int x1, int y1) {
    for (int y = (y0 + 4096) / 32; y < (y1 + 4096) / 32; y++)
        for (int x = (x0 + 4096) / 32; x < (x1 + 4096) / 32; x++)
            cells[y * FUR_SIDE + x] = flags;
}

static edict_t *fur_find(float y) {
    FOR_LOOP(i, globals.num_edicts)
        if (g_edicts[i].inuse && g_edicts[i].unit_state && g_edicts[i].s.origin2.y == y)
            return &g_edicts[i];
    return NULL;
}

TEST(wc3_follow_unreachable, a_follow_it_cannot_reach_walks_to_the_nearest_ground_and_stops_on_the_line) {
    static uint8_t cells[FUR_SIDE * FUR_SIDE];
    edict_t *u, *mate;
    float d = -1.0f;
    reset_entities();
    setup_test_world();
    memset(cells, 0, sizeof(cells)); /* the mate's ground: the whole map */
    fur_fill(cells, CM_PATHING_UNWALKABLE, -160, -448, 224, 128); /* a wall round the follower's pocket and corridor */
    fur_fill(cells, 0, -96, -64, 160, 64); /* the pocket round the follower */
    fur_fill(cells, 0, 96, -384, 160, 64); /* the corridor east of it, down toward the mate, ending 64 short */
    CM_SetupTestPathmap(FUR_SIDE, FUR_SIDE, cells);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = {-4096, -4096}, .max = {4096, 4096}));
    gi.ClearWorld();
    memset(level.alliances, 0, sizeof(level.alliances));
    level.time = 5000;
    level.started = level.scriptsStarted = true;
    game.constants.followRange = FUR_RANGE;
    g_edicts[0].client->ps.number = 0;
    T_ASSERT(run_test_jass(fur_jass) && check_jass("place"));
    u = fur_find(0.0f), mate = fur_find(-FUR_DIST);
    T_NOT_NULL(u);
    T_NOT_NULL(mate);
    if (!u || !mate) return;
    u->collision = mate->collision = FUR_FOOT;
    u->animation = &fur_stand;
    T_ASSERT(!CM_LineIsPathableForRadiusFlags(&u->s.origin2, &mate->s.origin2, FUR_FOOT, CM_PATHING_UNWALKABLE));
    T_ASSERT(check_jass("go"));
    FOR_LOOP(i, FUR_FRAMES) {
        level.time += FRAMETIME;
        globals.RunFrame();
        if (u->animation_request && !strcmp(u->animation_request, "walk"))
            u->animation = &fur_walk;
        else if (u->animation_request && !strcmp(u->animation_request, "stand"))
            u->animation = &fur_stand;
    }
    d = Vector2_distance(&u->s.origin2, &mate->s.origin2);
    /* In the corridor, stopped on the far line: FollowRange edge to edge, 362 between Footman centres (1.29.2 358). */
    T_ASSERT(u->s.origin2.x > 96.0f);
    T_FEQ(d, FUR_RANGE + 2 * FUR_FOOT, 1.0f);
    reset_entities();
    setup_test_world();
}

#endif
