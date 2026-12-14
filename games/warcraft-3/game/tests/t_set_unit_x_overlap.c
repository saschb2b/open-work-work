#ifdef BZ_TESTS
/*
 * t_set_unit_x_overlap.c — a unit SetUnitX/Y puts onto other units stays where the script put it (#1828).
 *
 * 1.29.2's SetUnitX/Y are raw coordinate setters (docs/games/warcraft-3/pathfinding.md): tools/parity/probes/
 * move-u-pocket.j stands paused Footmen 32 apart, overlapping, and they stay so. Open Work Work's next simulation step
 * ran CreateUnit's free-spot search on every scripted move (G_SettleRepositionedUnit), against units too, and spread
 * the probe's U onto a 64-unit grid with stragglers outside it. Ground a script leaves blocked, a doodad or a cliff,
 * still settles (wc3_api.blocked_scripted_reposition_settles_after_save_load).
 *
 * Covered (real G_RunFrame scheduler):
 *   - a paused unit moved onto another one keeps its point
 *   - an unpaused one does too
 */

#include "t_utils.h"
#include "test.h"
#include "../g_local.h"

#define SXO_CELLS 64 // pathmap cells per side, 32 world units each; open ground round the origin

static void sxo_world(void) {
    static uint8_t cells[SXO_CELLS * SXO_CELLS];
    reset_entities();
    setup_test_world();
    CM_SetupTestPathmap(SXO_CELLS, SXO_CELLS, cells);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = {-SXO_CELLS * 16.0f, -SXO_CELLS * 16.0f}, .max = {SXO_CELLS * 16.0f, SXO_CELLS * 16.0f}));
    level.time = 1000;
}

static void sxo_run(int frames) {
    level.started = level.scriptsStarted = true;
    FOR_LOOP(i, frames) level.time += FRAMETIME, globals.RunFrame();
}

/* Two Footmen created apart, the second moved 8 from the first, as the probe's wall stands its overlapping units. */
static void sxo_check(bool paused) {
    char src[512];
    sxo_world();
    snprintf(src, sizeof(src), "function main takes nothing returns nothing\n"
             "  local unit a = CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE), 'hfoo', 0.0, 0.0, 270.0)\n"
             "  local unit b = CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE), 'hfoo', 400.0, 0.0, 270.0)\n"
             "  call SetUnitX(b, 8.0)\n  call SetUnitY(b, 0.0)\n  call PauseUnit(a, %s)\n  call PauseUnit(b, %s)\n"
             "endfunction\n", paused ? "true" : "false", paused ? "true" : "false");
    T_ASSERT(run_test_jass(src));
    edict_t *a = NULL, *b = NULL;
    FOR_LOOP(i, globals.num_edicts) {
        edict_t *ent = g_edicts + i;
        if (!ent->inuse || ent->class_id != MAKEFOURCC('h','f','o','o')) continue;
        if (!a) a = ent; else b = ent;
    }
    T_NOT_NULL(a);
    T_NOT_NULL(b);
    if (!a || !b) return;
    sxo_run(5);
    T_FEQ(a->s.origin2.x, 0.0f, 0.001f);
    T_FEQ(b->s.origin2.x, 8.0f, 0.001f);
    T_FEQ(b->s.origin2.y, 0.0f, 0.001f);
}

TEST(wc3_set_unit_x_overlap, a_paused_unit_moved_onto_another_keeps_its_point) { sxo_check(true); }

TEST(wc3_set_unit_x_overlap, an_unpaused_unit_moved_onto_another_keeps_its_point) { sxo_check(false); }

#endif
