#ifndef T_MOVE_OVERTAKE_YIELD_H
#define T_MOVE_OVERTAKE_YIELD_H
#ifdef BZ_TESTS

/* The two-walker fixture of t_move_overtake_yield.c on a flat map, and the measures the yield and zero-collision
 * tests build on it (mya_gap, from t_move_yield_ahead.c; zcc_wave, from t_zero_collision_column.c). */
#include "t_utils.h"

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

static inline void oy_frame(void) {
    level.started = level.scriptsStarted = true;
    level.time += FRAMETIME;
    globals.RunFrame();
}

/* The probe scene's two walkers in ents, created in order and each ordered to 2000 east on its line. */
static inline bool oy_setup(oyUnit_t const *u, edict_t **ents) {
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
static inline void oy_scene(oyUnit_t const *u, int *stood) {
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

/* Separation at the last moving sample before the lead walker first stands. Both are still far from arrival. */
static inline float mya_gap(float gap, float offset, float speed) {
    oyUnit_t const pair[] = {
        { "hfoo", -1024 + gap, 16, 1808, 16, 150, 0 },
        { "hfoo", -1024, 16 + offset, 1808, 16 + offset, speed, 0 },
    };
    edict_t *ents[2];
    if (!oy_setup(pair, ents))
        return -1;
    for (int tick = 0; tick < 35; tick++) {
        float const x = ents[0]->s.origin2.x, ahead = x - ents[1]->s.origin2.x;
        oy_frame();
        if (tick > 1 && x == ents[0]->s.origin2.x)
            return ahead;
    }
    return -1;
}

/* zero-collision-crowd.j D, translated to the fixture map. Spawn all 35 at one point before any step. */
static inline bool zcc_wave(edict_t **units, vec2_t start, vec2_t goal, bool centered) {
    static uint8_t cells[256 * 256];
    int const width = centered ? 256 : OY_CELLS;
    float const half = width * 16;
    char script[256];
    snprintf(script, sizeof(script), "function main takes nothing returns nothing\n"
             "call CreateUnit(Player(0),'hfoo',%.1f,%.1f,0.)\nendfunction\n", start.x, start.y);
    reset_entities();
    setup_test_world();
    memset(cells, 0, sizeof(cells));
    CM_SetupTestPathmap(width, width, cells);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = {-half, -half}, .max = {half, half}));
    gi.ClearWorld();
    /* The timer issues its orders before the walk pass at 2000 ms. oy_frame advances first. */
    level.time = centered ? 2000 - FRAMETIME : 1000;
    FOR_LOOP(i, 35) {
        T_ASSERT(run_test_jass(script));
        edict_t *u = NULL;
        FOR_LOOP(j, globals.num_edicts)
            if (g_edicts[j].inuse && g_edicts[j].class_id == MAKEFOURCC('h','f','o','o') && !g_edicts[j].movement)
                u = &g_edicts[j];
        T_NOT_NULL(u);
        if (!u) return false;
        units[i] = u;
        u->collision = 0;
        u->unitinfo.MoveSpeed = 350;
        if (centered) {
            u->unitinfo.TurnSpeed = 0.6f;
            u->unitinfo.PropWindow = DEG2RAD(61);
        }
        T_ASSERT(G_FindUnitUnstuckPosition(u, &start, &u->s.origin2));
        gi.LinkEntity(u);
        /* zero-collision-crowd.j's timer gives the centred wave its orders at 2.0 s: they walk from the update after
         * that moment (#1491), as a timer's order does in G_RunTimers. */
        level.timer_at = centered ? 2000 : 0;
        T_ASSERT(unit_issueorder(u, "move", &goal));
        level.timer_at = 0;
    }
    return true;
}

#endif
#endif /* T_MOVE_OVERTAKE_YIELD_H */
