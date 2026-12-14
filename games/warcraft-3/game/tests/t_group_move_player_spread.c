#ifdef BZ_TESTS
/*
 * t_group_move_player_spread.c — a player's right-click move spreads the selection over the same grid as a script's
 * GroupPointOrder, as 1.29.2 does (issue #753).
 *
 * Measured in 1.29.2 on a flat map (docs/games/warcraft-3/group-order-spread.md, tools/parity/probes/player-move.j):
 * a selection of Footmen right-clicked on the ground 2500 east of it stands in GroupPointOrder's grid, columns 4c + 64
 * apart across the travel and rows 2c + 80 along it for the largest collision c. 4 Footmen stand 2 x 2, 188 by 144; 8
 * in three rows with two on the back row's outer places; 12 in 4 columns of 3, whether they started in a block or a
 * column, mean 225 from the click. Footmen with Knights are spaced as Knights. Open Work Work gave a player's move
 * compact slots 2c + 8 apart, so 12 Footmen stood about 70 apart.
 *
 * Covered through move_selectlocation, the right-click handler: the slots for 4, 8 and 12 Footmen and a Footman and
 * Knight mix, and the real G_RunFrame scheduler walking 12 Footmen onto them.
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

#define PG_FOOTMAN_RADIUS 31.0f // world units; the Footman's collision in 1.29.2's UnitBalance.slk
#define PG_KNIGHT_RADIUS 32.0f // world units; the Knight's
#define PG_FOOTMAN_SPEED 270.0f // world units/s; the Footman's speed
#define PG_CLICK_X 1000.0f // world units; the right-click's point, 2500 east of the block
#define PG_SLOT_TOLERANCE 1.0f // world units; a slot is the grid's point
#define PG_SPREAD 225.0f // world units; 1.29.2's mean distance of 12 Footmen from the click once they stopped
#define PG_SPREAD_TOLERANCE 0.1f // fraction; 1.29.2's units stop 10 to 15 short of their slots
#define PG_RUN_TICKS 200 // ticks of 100 ms; ample for the 2500-unit walk at 270/s
#define PG_CELLS 128 // pathmap cells per side; 4096 world units, room for the walk

static uint8_t pg_cells[PG_CELLS * PG_CELLS];

/* An empty 4096-unit world with rows x cols Footmen of Player 0 around (-1500, 0), rows along x, all selected by the
 * first client; when mixed, every second one has the Knight's size. Answers the client's edict. */
static edict_t *pg_reset(int rows, int cols, bool mixed, uint32_t *count) {
    char script[1024];
    edict_t *clent;

    reset_entities();
    setup_test_world();
    memset(pg_cells, 0, sizeof(pg_cells));
    CM_SetupTestPathmap(PG_CELLS, PG_CELLS, pg_cells);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = {-PG_CELLS * 16.0f, -PG_CELLS * 16.0f},
                                          .max = {PG_CELLS * 16.0f, PG_CELLS * 16.0f}));
    gi.ClearWorld();
    level.time = 1000;
    snprintf(script, sizeof(script),
             "function main takes nothing returns nothing\n"
             "  local integer r = 0\n"
             "  local integer c\n"
             "  loop\n"
             "    exitwhen r >= %d\n"
             "    set c = 0\n"
             "    loop\n"
             "      exitwhen c >= %d\n"
             "      call CreateUnit(Player(0), 'hfoo', -1500.0 + (r - %d * 0.5) * 72.0, (c - %d * 0.5) * 72.0, 0.0)\n"
             "      set c = c + 1\n"
             "    endloop\n"
             "    set r = r + 1\n"
             "  endloop\n"
             "endfunction\n",
             rows, cols, rows - 1, cols - 1);
    T_ASSERT(run_test_jass(script));
    clent = alloc_test_unit(0, 0.0f, 0.0f);
    clent->client = &game.clients[0];
    clent->client->menu.order_queued = false;
    *count = 0;
    FOR_LOOP(i, globals.num_edicts) {
        edict_t *ent = g_edicts + i;
        if (!ent->inuse || ent->class_id != MAKEFOURCC('h','f','o','o')) continue;
        ent->collision = mixed && *count % 2 ? PG_KNIGHT_RADIUS : PG_FOOTMAN_RADIUS;
        ent->unitinfo.MoveSpeed = PG_FOOTMAN_SPEED;
        ent->selected = 1 << clent->client->ps.number;
        (*count)++;
    }
    return clent;
}

/* Each selected Footman's own target, and how many there are. */
static uint32_t pg_targets(vec2_t *out, edict_t **units) {
    uint32_t n = 0;
    FOR_LOOP(i, globals.num_edicts) {
        edict_t *ent = g_edicts + i;
        if (!ent->inuse || ent->class_id != MAKEFOURCC('h','f','o','o')) continue;
        T_NOT_NULL(ent->goalentity);
        if (!ent->goalentity) continue;
        units[n] = ent, out[n++] = ent->goalentity->s.origin2;
    }
    return n;
}

/* The targets are the grid's points, one each: rows rows along x, depth apart, of cols columns across, side apart; a
 * shorter back row (the smallest x) stands on the full row's outer places. The slots' mean is the click, as 1.29.2's
 * (#793: 5 and 7 Footmen stood 1.29.2's rows there, not the rows' middle). */
