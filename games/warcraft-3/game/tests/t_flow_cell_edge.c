#ifdef BZ_TESTS
/* #3391: a walker whose shared field gives it no direction stands still until it gives one (skills/s_move.c). On Twisted
 * Meadows a Blood Mage came to stand 0.0085 west of a cell too narrow for him, beside a tree. The directions of the four
 * cells round him are blended, those of the closed ones are none, and his own cell's counted for next to nothing. He never
 * moved again, and the army that had won the game waited for him at home to the end. */
#include "test.h"
#include "t_captain_fixture.h"

#define FCE_SIZE 32.0f // world units; a Blood Mage's collision, for which three cells side by side have to be free
#define FCE_FAINT 0.001f // length; a mover takes a direction up to this for none

/* From one side of a wall to the other, too far for a mover's own search. It begins at the far edge of the last cell before
 * the wall that has room for it, west of one wall and south of the other. */
typedef struct {
    box2_t wall;
    vec2_t from, to;
} fceWalk_t;

static fceWalk_t const fce_walks[] = {
    { { { 0, -1600 }, { 64, 1600 } }, { -32.0085f, -200 }, { 1800, 0 } },
    { { { -1600, 0 }, { 1600, 32 } }, { -200, -32.0085f }, { 0, 1800 } },
};

/* That world, with the field to the walk's end that somebody of this size asked for before. */
static uint32_t fce_world(fceWalk_t const *walk, float size) {
    static uint8_t cells[CAPT_CELLS * CAPT_CELLS];
    uint32_t field = 0;
    reset_entities();
    setup_test_world();
    memset(cells, 0, sizeof(cells));
    capt_wall(cells, walk->wall);
    capt_world(cells);
    level.time = 1000;
    FOR_LOOP(turn, 16) {
        if ((field = CM_RequestHeatmapForPointFlags(NULL, &walk->to, size, CM_PATHING_UNWALKABLE))) break;
        CM_ProcessPathJobs(65536);
    }
    T_ASSERT(field);
    return field;
}

TEST(wc3_flow_cell_edge, a_walker_goes_on_wherever_it_stands_beside_a_wall) {
    FOR_LOOP(i, sizeof(fce_walks) / sizeof(*fce_walks)) {
        fceWalk_t const *walk = fce_walks + i;
        fce_world(walk, FCE_SIZE);
        edict_t *unit = capt_unit(walk->from.x, walk->from.y, CAPT_FOE);
        unit->collision = FCE_SIZE;
        T_ASSERT(unit_issueorder(unit, "move", &walk->to));
        capt_frame();
        CM_BakeStaticObstacles(); /* a tree falls somewhere: its own route is void, from here on it goes by the shared field */
        capt_put(unit, walk->from.x, walk->from.y);
        capt_run(25000);
        T_ASSERT(Vector2_distance(&unit->s.origin2, &walk->to) < 32); /* its field's last cell */
    }
}

/* At both ends and in the middle of every cell from which a mover of either size gets to the goal. */
TEST(wc3_flow_cell_edge, a_field_has_a_direction_wherever_it_reaches) {
    float const parts[] = { 0, 0.5f, 0.9998f }, sizes[] = { 0, FCE_SIZE }, half = CAPT_CELLS * 16.0f;
    FOR_LOOP(i, sizeof(fce_walks) / sizeof(*fce_walks)) FOR_LOOP(size, 2) {
        uint32_t const field = fce_world(fce_walks + i, sizes[size]);
        uint32_t asked = 0, faint = 0;
        FOR_LOOP(cell, CAPT_CELLS * CAPT_CELLS) FOR_LOOP(part, 9) {
            float const x = (cell % CAPT_CELLS + parts[part % 3]) * 32 - half;
            float const y = (cell / CAPT_CELLS + parts[part / 3]) * 32 - half;
            if (!CM_FlowCanReach(field, x, y) || CM_FlowReachedGoal(field, x, y)) continue;
            vec2_t const dir = get_flow_direction(field, x, y);
            asked++, faint += Vector2_len(&dir) <= FCE_FAINT;
        }
        T_ASSERT(asked > 9 * CAPT_CELLS * CAPT_CELLS / 2);
        T_EQ(faint, 0u);
    }
}
#endif
