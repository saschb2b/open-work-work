#ifdef BZ_TESTS
/*
 * t_move_start_update.c — #1491: a standing walker starts on a 30 ms movement update, not at the start of its tick.
 *
 * 1.29.2 moves a unit on one global 0.03 s update. A Peasant standing still and ordered to move turns on each update
 * after the order, and starts translating on the first update that finds it already within its prop window, then
 * walks on smoothly (docs/games/warcraft-3/move-end-point.md). Facing its goal, it starts on the first update
 * after the order; turned 90 degrees, on the second; turned 180, on the fifth. The engine moved it a whole 100 ms step
 * in the order's tick, including the time before the order.
 *
 * Covered, through the JASS order and G_RunFrame with game time on the 30 ms grid (updates at 1020, 1050, 1080 ms...):
 * an order between ticks walks from the tick's first update; a 180 degree turn starts on the fifth update; an order a
 * timer gives inside a tick starts on the first update after it; a walker that stepped the tick before keeps a whole
 * step.
 */
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"

bool run_test_jass(cstring_t src);
void reset_entities(void);
void setup_test_world(void);

#define MSU_SPEED 190.0f // world units a second; the Peasant's movement speed in UnitData
#define MSU_TURN 0.6f // radians an update; the Peasant's UnitData turnRate
#define MSU_WINDOW 60.0f // degrees; the Peasant's UnitData propWin
#define MSU_START 1000 // ms; game time of the order, 20 ms before an update

/* A Peasant at the origin facing `facing` degrees, on open ground, at game time MSU_START. */
static edict_t *msu_peasant(float facing) {
    enum { SIDE = 192 };
    static uint8_t cells[SIDE * SIDE];
    char src[256];
    edict_t *unit = NULL;
    memset(cells, 0, sizeof(cells));
    reset_entities();
    setup_test_world();
    CM_SetupTestPathmap(SIDE, SIDE, cells);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = {-3072, -3072}, .max = {3072, 3072}));
    gi.ClearWorld();
    level.time = MSU_START;
    snprintf(src, sizeof(src), "function main takes nothing returns nothing\n"
             "  call CreateUnit(Player(0), 'hpea', 0., 0., %.1f)\nendfunction\n", facing);
    T_ASSERT(run_test_jass(src));
    FILTER_EDICTS(ent, ent->inuse && ent->class_id == MAKEFOURCC('h','p','e','a')) unit = ent;
    T_NOT_NULL(unit);
    if (!unit) return NULL;
    unit->collision = 16;
    unit->unitinfo.MoveSpeed = MSU_SPEED;
    unit->unitinfo.TurnSpeed = MSU_TURN;
    unit->unitinfo.PropWindow = DEG2RAD(MSU_WINDOW);
    level.started = level.scriptsStarted = true;
    return unit;
}

/* Orders the Peasant 1000 east, now or from a timer `delay` seconds into the next tick. */
static void msu_order(float delay) {
    char src[640];
    snprintf(src, sizeof(src), "function msu_go takes nothing returns nothing\n"
             "  local group g = CreateGroup()\n"
             "  call GroupEnumUnitsOfPlayer(g, Player(0), null)\n"
             "  call BJassAssert(IssuePointOrder(FirstOfGroup(g), \"move\", 1000., 0.), \"move\")\n"
             "endfunction\n"
             "function main takes nothing returns nothing\n"
             "  if %d == 1 then\n"
             "    call TimerStart(CreateTimer(), %.3f, false, function msu_go)\n"
             "  else\n"
             "    call msu_go()\n"
             "  endif\n"
             "endfunction\n", delay > 0, delay);
    T_ASSERT(run_test_jass(src));
}

static void msu_tick(void) {
    level.time += FRAMETIME;
    globals.RunFrame();
}

static void msu_end(void) {
    reset_entities();
    setup_test_world();
}

/* Facing its goal and ordered between ticks, it walks from the tick's first update, 1020 ms: 80 ms of the tick. */
TEST(wc3_move_start_update, a_walker_facing_its_goal_starts_on_the_first_update) {
    edict_t *unit = msu_peasant(0);
    if (!unit) return;
    msu_order(0);
    msu_tick();
    T_FEQ(unit->s.origin2.x, MSU_SPEED * 0.08f, 0.01f);
    msu_tick();
    T_FEQ(unit->s.origin2.x, MSU_SPEED * 0.18f, 0.01f);
    msu_end();
}

/* Turned away it turns 0.6 rad on each update, 1020 to 1110 ms, and starts on the fifth, 1140 ms, the first to find it
 * within 60 degrees: 60 ms of the second tick. */
TEST(wc3_move_start_update, a_walker_turned_away_starts_on_the_fifth_update) {
    edict_t *unit = msu_peasant(180);
    if (!unit) return;
    msu_order(0);
    msu_tick();
    T_FEQ(unit->s.origin2.x, 0, 0.01f);
    msu_tick();
    T_FEQ(unit->s.origin2.x, MSU_SPEED * 0.06f, 0.01f);
    T_FEQ(unit->facing, 0, 0.001f); /* the gameplay facing; m_facing.c turns the drawn s.angle after it */
    msu_end();
}

/* A timer that orders it at 1050 ms, inside the tick, starts it on the update after, 1080 ms: 20 ms of the tick. */
TEST(wc3_move_start_update, an_order_inside_a_tick_starts_on_the_update_after_it) {
    edict_t *unit = msu_peasant(0);
    if (!unit) return;
    msu_order(0.05f);
    msu_tick();
    T_FEQ(unit->s.origin2.x, MSU_SPEED * 0.02f, 0.01f);
    msu_end();
}

TEST(wc3_move_start_update, an_order_after_the_last_update_waits) {
    edict_t *unit = msu_peasant(0);
    if (!unit) return;
    msu_order(0.09f);
    msu_tick();
    T_FEQ(unit->s.origin2.x, 0, 0.01f);
    msu_tick();
    T_FEQ(unit->s.origin2.x, MSU_SPEED * 0.09f, 0.01f);
    msu_end();
}

/* A walker that stepped the tick before, ordered on to a new point, keeps a whole step. */
TEST(wc3_move_start_update, a_walker_ordered_on_keeps_a_whole_step) {
    edict_t *unit = msu_peasant(0);
    if (!unit) return;
    msu_order(0);
    msu_tick();
    msu_tick();
    float const x = unit->s.origin2.x;
    msu_order(0);
    msu_tick();
    T_FEQ(unit->s.origin2.x - x, MSU_SPEED * 0.1f, 0.01f);
    msu_end();
}
#endif
