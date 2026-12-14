#ifdef BZ_TESTS
/*
 * t_move_end_short.c — a point move ends short of its point as 1.29.2's does (#1601).
 *
 * Measured in 1.29.2 on Lost Temple (tools/parity/probes/move-end.j, every 0.01 s): a move ends at the first 0.03 s
 * update of the walk, counted from its first step, that leaves the unit within 16 of its point, and it stands there.
 * A Footman (270) ordered 300 north stood 8.41 short, 100 north 10.90 short, 200 north 13.71 short; a Knight (350)
 * 300 north 6.03 short. Open Work Work's reached every point. Covered through IssuePointOrder and the real frame:
 * the walk ends with the unit standing that far short, its order done; a point within 16 ends the order in place.
 */

#include <math.h>
#include "t_utils.h"
#include <string.h>
#include "test.h"
#include "../g_local.h"

bool run_test_jass(cstring_t src);
bool check_jass(cstring_t func);
void reset_entities(void);
void setup_test_world(void);

#define MES_CELLS 128 // pathmap cells per side; 4096 world units of open ground round the walks
#define MES_TICKS 30 // ticks of 100 ms; 3 s, past the longest walk (300 at 270, 1.1 s)
#define MES_COUNT 5 // walkers: the four measured cases and one ordered within 16
#define MES_TOL 0.1f // world units; the cases' 1.29.2 shortfall to two decimals, less its rounding

static uint8_t mes_cells[MES_CELLS * MES_CELLS];

/* Each Footman's speed, distance north and the shortfall 1.29.2's stood at (move-end.j; the last one ordered 10
 * north ends in place). */
static struct { float speed, dist, short_by; } const mes_case[MES_COUNT] = {
    { 270.0f, 300.0f, 8.4f },
    { 270.0f, 100.0f, 10.9f },
    { 270.0f, 200.0f, 13.7f },
    { 350.0f, 300.0f, 6.0f }, /* a Knight's speed on the fixture's Footman */
    { 270.0f, 10.0f, 10.0f },
};

TEST(wc3_move_end_short, a_point_move_ends_at_the_first_update_within_16_of_its_point) {
    edict_t *units[MES_COUNT] = { 0 };
    char src[2048];
    int len;

    reset_entities();
    setup_test_world();
    memset(mes_cells, 0, sizeof(mes_cells));
    CM_SetupTestPathmap(MES_CELLS, MES_CELLS, mes_cells);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = {-MES_CELLS * 16.0f, -MES_CELLS * 16.0f}, .max = {MES_CELLS * 16.0f, MES_CELLS * 16.0f}));
    gi.ClearWorld();
    level.time = 1000;
    level.started = level.scriptsStarted = true;
    len = snprintf(src, sizeof(src), "globals\n  unit array mes_u\nendglobals\nfunction main takes nothing returns nothing\nendfunction\nfunction place takes nothing returns nothing\n");
    FOR_LOOP(i, MES_COUNT)
        len += snprintf(src + len, sizeof(src) - len, "  set mes_u[%u] = CreateUnit(Player(0), 'hfoo', %d.0, 0.0, 90.0)\n", (unsigned)i, (int)i * 200 - 400);
    len += snprintf(src + len, sizeof(src) - len, "endfunction\nfunction go takes nothing returns nothing\n");
    FOR_LOOP(i, MES_COUNT)
        len += snprintf(src + len, sizeof(src) - len, "  call BJassAssert(IssuePointOrder(mes_u[%u], \"move\", %d.0, %.1f), \"ordered\")\n", (unsigned)i, (int)i * 200 - 400, mes_case[i].dist);
    snprintf(src + len, sizeof(src) - len, "endfunction\n");
    T_ASSERT(run_test_jass(src) && check_jass("place"));
    FOR_LOOP(i, globals.num_edicts) {
        edict_t *ent = g_edicts + i;
        int const slot = (int)(ent->s.origin2.x + 400.0f) / 200;
        if (ent->inuse && ent->unit_state && ent->s.origin2.y == 0.0f && slot >= 0 && slot < MES_COUNT)
            units[slot] = ent, ent->collision = 31.0f, ent->unitinfo.MoveSpeed = mes_case[slot].speed;
    }
    FOR_LOOP(i, MES_COUNT) T_NOT_NULL(units[i]);
    T_ASSERT(check_jass("go"));
    FOR_LOOP(tick, MES_TICKS) {
        level.time += FRAMETIME;
        globals.RunFrame();
    }
    FOR_LOOP(i, MES_COUNT) {
        if (!units[i]) continue;
        float const left = mes_case[i].dist - units[i]->s.origin2.y;
        fprintf(stderr, "wc3_move_end_short: case %u stood %.2f short, 1.29.2 %.2f\n", (unsigned)i, left, mes_case[i].short_by);
        T_FEQ(left, mes_case[i].short_by, MES_TOL);
        T_ASSERT(units[i]->currentmove && units[i]->currentmove->think == ai_stand);
    }
    reset_entities();
    setup_test_world();
}
#endif
