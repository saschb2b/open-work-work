#ifdef BZ_TESTS
/*
 * t_move_unreachable_goal.c — where a unit ordered to a point it cannot reach stops, as measured in 1.29.2 (issue #685,
 * docs/games/warcraft-3/move-unreachable-goal.md).
 *
 * The probe (tools/parity/probes/unreachable.j) closes cells round (0, 0) and orders one unit there from outside.
 * 1.29.2 stops it against the face toward its start when the faces are equally near the goal's cell and walks round
 * to a nearer face however long the walk.
 * Open Work Work took the first closest cell its ring scan found, whatever the start: the same face for every unit of
 * one size, and the far face of a closed ring.
 *
 * Covered (IssuePointOrder through the JASS native, then the real G_RunFrame scheduler) on an open flat map: the
 * Peasant, Footman, Knight and Tauren sizes at the 24x24-cell square from each side, the Knight and the Peasant at
 * bars of growing length, the Knight at the larger squares 1.29.2 walks round, and the closed ring; every unit ends
 * within a cell of 1.29.2's point and stops. Squares of 40, 56 and 64 cells, which 1.29.2 does not walk round, are
 * not: no bound fits them (move-unreachable-goal.md).
 */

#include <math.h>
#include "t_utils.h"
#include <string.h>
#include "test.h"
#include "../g_local.h"

bool run_test_jass(cstring_t src);
void reset_entities(void);
void setup_test_world(void);
edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
bool move_selectlocation(edict_t *clent, vec2_t const *location);

#define UG_CELLS 128 // pathmap cells per side; 4096 world units, -2048 .. 2048
#define UG_CELL 32.0f // world units; one pathing cell
#define UG_TOLERANCE 34.0f // world units; a cell and the 2 units retail's end wanders round its chosen point
#define UG_RUN_TICKS 300 // ticks of 100 ms; 30 s, longer than the probe's 23 s per scene
#define UG_SPEED 270.0f // world units/s; the Footman's speed, which every size here walks at

static uint8_t ug_cells[UG_CELLS * UG_CELLS];
static bool ug_click; /* order by a player's click on the selected unit (move_selectlocation), not by JASS */

/* Close (or, with ring > 0, close only the outer ring cells of) every cell of x0 .. x1, y0 .. y1 in world units. */
static void ug_shape(float x0, float y0, float x1, float y1, int ring) {
    for (int cy = 0; cy < UG_CELLS; cy++) {
        for (int cx = 0; cx < UG_CELLS; cx++) {
            float const x = -UG_CELLS * 16.0f + cx * UG_CELL + 16.0f, y = -UG_CELLS * 16.0f + cy * UG_CELL + 16.0f;
            bool const in = x > x0 && x < x1 && y > y0 && y < y1;
            bool const edge = x < x0 + ring * UG_CELL || x > x1 - ring * UG_CELL ||
                y < y0 + ring * UG_CELL || y > y1 - ring * UG_CELL;
            ug_cells[cy * UG_CELLS + cx] = in && (!ring || edge) ? CM_PATHING_UNWALKABLE : 0;
        }
    }
}

/* One probe scene: the shape, a unit of the given collision at (sx, sy) ordered to (gx, gy); its end point. */
static vec2_t ug_run(float radius, float sx, float sy, float gx, float gy) {
    char script[1024];
    edict_t *unit = NULL;

    reset_entities();
    setup_test_world();
    CM_SetupTestPathmap(UG_CELLS, UG_CELLS, ug_cells);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = {-UG_CELLS * 16.0f, -UG_CELLS * 16.0f},
                                          .max = {UG_CELLS * 16.0f, UG_CELLS * 16.0f}));
    gi.ClearWorld();
    level.time = 1000;
    snprintf(script, sizeof(script),
             "globals\n"
             "  unit ugUnit = null\n"
             "endglobals\n"
             "function ugOrder takes nothing returns nothing\n"
             "  call BJassAssert(IssuePointOrder(ugUnit, \"move\", %.1f, %.1f), \"order taken\")\n"
             "endfunction\n"
             "function main takes nothing returns nothing\n"
             "  set ugUnit = CreateUnit(Player(0), 'hfoo', %.1f, %.1f, 0.0)\n"
             "endfunction\n", gx, gy, sx, sy);
    T_ASSERT(run_test_jass(script));
    FOR_LOOP(i, globals.num_edicts) {
        edict_t *ent = g_edicts + i;
        if (ent->inuse && ent->class_id == MAKEFOURCC('h','f','o','o'))
            unit = ent;
    }
    T_NOT_NULL(unit);
    if (!unit)
        return (vec2_t){ 0 };
    unit->collision = radius, unit->unitinfo.MoveSpeed = UG_SPEED;
    if (ug_click) {
        edict_t *clent = alloc_test_unit(0, 0.0f, 0.0f);
        clent->client = &game.clients[0];
        unit->selected = 1 << clent->client->ps.number;
        T_ASSERT(move_selectlocation(clent, &MAKE(vec2_t, gx, gy)));
    } else {
        jass_callbyname(level.vm, "ugOrder", true);
    }
    jass_runevents(level.vm);
    G_RunEvents();
    T_ASSERT(!jass_rterror_pending(level.vm));
    for (int tick = 0; tick < UG_RUN_TICKS && unit->movement; tick++) {
        level.started = level.scriptsStarted = true;
        level.time += FRAMETIME;
        globals.RunFrame();
    }
    T_NULL(unit->movement); /* it stopped: 1.29.2's order reads 0 at the scene's end */
    return unit->s.origin2;
}

static void ug_expect(vec2_t end, float x, float y) {
    T_FEQ(end.x, x, UG_TOLERANCE);
    T_FEQ(end.y, y, UG_TOLERANCE);
}

