#ifdef BZ_TESTS
/*
 * t_move_overtake_yield.c — a walker another walker of its owner steps round stands still while it passes, as in
 * 1.29.2 (issue #718, docs/games/warcraft-3/move-yield.md, tools/parity/probes/move-yield.j).
 *
 * Measured in 1.29.2 on a flat map, each unit ordered on its own: a Peasant 100 ahead of a Footman on its line, or
 * with the Footman's line 40 or 60 aside, stands 0.6 s while the Footman steps round and passes; the Footman never
 * stops. A Footman a Knight overtakes stands the same, and of two Footmen crossing at right angles the one at the
 * crossing first stands 0.5 s. With the lines 90 aside, a Footman 100 behind a Footman or a Footman walking through
 * an idle Peasant, nobody stops. Open Work Work's walkers never stood, so a block filing into a column (the issue's
 * 12 Footmen) never lost the time 1.29.2's does.
 *
 * Covered through unit_issueorder "move" point orders and the real G_RunFrame scheduler.
 */

#include <math.h>
#include "t_utils.h"
#include <string.h>
#include "test.h"
#include "../g_local.h"

bool run_test_jass(cstring_t src);
void reset_entities(void);
void setup_test_world(void);

#include "t_move_overtake_yield.h"

/* w1: the Footman 100 behind the Peasant on its line steps round it; 1.29.2's Peasant stood 0.6 s. */
TEST(wc3_move_overtake_yield, a_peasant_stands_while_a_footman_overtakes_it) {
    oyUnit_t const u[] = { OY_PEASANT(0.0f), OY_FOOTMAN(-1500.0f, 0.0f) };
    int stood[2];
    oy_scene(u, stood);
    T_ASSERT(stood[0] >= OY_PAUSE_MIN && stood[0] <= OY_PAUSE_MAX);
    T_ASSERT(stood[1] <= 1);
}

/* w2: the Footman's line 40 aside still crosses the Peasant's; 1.29.2's Peasant stood 0.7 s. */
TEST(wc3_move_overtake_yield, a_footman_40_aside_still_stops_the_peasant) {
    oyUnit_t const u[] = { OY_PEASANT(0.0f), OY_FOOTMAN(-1500.0f, 40.0f) };
    int stood[2];
    oy_scene(u, stood);
    T_ASSERT(stood[0] >= OY_PAUSE_MIN && stood[0] <= OY_PAUSE_MAX);
    T_ASSERT(stood[1] <= 1);
}

/* w4: lines 90 apart never meet; in 1.29.2 neither stood. */
TEST(wc3_move_overtake_yield, a_footman_90_aside_passes_without_a_stop) {
    oyUnit_t const u[] = { OY_PEASANT(0.0f), OY_FOOTMAN(-1500.0f, 90.0f) };
    int stood[2];
    oy_scene(u, stood);
    T_ASSERT(stood[0] <= 1);
    T_ASSERT(stood[1] <= 1);
}

/* w6: a Knight (350, collision 32) overtaking a Footman; 1.29.2's Footman stood 0.6 s, the Knight never. The fixture
 * has no walking Knight, so a Footman takes the Knight's speed and collision. */
TEST(wc3_move_overtake_yield, a_footman_stands_while_a_knight_overtakes_it) {
    oyUnit_t const u[] = { OY_FOOTMAN(-1400.0f, 0.0f), { "hfoo", -1500.0f, 0.0f, 2000.0f, 0.0f, 350.0f, 32.0f } };
    int stood[2];
    oy_scene(u, stood);
    T_ASSERT(stood[0] >= OY_PAUSE_MIN && stood[0] <= OY_PAUSE_MAX);
    T_ASSERT(stood[1] <= 1);
}

/* w8: two Footmen crossing at right angles, both 600 from (-300, 0); 1.29.2's north-bound one stood 0.5 s while the
 * other stepped round in front of it. The two reach the crossing together, so which one stands is a tie: the game
 * stands the north-bound one as 1.29.2 does, this fixture the other. */
TEST(wc3_move_overtake_yield, one_footman_at_a_crossing_stands_while_the_other_goes_round) {
    oyUnit_t const u[] = { { "hfoo", -300.0f, -600.0f, -300.0f, 1400.0f, 270.0f, 31.0f },
                           { "hfoo", -900.0f, 0.0f, 1100.0f, 0.0f, 270.0f, 31.0f } };
    int stood[2];
    oy_scene(u, stood);
    T_ASSERT(MAX(stood[0], stood[1]) >= OY_PAUSE_MIN && MAX(stood[0], stood[1]) <= OY_PAUSE_MAX);
    T_ASSERT(MIN(stood[0], stood[1]) <= 1);
}

/* w9: a Footman walking through an idle Peasant; in 1.29.2 the Footman went round without a stop and the Peasant
 * stayed where it stood. */
TEST(wc3_move_overtake_yield, a_footman_goes_round_an_idle_peasant_without_a_stop) {
    oyUnit_t const u[] = { { "hpea", -1000.0f, 0.0f, 0.0f, 0.0f, 190.0f, 16.0f }, OY_FOOTMAN(-1500.0f, 0.0f) };
    int stood[2];
    oy_scene(u, stood);
    T_ASSERT(stood[0] >= OY_TICKS - 1); /* never pushed a unit a tick */
    T_ASSERT(stood[1] <= 1);
}

/* A save taken while the Peasant stands aside keeps the stand's end (movement_t.yield_until, save version 201), and
 * the loaded Peasant walks on once it is over. */
TEST(wc3_move_overtake_yield, a_stand_under_way_survives_save_and_load) {
    oyUnit_t const u[] = { OY_PEASANT(0.0f), OY_FOOTMAN(-1500.0f, 0.0f) };
    cstring_t const filename = Test_TempPath("wc3-save-move-yield.bin");
    edict_t *ents[2];
    if (!oy_setup(u, ents)) return;
    for (int tick = 0; tick < OY_TICKS && !(ents[0]->movement && ents[0]->movement->yield_until > level.time); tick++)
        oy_frame();
    T_NOT_NULL(ents[0]->movement);
    if (!ents[0]->movement) return;
    uint32_t const until = ents[0]->movement->yield_until;
    T_ASSERT(until > level.time);
    T_ASSERT(WriteGame(filename));
    ents[0]->movement->yield_until = 0;
    T_ASSERT(ReadGame(filename));
    T_NOT_NULL(ents[0]->movement);
    if (!ents[0]->movement) return;
    T_EQ(ents[0]->movement->yield_until, until);
    vec2_t const stood = ents[0]->s.origin2;
    oy_frame();
    T_ASSERT(Vector2_distance(&ents[0]->s.origin2, &stood) < OY_STILL);
    while (level.time <= until + FRAMETIME) oy_frame();
    oy_frame();
    T_ASSERT(Vector2_distance(&ents[0]->s.origin2, &stood) > OY_STILL);
    remove(filename);
}

/* w10: a Footman 100 behind a Footman never catches it; in 1.29.2 neither stood. */
TEST(wc3_move_overtake_yield, a_footman_following_a_footman_never_stops) {
    oyUnit_t const u[] = { OY_FOOTMAN(-1400.0f, 0.0f), OY_FOOTMAN(-1500.0f, 0.0f) };
    int stood[2];
    oy_scene(u, stood);
    T_ASSERT(stood[0] <= 1);
    T_ASSERT(stood[1] <= 1);
}
#endif
