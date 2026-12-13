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
#include <string.h>
#include "test.h"
#include "../g_local.h"

bool run_test_jass(cstring_t src);
void reset_entities(void);
void setup_test_world(void);

#define OY_CELLS 160 // pathmap cells per side; 5120 world units, room for the walk
#define OY_TICKS 120 // ticks of 100 ms; 12 s, past the Footman's arrival (12.6 s from -1500 is not needed: x 1900)
#define OY_STILL 1.0f // world units; less movement in a tick than this is standing
#define OY_PAUSE_MIN 4 // ticks; 1.29.2's walkers stood 0.5 to 0.7 s, the probe logs every 0.1 s
#define OY_PAUSE_MAX 8 // ticks; one pause, not a stall
#define OY_END 100.0f // world units; a unit this close to its point has arrived, and standing there is no pause

typedef struct {
    char const *code;   // rawcode, as JASS writes it
    float x, y;         // start, world units
    float dx, dy;       // point it is ordered to, world units; (0, 0) leaves it idle
    float speed, coll;  // UnitBalance speed and collision
} oyUnit_t;

static uint8_t oy_cells[OY_CELLS * OY_CELLS];

static void oy_frame(void) {
    level.started = level.scriptsStarted = true;
    level.time += FRAMETIME;
    globals.RunFrame();
}

/* The probe scene's two walkers in ents, created in order and each ordered to 2000 east on its line. */
static bool oy_setup(oyUnit_t const *u, edict_t **ents) {
    char src[1024];
    ents[0] = ents[1] = NULL;
    reset_entities();
    setup_test_world();
    memset(oy_cells, 0, sizeof(oy_cells));
    CM_SetupTestPathmap(OY_CELLS, OY_CELLS, oy_cells);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = {-OY_CELLS * 16.0f, -OY_CELLS * 16.0f},
                                          .max = {OY_CELLS * 16.0f, OY_CELLS * 16.0f}));
    gi.ClearWorld();
    level.time = 1000;
    FOR_LOOP(i, 2) {
        snprintf(src, sizeof(src), "function main takes nothing returns nothing\n"
                 "  call CreateUnit(Player(0), '%s', %.1f, %.1f, 0.0)\nendfunction\n", u[i].code, u[i].x, u[i].y);
        T_ASSERT(run_test_jass(src));
        uint32_t const code = MAKEFOURCC(u[i].code[0], u[i].code[1], u[i].code[2], u[i].code[3]);
        FOR_LOOP(e, globals.num_edicts)
            if (g_edicts[e].inuse && g_edicts[e].class_id == code && &g_edicts[e] != ents[0])
                ents[i] = &g_edicts[e];
        T_NOT_NULL(ents[i]);
        if (!ents[i]) return false;
        ents[i]->unitinfo.MoveSpeed = u[i].speed, ents[i]->collision = u[i].coll;
    }
    FOR_LOOP(i, 2)
        if (u[i].dx || u[i].dy)
            T_ASSERT(unit_issueorder(ents[i], "move", &MAKE(vec2_t, u[i].dx, u[i].dy)));
    return true;
}

/* The scene played OY_TICKS; answers each walker's longest stand (ticks) before it is 100 from its point. */
static void oy_scene(oyUnit_t const *u, int *stood) {
    edict_t *ents[2];
    stood[0] = stood[1] = 0;
    if (!oy_setup(u, ents)) return;
    vec2_t last[2] = { ents[0]->s.origin2, ents[1]->s.origin2 };
    int run[2] = { 0, 0 };
    FOR_LOOP(tick, OY_TICKS) {
        oy_frame();
        FOR_LOOP(i, 2) {
            vec2_t const goal = { u[i].dx, u[i].dy };
            bool const still = Vector2_distance(&ents[i]->s.origin2, &last[i]) < OY_STILL &&
                Vector2_distance(&ents[i]->s.origin2, &goal) > OY_END && tick > 0;
            run[i] = still ? run[i] + 1 : 0, stood[i] = MAX(stood[i], run[i]);
            last[i] = ents[i]->s.origin2;
        }
    }
    fprintf(stderr, "wc3_move_overtake_yield: %s stood %d ticks, %s %d\n", u[0].code, stood[0], u[1].code, stood[1]);
}

#define OY_PEASANT(y) { "hpea", -1400.0f, (y), 2000.0f, (y), 190.0f, 16.0f }
#define OY_FOOTMAN(x, y) { "hfoo", (x), (y), 2000.0f, (y), 270.0f, 31.0f }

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
