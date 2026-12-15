#ifdef BZ_TESTS
/*
 * t_move_spawn_release.c — #1228: a walker boxed in by the units round it waits until a way out opens.
 *
 * 1.29.2, path-cost.j with every unit made on one point (gap 0) and ordered at once to its own point 2560 east
 * (docs/games/warcraft-3/unit-placement-cells.md, "Leaving a pile"): the units whose square has a free neighbour
 * square leave at once (0.04 to 0.16 s, the later ones after a turn); the first unit made, on the point, with a held
 * square on each of its four sides, leaves only once a neighbour has left its square: 0.22 s for 10 units of
 * collision 0 or 16, 0.34 s for 20. Open Work Work moved every one of them on the first tick.
 *
 * Covered, through unit_issueorder and G_RunFrame: 10 and 20 units of collision 0 (squares one cell, 32 apart) and
 * of collision 16 (two cells, 64 apart), placed where 1.29.2 placed them, and the boxed unit's first step.
 */
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"

bool run_test_jass(cstring_t src);
void reset_entities(void);
void setup_test_world(void);

#define MSR_SPEED 200.0f // world units a second; path-cost.j's SetUnitMoveSpeed
#define MSR_TICKS 8 // simulation ticks watched; 1.29.2's last unit of 20 left at 0.55 s
#define MSR_MAX 20 // units in the largest pile

static bool msr_setup(int n, float collision, edict_t **units) {
    enum { SIDE = 256 };
    static uint8_t cells[SIDE * SIDE];
    vec2_t const start = { -2560, 0 };
    memset(cells, 0, sizeof(cells));
    reset_entities();
    setup_test_world();
    CM_SetupTestPathmap(SIDE, SIDE, cells);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = {-4096, -4096}, .max = {4096, 4096}));
    gi.ClearWorld();
    level.time = 1000;
    level.started = level.scriptsStarted = true;
    FOR_LOOP(i, n) {
        T_ASSERT(run_test_jass("function main takes nothing returns nothing\n"
                               "call CreateUnit(Player(0),'hfoo',-2560.,0.,90.)\nendfunction\n"));
        edict_t *u = NULL;
        FOR_LOOP(j, globals.num_edicts)
            if (g_edicts[j].inuse && g_edicts[j].class_id == MAKEFOURCC('h','f','o','o') && !g_edicts[j].movement)
                u = &g_edicts[j];
        T_NOT_NULL(u);
        if (!u) return false;
        u->collision = collision;
        u->unitinfo.MoveSpeed = MSR_SPEED;
        u->unitinfo.TurnSpeed = 0.6f;
        u->unitinfo.PropWindow = DEG2RAD(60);
        T_ASSERT(G_FindUnitUnstuckPosition(u, &start, &u->s.origin2));
        gi.LinkEntity(u);
        units[i] = u;
    }
    return true;
}

/* The only question in this cross is whether the idle eastern neighbour holds its square.
 * The other three leave away from the centre. */
TEST(wc3_move_spawn_release, pass_through_neighbours_leave_the_east_side_free) {
    static UnitAbilities_t const locust = { .abilList = "Aloc" };
    static vec2_t const offset[] = { {0, 0}, {32, 0}, {0, 32}, {-32, 0}, {0, -32} };
    FOR_LOOP(scene, 4) {
        edict_t *units[5];
        if (!msr_setup(5, 0, units)) return;
        FOR_LOOP(i, 5) {
            units[i]->s.origin2 = Vector2_add(&MAKE(vec2_t, 16, 16), &offset[i]);
            gi.LinkEntity(units[i]);
        }
        if (scene == 1) units[1]->runtime.flags |= UNIT_BALANCE_GHOST_INVISIBLE;
        if (scene == 2) units[1]->runtime.flags |= UNIT_BALANCE_GHOST_VISIBLE;
        if (scene == 3) units[1]->data.UnitAbilities = &locust;
        T_ASSERT(unit_issueorder(units[0], "move", &MAKE(vec2_t, 1024, 16)));
        for (int i = 2; i < 5; i++) {
            vec2_t const goal = Vector2_mad(&units[i]->s.origin2, 32, &offset[i]);
            T_ASSERT(unit_issueorder(units[i], "move", &goal));
        }
        level.time += FRAMETIME;
        globals.RunFrame();
        if (scene) T_ASSERT(units[0]->s.origin2.x > 16);
        else T_FEQ(units[0]->s.origin2.x, 16, 0.01f);
    }
    reset_entities();
    setup_test_world();
}

/* Return the first tick of motion for each independent order, or zero if it never stepped. */
static bool msr_pile(int n, float collision, int *first) {
    edict_t *units[MSR_MAX];
    vec2_t at[MSR_MAX];
    if (!msr_setup(n, collision, units)) return false;
    FOR_LOOP(i, n) {
        vec2_t const goal = { i * 128, 0 };
        T_ASSERT(unit_issueorder(units[i], "move", &goal));
        at[i] = units[i]->s.origin2, first[i] = 0;
    }
    for (int tick = 1; tick <= MSR_TICKS; tick++) {
        level.time += FRAMETIME;
        globals.RunFrame();
        FOR_LOOP(i, n) {
            if (n == 20 && !i && tick == 3) T_ASSERT(cosf(units[i]->facing) > 0.9f);
            if (first[i] || Vector2_distance(&units[i]->s.origin2, &at[i]) <= 0.5f) continue;
            first[i] = tick;
            vec2_t const step = Vector2_sub(&units[i]->s.origin2, &at[i]);
            if (n == 20 && !i) T_ASSERT(step.x > 0);
            if (n == 10 && i == 5) T_ASSERT(step.y > fabsf(step.x));
            if (n == 10 && i == 7) T_ASSERT(-step.x > fabsf(step.y));
            T_ASSERT(Vector2_len(&step) <= MSR_SPEED * FRAMETIME / 1000.0f + 0.01f);
        }
    }
    T_ASSERT(first[5] && first[7]);
    fprintf(stderr, "pile %d collision %.0f first centre step on tick %d\n", n, collision, first[0]);
    reset_entities();
    setup_test_world();
    return true;
}

/* Unit zero sits on the point with a unit's square on each side. */
static void msr_check(int n, float collision, int lo, int hi) {
    int first[MSR_MAX];
    if (!msr_pile(n, collision, first)) return;
    T_ASSERT(first[0] >= lo && first[0] <= hi);
}

/* 1.29.2: 0.22 s, in the third tick. */
TEST(wc3_move_spawn_release, a_boxed_unit_of_collision_0_waits_for_a_free_square) { msr_check(10, 0, 3, 3); }
TEST(wc3_move_spawn_release, a_boxed_unit_of_collision_16_waits_for_a_free_square) { msr_check(10, 16, 3, 3); }

/* 1.29.2: 0.34 s behind a second ring, the update after its retry at 0.31 s. */
TEST(wc3_move_spawn_release, a_unit_behind_two_rings_waits_longer) {
    msr_check(20, 0, 4, 4);
    msr_check(20, 16, 4, 4);
}
#endif