static void pg_expect_grid(vec2_t const *targets, uint32_t n, uint32_t cols, float side, float depth) {
    uint32_t const rows = (n + cols - 1) / cols;
    bool used[16] = { false };
    float mean = 0;
    T_ASSERT(n <= 16);
    FOR_LOOP(r, rows) mean += (float)r * (float)(r == 0 ? n - (rows - 1) * cols : cols) / (float)n;
    FOR_LOOP(r, rows) {
        uint32_t const in_row = r == 0 ? n - (rows - 1) * cols : cols;
        FOR_LOOP(c, in_row) {
            float const place = in_row > 1 ? (float)c * (float)(cols - 1) / (float)(in_row - 1) : (cols - 1) * 0.5f;
            vec2_t const want = { PG_CLICK_X + ((float)r - mean) * depth,
                                  (place - (cols - 1) * 0.5f) * side };
            bool found = false;
            FOR_LOOP(i, n) {
                if (used[i] || Vector2_distance(&targets[i], &want) > PG_SLOT_TOLERANCE) continue;
                used[i] = found = true;
                break;
            }
            T_ASSERT(found);
        }
    }
}

static float pg_mean_distance(vec2_t const *points, uint32_t n, vec2_t const *from) {
    float sum = 0;
    FOR_LOOP(i, n) sum += Vector2_distance(&points[i], from);
    return n ? sum / n : 0;
}

/* 4 Footmen stand 2 x 2, 188 apart across the travel and 142 along it (1.29.2: 188 and 144). */
TEST(wc3_group_move_player_spread, four_footmen_stand_two_by_two) {
    vec2_t const click = { PG_CLICK_X, 0.0f };
    vec2_t targets[4];
    edict_t *units[4];
    uint32_t count;
    edict_t *clent = pg_reset(2, 2, false, &count);

    T_EQ(count, 4u);
    T_ASSERT(move_selectlocation(clent, &click));
    T_EQ(pg_targets(targets, units), 4u);
    pg_expect_grid(targets, 4, 2, 4.0f * PG_FOOTMAN_RADIUS + 64.0f, 2.0f * PG_FOOTMAN_RADIUS + 80.0f);
}

/* 8 Footmen stand in three rows of three, two on the back row's outer places. */
TEST(wc3_group_move_player_spread, eight_footmen_stand_in_three_rows) {
    vec2_t const click = { PG_CLICK_X, 0.0f };
    vec2_t targets[8];
    edict_t *units[8];
    uint32_t count;
    edict_t *clent = pg_reset(4, 2, false, &count);

    T_EQ(count, 8u);
    T_ASSERT(move_selectlocation(clent, &click));
    T_EQ(pg_targets(targets, units), 8u);
    pg_expect_grid(targets, 8, 3, 4.0f * PG_FOOTMAN_RADIUS + 64.0f, 2.0f * PG_FOOTMAN_RADIUS + 80.0f);
}

/* 12 Footmen from a block or from a column across the travel stand in 4 columns of 3, and walk there: mean 225 from
 * the click, as in 1.29.2. */
TEST(wc3_group_move_player_spread, twelve_footmen_end_in_one_grid_from_a_block_or_a_column) {
    vec2_t const click = { PG_CLICK_X, 0.0f };
    int const shapes[2][2] = { { 4, 3 }, { 1, 12 } };

    FOR_LOOP(s, 2) {
        vec2_t targets[12], ends[12];
        edict_t *units[12];
        uint32_t count, n;
        int tick;
        edict_t *clent = pg_reset(shapes[s][0], shapes[s][1], false, &count);

        T_EQ(count, 12u);
        T_ASSERT(move_selectlocation(clent, &click));
        n = pg_targets(targets, units);
        T_EQ(n, 12u);
        pg_expect_grid(targets, n, 4, 4.0f * PG_FOOTMAN_RADIUS + 64.0f, 2.0f * PG_FOOTMAN_RADIUS + 80.0f);
        for (tick = 0; tick < PG_RUN_TICKS; tick++) {
            bool moving = false;
            level.started = level.scriptsStarted = true;
            level.time += FRAMETIME;
            globals.RunFrame();
            FOR_LOOP(i, n) moving |= units[i]->movement != NULL;
            if (!moving) break;
        }
        T_ASSERT(tick < PG_RUN_TICKS);
        FOR_LOOP(i, n) ends[i] = units[i]->s.origin2;
        T_FEQ(pg_mean_distance(ends, n, &click), PG_SPREAD, PG_SPREAD * PG_SPREAD_TOLERANCE);
    }
}

/* Footmen and Knights are spaced as the Knights, the group's largest collision: 193 across and 145 along. */
TEST(wc3_group_move_player_spread, footmen_and_knights_are_spaced_as_knights) {
    vec2_t const click = { PG_CLICK_X, 0.0f };
    vec2_t targets[4];
    edict_t *units[4];
    uint32_t count;
    edict_t *clent = pg_reset(2, 2, true, &count);

    T_EQ(count, 4u);
    T_ASSERT(move_selectlocation(clent, &click));
    T_EQ(pg_targets(targets, units), 4u);
    pg_expect_grid(targets, 4, 2, 4.0f * PG_KNIGHT_RADIUS + 64.0f, 2.0f * PG_KNIGHT_RADIUS + 80.0f);
}
#endif
