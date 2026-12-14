#ifdef BZ_TESTS
/*
 * t_pause_current_order.c - a paused unit's current order reads 851973 (#1454).
 *
 * 1.29.2 (tools/parity/probes/pause-current-order.j): GetUnitCurrentOrder of an idle Footman and of one under a move
 * read 851973 from the PauseUnit(u, true) call on, on every 0.05 s tick while paused, and still in the call that
 * unpauses them. At the next tick, 0.05 s after the unpause, the idle one read 0 again and the mover 851986, its move
 * going on. The engine read the old order throughout.
 */
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "jass/jass.h"

#define PCO_FRAMES 5 // frames; 0.5 s paused, several ticks of the pause

/* pause_mine and unpause_mine pause and unpause player 0's one unit; each asserts what GetUnitCurrentOrder reads on
 * the line after the call. check_old asserts the order the unit had before the pause, `want`, is back. */
static char const pco_script[] =
    "globals\n"
    "  integer want = 0\n"
    "endglobals\n"
    "function pco_mine takes nothing returns unit\n"
    "  local group g = CreateGroup()\n"
    "  local unit u\n"
    "  call GroupEnumUnitsOfPlayer(g, Player(0), null)\n"
    "  set u = FirstOfGroup(g)\n"
    "  call DestroyGroup(g)\n"
    "  return u\n"
    "endfunction\n"
    "function pause_mine takes nothing returns nothing\n"
    "  local unit u = pco_mine()\n"
    "  set want = GetUnitCurrentOrder(u)\n"
    "  call PauseUnit(u, true)\n"
    "  call BJassAssert(GetUnitCurrentOrder(u) == 851973, \"paused \" + I2S(GetUnitCurrentOrder(u)))\n"
    "endfunction\n"
    "function check_paused takes nothing returns nothing\n"
    "  local unit u = pco_mine()\n"
    "  call BJassAssert(GetUnitCurrentOrder(u) == 851973, \"still paused \" + I2S(GetUnitCurrentOrder(u)))\n"
    "endfunction\n"
    "function unpause_mine takes nothing returns nothing\n"
    "  local unit u = pco_mine()\n"
    "  call PauseUnit(u, false)\n"
    "  call BJassAssert(GetUnitCurrentOrder(u) == 851973, \"unpaused \" + I2S(GetUnitCurrentOrder(u)))\n"
    "endfunction\n"
    "function check_old takes nothing returns nothing\n"
    "  local unit u = pco_mine()\n"
    "  local integer now = GetUnitCurrentOrder(u)\n"
    "  call BJassAssert(now == want, \"after \" + I2S(now) + \" not \" + I2S(want))\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    "endfunction\n";

/* Player 0's one unit, a standing Footman, and the script. */
static edict_t *pco_begin(void) {
    edict_t *ent;
    reset_entities(); setup_test_world(); level.time = 1000;
    ent = alloc_test_unit(MAKEFOURCC('h', 'f', 'o', 'o'), 512.0f, 512.0f);
    ent->spawn_time = G_Time(); ent->s.player = 0; ent->svflags |= SVF_MONSTER; ent->targtype = TARG_GROUND;
    ent->stand = unit_stand; ent->collision = 16.0f;
    ent->health.value = ent->health.max_value = 420.0f;
    unit_stand(ent);
    T_ASSERT(run_test_jass_reforged(pco_script));
    return ent;
}

static void pco_run(uint32_t frames) {
    FOR_LOOP(i, frames) level.time += FRAMETIME, level.framenum++, G_RunEntities();
}

/* Runs the script's function `name` and reports a failed assertion of it. */
static bool pco_call(cstring_t name) {
    jass_callbyname(level.vm, name, false);
    if (jass_rterror_pending(level.vm)) fprintf(stderr, "t_pause_current_order: %s\n", jass_rterror_message(level.vm));
    return !jass_rterror_pending(level.vm);
}

/* Pause, hold and unpause through the natives: 851973 from the pause to the unpausing call, the old order a frame
 * on. */
static void pco_cycle(void) {
    T_ASSERT(pco_call("pause_mine"));
    pco_run(PCO_FRAMES);
    T_ASSERT(pco_call("check_paused"));
    T_ASSERT(pco_call("unpause_mine"));
    pco_run(1);
    T_ASSERT(pco_call("check_old"));
}

/* An idle Footman reads 851973 while paused and in the unpausing call, 0 at the next frame. */
TEST(wc3_pause_current_order, an_idle_unit_reads_stunned_while_paused) {
    pco_begin();
    pco_cycle();
    reset_entities(); setup_test_world();
}

/* A Footman under a move reads 851973 the same way and its move after: the pause hides the order, never ends it. */
TEST(wc3_pause_current_order, a_moving_unit_gets_its_move_back) {
    edict_t *ent = pco_begin();
    vec2_t const to = { 512.0f, 2048.0f };
    T_ASSERT(unit_issueorder(ent, "move", &to));
    pco_run(1);
    T_EQ(G_GetCurrentOrderId(ent), G_OrderId("move"));
    pco_cycle();
    T_EQ(G_GetCurrentOrderId(ent), G_OrderId("move"));
    reset_entities(); setup_test_world();
}
#endif