/* c2, c3, c13, c14: a Peasant stops at the face toward its start, from each side. */
TEST(wc3_move_unreachable_goal, a_peasant_stops_at_the_face_toward_its_start) {
    ug_shape(-384, -384, 384, 384, 0);
    ug_expect(ug_run(16, -1200, 0, 0, 0), -411, 24);
    ug_expect(ug_run(16, 0, -1200, 0, 0), 24, -412);
    ug_expect(ug_run(16, 1200, 0, 0, 0), 444, 16);
    ug_expect(ug_run(16, 0, 1200, 0, 0), 16, 445);
}

/* c15, c17, c22, c24: the Footman and the Tauren keep their side too, the Tauren a size farther out. */
TEST(wc3_move_unreachable_goal, footman_and_tauren_keep_their_side) {
    ug_shape(-384, -384, 384, 384, 0);
    ug_expect(ug_run(31, -1200, 0, 0, 0), -406, 26);
    ug_expect(ug_run(31, 1200, 0, 0, 0), 442, 16);
    ug_expect(ug_run(48, -1200, 0, 0, 0), -432, 7);
    ug_expect(ug_run(48, 1200, 0, 0, 0), 474, 16);
}

/* c12, c19: the Knight's + side faces are a cell nearer the goal's cell, and it walks round to them. */
TEST(wc3_move_unreachable_goal, a_knight_walks_round_to_the_nearer_face) {
    ug_shape(-384, -384, 384, 384, 0);
    ug_expect(ug_run(32, -1200, 0, 0, 0), 7, 432);
    ug_expect(ug_run(32, 0, -1200, 0, 0), 432, 6);
}

/* c35 to c46: a Knight goes to the nearer end of a short bar and walks round longer ones to the north face, and so
 * does the Peasant ordered nearer that face. Bars 32 to 48 are one fresh order per map (move-walk-cap.j): played one
 * after another on one map, 1.29.2 kept the Knight south of bars 32 to 48 and the Peasant south of 40 and 48. */
TEST(wc3_move_unreachable_goal, a_walk_round_a_bar_is_taken) {
    ug_shape(-128, -128, 128, 128, 0);
    ug_expect(ug_run(32, 0, -900, 0, 0), 176, 0);
    ug_expect(ug_run(16, 0, -900, 0, 96), 29, 175);
    ug_shape(-256, -128, 256, 128, 0);
    ug_expect(ug_run(32, 0, -900, 0, 0), 22, 176);
    ug_expect(ug_run(16, 0, -900, 0, 96), 1, 176);
    ug_shape(-384, -128, 384, 128, 0);
    ug_expect(ug_run(32, 0, -900, 0, 0), 23, 176);
    ug_shape(-512, -128, 512, 128, 0);
    ug_expect(ug_run(32, 0, -900, 0, 0), 22, 176);
    ug_expect(ug_run(16, 0, -900, 0, 96), 1, 176);
    ug_shape(-640, -128, 640, 128, 0);
    ug_expect(ug_run(16, 0, -900, 0, 96), 29, 176);
    ug_shape(-768, -128, 768, 128, 0);
    ug_expect(ug_run(32, 0, -900, 0, 0), 27, 176);
    ug_expect(ug_run(16, 0, -900, 0, 96), 31, 176);
}

/* c47, c49: from 816 west of a 32- or 48-cell square the Knight still walks round to its nearer north face. */
TEST(wc3_move_unreachable_goal, a_knight_walks_round_a_large_square) {
    ug_shape(-512, -512, 512, 512, 0);
    ug_expect(ug_run(32, -1328, 0, 0, 0), 5, 560);
    ug_shape(-768, -768, 768, 768, 0);
    ug_expect(ug_run(32, -1584, 0, 0, 0), 1, 816);
}

/* c13, c38 by a player's click on the one selected unit, which takes the same stand point as a JASS order. */
TEST(wc3_move_unreachable_goal, a_click_takes_the_same_stand_point) {
    ug_click = true;
    ug_shape(-384, -384, 384, 384, 0);
    ug_expect(ug_run(16, 1200, 0, 0, 0), 444, 16);
    ug_shape(-512, -128, 512, 128, 0);
    ug_expect(ug_run(32, 0, -900, 0, 0), 22, 176);
    ug_click = false;
}

/* One fresh order per map (move-walk-cap.j): a Peasant 48 east of a bar 192 wide, ordered to a point 8 inside its west
 * face, walks round to that face however long the bar: 2.8 times the straight distance at 384 tall, 7 times at 1536,
 * and still on its way at 25 times. The cap of twice the straight distance kept it on the east face. */
TEST(wc3_move_unreachable_goal, a_fresh_order_walks_round_however_far) {
    ug_shape(-96, -192, 96, 192, 0);
    ug_expect(ug_run(16, 144, 0, -88, 0), -111, 29);
    ug_expect(ug_run(16, 144, 0, -24, 0), -111, 29);
    ug_shape(-96, -768, 96, 768, 0);
    ug_expect(ug_run(16, 144, 0, -88, 0), -112, 28);
    ug_shape(-384, -768, 384, 768, 0);
    ug_expect(ug_run(16, 432, 0, -376, 0), -400, 30);
}

/* c6, c31: on the bar's own axis the north face wins the tie; a closed ring is solid from every side. */
TEST(wc3_move_unreachable_goal, ties_and_the_closed_ring) {
    ug_shape(-768, -128, 768, 128, 0);
    ug_expect(ug_run(16, -1400, 0, 0, 0), 2, 176);
    ug_shape(-384, -384, 384, 384, 2);
    ug_expect(ug_run(16, 1200, 0, 0, 0), 445, 16);
}
#endif
