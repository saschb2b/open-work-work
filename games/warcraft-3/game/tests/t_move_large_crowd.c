#ifdef BZ_TESTS
/*
 * t_move_large_crowd.c — large-army (64-200+ units) crowd arrival settling, hysteresis, and Attack-Move
 * combat/post-combat behavior (issue #2829, beyond-retail mass-war settling).
 *
 * Covers:
 *   1. Plain Move with 160 Footmen (exceeding both the 64-body MOVE_LOCAL_IDLE_BLOCKERS cap and the
 *      512u MOVE_CROWD_REACH radius): every unit including outer rings >512u settles to idle, stays
 *      settled with zero drift, and stops running detour A* searches.
 *   2. Arrival hysteresis and re-ordering: minor nudges do not invalidate settled stamps, and a new
 *      destination clears old stamps so the army marches and re-settles cleanly.
 *   3. Negative control: units ordered past a settled crowd to a different destination do not settle
 *      prematurely against the unrelated crowd.
 *   4. Large Attack-Move army (100 vs 20): engages and defeats enemies smoothly without stalling behind
 *      fighting allies, then settles cleanly at ease after combat ends and still wakes immediately when
 *      a fresh enemy appears.
 *   5. Gap re-wake: parked Attack-Move outer units advance inward when inner units leave and open a gap.
 *   6. Rally-point sibling ("smart" point orders, as issued by G_ApplyRallyOrder): 80 units settle cleanly.
 */

#include <math.h>
#include <string.h>
#include <time.h>
#include "t_utils.h"
#include "test.h"
#include "../g_local.h"
#include "../skills/s_move_crowd.h"

bool run_test_jass(cstring_t src);
edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);

#define MLC_COLLISION 31.0f // world units; Footman UnitBalance collision
#define MLC_SPEED 270.0f // world units/s; Footman move speed
#define MLC_TURN 0.6f // radians per 0.03 s update; Footman turnRate
#define MLC_PROPWIN (60.0f * (float)M_PI / 180.0f) // radians; Footman propWin
#define MLC_ACQUIRE 500.0f // world units; Footman acquisition range
#define MLC_SPACING 72.0f // world units; grid spacing (> 2 * collision)
#define MLC_CELLS 256 // pathmap cells per side; 8192 world units, room for 160+ Footmen
#define MLC_MOVE_COUNT 160u // Footmen; exceeds 64-body BFS cap and 512u MOVE_CROWD_REACH
#define MLC_MOVE_TICKS 300u // ticks (30 s); ample for 160 Footmen to march and settle
#define MLC_QUIET_TICKS 50u // ticks (5 s); post-settle stability observation window
#define MLC_ATTACK_COUNT 100u // Player 0 Footmen in mass Attack-Move combat test
#define MLC_ENEMY_COUNT 20u // Player 1 Footmen blocking the advance
#define MLC_ATTACK_TICKS 350u // ticks (35 s); march, fight, and settle after combat

static uint8_t mlc_cells[MLC_CELLS * MLC_CELLS];

static edict_t *mlc_unit(uint32_t player, float x, float y, bool armed, float hp) {
    edict_t *ent = alloc_test_unit(MAKEFOURCC('h', 'f', 'o', 'o'), x, y);
    T_NOT_NULL(ent);
    ent->s.player = player;
    ent->svflags |= SVF_MONSTER;
    ent->movetype = MOVETYPE_STEP;
    ent->collision = MLC_COLLISION;
    ent->unitinfo.MoveSpeed = MLC_SPEED;
    ent->unitinfo.TurnSpeed = MLC_TURN;
    ent->unitinfo.PropWindow = MLC_PROPWIN;
    ent->unitinfo.AcquireRange = MLC_ACQUIRE;
    ent->runtime.acquisition_range = MLC_ACQUIRE;
    ent->s.model = 1; /* IS_HOLLOW requires a model */
    ent->targtype = TARG_GROUND;
    ent->health.value = ent->health.max_value = hp;
    ent->stand = unit_stand;
    ent->think = monster_think;
    ent->die = unit_die;
    if (armed) {
        ent->unit_state->weaps_on = WC3_WEAPS_ON_SET | 1u;
        ent->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = WPN_NORMAL, .damageBase = 25,
            .numberOfDice = 1, .sidesPerDie = 2, .damagePoint = 0.5f, .backswingPoint = 0.5f, .cooldown = 1.0f,
            .range = 90.0f, .rangeBuffer = 250.0f, .targetsAllowed = WC3_TARGET_FLAG_GROUND);
    }
    gi.LinkEntity(ent);
    unit_stand(ent);
    return ent;
}

static void mlc_reset(void) {
    reset_entities();
    setup_test_world();
    memset(mlc_cells, 0, sizeof(mlc_cells));
    CM_SetupTestPathmap(MLC_CELLS, MLC_CELLS, mlc_cells);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = { -MLC_CELLS * 16.0f, -MLC_CELLS * 16.0f },
                                          .max = { MLC_CELLS * 16.0f, MLC_CELLS * 16.0f }));
    gi.ClearWorld();
    level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    FOR_LOOP(p, 2) ((mapInfo_t *)level.mapinfo)->players[p].playerType = kPlayerTypeHuman;
    T_ASSERT(run_test_jass("function main takes nothing returns nothing\nendfunction\n"));
}

static void mlc_tick(void) {
    level.started = level.scriptsStarted = true;
    level.time += FRAMETIME;
    globals.RunFrame();
}

static bool mlc_is_idle(edict_t const *ent) {
    return !ent->movement && (!ent->currentmove || !strcmp(ent->currentmove->animation, "stand"));
}

TEST(wc3_move_large_crowd, plain_move_160_footmen_settle_beyond_512u_and_stay_quiet) {
    vec2_t const goal = { 600.0f, 0.0f };
    static edict_t *units[MLC_MOVE_COUNT];
    static vec2_t settled_pos[MLC_MOVE_COUNT];
    uint32_t idle_count = 0, beyond_512 = 0;
    float max_dist = 0.0f, max_drift = 0.0f;

    mlc_reset();
    FOR_LOOP(i, MLC_MOVE_COUNT) {
        float const x = -1100.0f + (float)(i % 16) * MLC_SPACING;
        float const y = ((float)(i / 16) - 4.5f) * MLC_SPACING;
        units[i] = mlc_unit(0, x, y, false, 420.0f);
    }
    FOR_LOOP(i, MLC_MOVE_COUNT)
        T_ASSERT(unit_issueorder(units[i], "move", &goal));

    S_MoveCrowdResetStats();
    FOR_LOOP(tick, MLC_MOVE_TICKS) {
        mlc_tick();
        idle_count = 0;
        FOR_LOOP(i, MLC_MOVE_COUNT) idle_count += mlc_is_idle(units[i]);
        if (idle_count == MLC_MOVE_COUNT) break;
    }
    uint32_t const settle_detours = S_MoveCrowdDetourSearches();

    FOR_LOOP(i, MLC_MOVE_COUNT) {
        float const d = Vector2_distance(&units[i]->s.origin2, &goal);
        if (d > max_dist) max_dist = d;
        if (d > 512.0f) beyond_512++;
        settled_pos[i] = units[i]->s.origin2;
    }
    fprintf(stderr, "wc3_move_large_crowd: 160 move idle=%u/%u max_dist=%.1f beyond_512=%u detours=%u\n",
            idle_count, MLC_MOVE_COUNT, max_dist, beyond_512, settle_detours);
    T_EQ(idle_count, MLC_MOVE_COUNT);
    T_ASSERT(beyond_512 > 0); /* proves outer rings crossed MOVE_CROWD_REACH (512u) */
    T_ASSERT(settle_detours < MLC_MOVE_COUNT * 2u); /* bounded detour A* budget during settling */

    /* Post-settle quiet window: zero drift, zero re-wakes, zero detour A* and zero pathability churn. */
    CM_ResetTestPathPerfStats();
    S_MoveCrowdResetStats();
    clock_t const quiet_t0 = clock();
    FOR_LOOP(tick, MLC_QUIET_TICKS) mlc_tick();
    double const quiet_ms = (double)(clock() - quiet_t0) * 1000.0 / (double)CLOCKS_PER_SEC / (double)MLC_QUIET_TICKS;
    uint32_t const quiet_checks = CM_GetTestPathPerfStats().pathability_checks;
    uint32_t const quiet_detours = S_MoveCrowdDetourSearches();
    uint32_t quiet_idle = 0;
    FOR_LOOP(i, MLC_MOVE_COUNT) {
        float const drift = Vector2_distance(&units[i]->s.origin2, &settled_pos[i]);
        if (drift > max_drift) max_drift = drift;
        quiet_idle += mlc_is_idle(units[i]);
    }
    fprintf(stderr, "wc3_move_large_crowd: 160 move quiet_checks=%u quiet_detours=%u quiet_ms_per_tick=%.3f\n",
            quiet_checks, quiet_detours, quiet_ms);
    T_EQ(quiet_idle, MLC_MOVE_COUNT);
    T_ASSERT(max_drift < 0.01f);
    T_EQ(quiet_detours, 0u);
    T_EQ(quiet_checks, 0u);
}

TEST(wc3_move_large_crowd, hysteresis_and_reorder_to_new_destination) {
    enum { N = 80 };
    vec2_t const goal_a = { 400.0f, 0.0f }, goal_b = { -600.0f, 0.0f };
    static edict_t *units[N];

    mlc_reset();
    FOR_LOOP(i, N) {
        float const x = -600.0f + (float)(i % 10) * MLC_SPACING;
        float const y = ((float)(i / 10) - 3.5f) * MLC_SPACING;
        units[i] = mlc_unit(0, x, y, false, 420.0f);
        T_ASSERT(unit_issueorder(units[i], "move", &goal_a));
    }
    uint32_t settled = 0;
    FOR_LOOP(tick, 220) {
        mlc_tick();
        settled = 0;
        FOR_LOOP(i, N) settled += mlc_is_idle(units[i]);
        if (settled == N) break;
    }
    T_EQ(settled, (uint32_t)N);

    /* Minor nudge on an outer unit within MOVE_CROWD_HYSTERESIS (32u) preserves its settled stamp so a fresh
     * mover contacting it still settles without re-waking the crowd; a teleport beyond hysteresis invalidates it. */
    edict_t *outer = units[0];
    FOR_LOOP(i, N)
        if (units[i]->s.origin2.x < outer->s.origin2.x) outer = units[i];
    vec2_t const orig_pos = outer->s.origin2;
    outer->s.origin2.x -= 16.0f;
    outer->s.origin.x = outer->s.origin2.x;
    gi.LinkEntity(outer);
    T_ASSERT(S_MoveCrowdBodyMatchesGoal(units[1], outer, &goal_a));
    edict_t *late = mlc_unit(0, outer->s.origin2.x - 200.0f, outer->s.origin2.y, false, 420.0f);
    T_ASSERT(unit_issueorder(late, "move", &goal_a));
    FOR_LOOP(tick, 120) {
        mlc_tick();
        if (mlc_is_idle(late)) break;
    }
    T_ASSERT(mlc_is_idle(late));
    /* Teleporting outer beyond MOVE_CROWD_HYSTERESIS invalidates its old settled stamp immediately. */
    outer->s.origin2.x = orig_pos.x - 64.0f;
    outer->s.origin.x = outer->s.origin2.x;
    gi.LinkEntity(outer);
    T_ASSERT(!S_MoveCrowdBodyMatchesGoal(units[1], outer, &goal_a));
    outer->s.origin2 = orig_pos;
    outer->s.origin.x = orig_pos.x;
    gi.LinkEntity(outer);

    /* Re-ordering the entire crowd to a new destination clears settled stamps and settles cleanly at goal_b. */
    FOR_LOOP(i, N) T_ASSERT(unit_issueorder(units[i], "move", &goal_b));
    T_ASSERT(unit_issueorder(late, "move", &goal_b));
    FOR_LOOP(tick, 260) {
        mlc_tick();
        settled = 0;
        FOR_LOOP(i, N) settled += mlc_is_idle(units[i]);
        if (settled == N && mlc_is_idle(late)) break;
    }
    T_EQ(settled, (uint32_t)N);
    T_ASSERT(mlc_is_idle(late));
    float max_b = 0.0f;
    FOR_LOOP(i, N) {
        float const d = Vector2_distance(&units[i]->s.origin2, &goal_b);
        if (d > max_b) max_b = d;
    }
    fprintf(stderr, "wc3_move_large_crowd: reorder 80 max_b=%.1f\n", max_b);
    T_ASSERT(max_b < 800.0f);
}

TEST(wc3_move_large_crowd, units_ordered_past_settled_crowd_reach_their_own_goal) {
    enum { BLOCK = 24, PASS = 6 };
    vec2_t const goal_a = { 0.0f, 0.0f }, goal_b = { 900.0f, 0.0f };
    edict_t *crowd[BLOCK], *passers[PASS];

    mlc_reset();
    FOR_LOOP(i, BLOCK) {
        crowd[i] = mlc_unit(0, -150.0f + (float)(i % 6) * MLC_SPACING,
                            ((float)(i / 6) - 1.5f) * MLC_SPACING, false, 420.0f);
        T_ASSERT(unit_issueorder(crowd[i], "move", &goal_a));
    }
    FOR_LOOP(tick, 120) mlc_tick();
    FOR_LOOP(i, BLOCK) T_ASSERT(mlc_is_idle(crowd[i]));

    /* Order 6 units from the west straight across goal_a to goal_b: they must route around, not settle at goal_a. */
    FOR_LOOP(i, PASS) {
        passers[i] = mlc_unit(0, -500.0f - (float)(i / 3) * MLC_SPACING,
                              ((float)(i % 3) - 1.0f) * MLC_SPACING, false, 420.0f);
        T_ASSERT(unit_issueorder(passers[i], "move", &goal_b));
    }
    FOR_LOOP(tick, 220) mlc_tick();
    FOR_LOOP(i, PASS) {
        T_ASSERT(mlc_is_idle(passers[i]));
        T_ASSERT(Vector2_distance(&passers[i]->s.origin2, &goal_b) < 300.0f);
    }
}

TEST(wc3_move_large_crowd, attack_move_100_footmen_fight_then_park_and_wake_for_new_enemy) {
    vec2_t const flag = { 700.0f, 0.0f };
    static edict_t *allies[MLC_ATTACK_COUNT];
    static edict_t *enemies[MLC_ENEMY_COUNT];
    static vec2_t parked_pos[MLC_ATTACK_COUNT];

    mlc_reset();
    FOR_LOOP(i, MLC_ATTACK_COUNT) {
        float const x = -1100.0f + (float)(i % 10) * MLC_SPACING;
        float const y = ((float)(i / 10) - 4.5f) * MLC_SPACING;
        allies[i] = mlc_unit(0, x, y, true, 600.0f);
    }
    FOR_LOOP(i, MLC_ENEMY_COUNT) {
        float const x = 200.0f + (float)(i % 4) * MLC_SPACING;
        float const y = ((float)(i / 4) - 2.0f) * MLC_SPACING;
        enemies[i] = mlc_unit(1, x, y, true, 120.0f);
    }
    FOR_LOOP(i, MLC_ATTACK_COUNT)
        T_ASSERT(unit_issueorder(allies[i], "attack", &flag));

    uint32_t enemies_alive = MLC_ENEMY_COUNT;
    FOR_LOOP(tick, MLC_ATTACK_TICKS) {
        mlc_tick();
        enemies_alive = 0;
        FOR_LOOP(i, MLC_ENEMY_COUNT) enemies_alive += enemies[i]->inuse && !M_IsDead(enemies[i]);
    }
    T_EQ(enemies_alive, 0u);

    /* Capture positions after post-combat settling; over the next 30 ticks every survivor must stay calm. */
    uint32_t survivors = 0, moved_units = 0;
    FOR_LOOP(i, MLC_ATTACK_COUNT) {
        if (!allies[i]->inuse || M_IsDead(allies[i])) continue;
        survivors++;
        parked_pos[i] = allies[i]->s.origin2;
    }
    T_ASSERT(survivors >= 80u);
    CM_ResetTestPathPerfStats();
    S_MoveCrowdResetStats();
    clock_t const quiet_t0 = clock();
    FOR_LOOP(tick, 30) mlc_tick();
    double const quiet_ms = (double)(clock() - quiet_t0) * 1000.0 / (double)CLOCKS_PER_SEC / 30.0;
    uint32_t const quiet_checks = CM_GetTestPathPerfStats().pathability_checks;
    uint32_t const quiet_detours = S_MoveCrowdDetourSearches();
    FOR_LOOP(i, MLC_ATTACK_COUNT) {
        if (!allies[i]->inuse || M_IsDead(allies[i])) continue;
        if (Vector2_distance(&allies[i]->s.origin2, &parked_pos[i]) > 1.0f) moved_units++;
    }
    fprintf(stderr, "wc3_move_large_crowd: attack-move survivors=%u moved_after_settle=%u quiet_detours=%u quiet_checks=%u quiet_ms_per_tick=%.3f\n",
            survivors, moved_units, quiet_detours, quiet_checks, quiet_ms);
    T_EQ(moved_units, 0u);
    T_EQ(quiet_detours, 0u);
    /* Parked Attack-Move units only run lightweight periodic gap checks, not continuous A* storms. */
    T_ASSERT(quiet_checks < survivors * 40u);

    /* Spawning a fresh enemy beside the outer ring must wake nearby parked units immediately into combat. */
    float min_x = 1e9f;
    FOR_LOOP(i, MLC_ATTACK_COUNT)
        if (allies[i]->inuse && !M_IsDead(allies[i]) && allies[i]->s.origin2.x < min_x)
            min_x = allies[i]->s.origin2.x;
    edict_t *scout = mlc_unit(1, min_x - 200.0f, 0.0f, false, 100.0f);
    FOR_LOOP(tick, 50) {
        mlc_tick();
        if (!scout->inuse || M_IsDead(scout)) break;
    }
    T_ASSERT(!scout->inuse || M_IsDead(scout));
}

TEST(wc3_move_large_crowd, parked_attack_move_advances_when_inner_gap_opens) {
    enum { N = 40 };
    vec2_t const flag = { 400.0f, 0.0f }, away = { -1000.0f, 0.0f };
    edict_t *units[N];

    mlc_reset();
    FOR_LOOP(i, N) {
        units[i] = mlc_unit(0, -300.0f + (float)(i % 8) * MLC_SPACING,
                            ((float)(i / 8) - 2.0f) * MLC_SPACING, true, 420.0f);
        T_ASSERT(unit_issueorder(units[i], "attack", &flag));
    }
    FOR_LOOP(tick, 180) mlc_tick();

    /* Identify outer parked units and pull the inner core away to open a gap at flag. */
    float outer_before = 0.0f;
    uint32_t outer_count = 0, pulled = 0;
    bool is_outer[N] = { false };
    FOR_LOOP(i, N) {
        float const d = Vector2_distance(&units[i]->s.origin2, &flag);
        if (d < 160.0f) {
            T_ASSERT(unit_issueorder(units[i], "move", &away));
            pulled++;
        } else {
            is_outer[i] = true;
            outer_before += d;
            outer_count++;
        }
    }
    T_ASSERT(pulled > 0 && outer_count > 0);
    FOR_LOOP(tick, 100) mlc_tick();

    float outer_after = 0.0f;
    FOR_LOOP(i, N)
        if (is_outer[i]) outer_after += Vector2_distance(&units[i]->s.origin2, &flag);
    T_ASSERT(outer_after / (float)outer_count + 40.0f < outer_before / (float)outer_count);
}

TEST(wc3_move_large_crowd, rally_smart_orders_for_80_footmen_settle_cleanly) {
    enum { N = 80 };
    vec2_t const rally = { 500.0f, 0.0f };
    static edict_t *units[N];

    mlc_reset();
    FOR_LOOP(i, N) {
        units[i] = mlc_unit(0, -500.0f + (float)(i % 10) * MLC_SPACING,
                            ((float)(i / 10) - 3.5f) * MLC_SPACING, false, 420.0f);
        /* G_ApplyRallyOrder issues "smart" point orders to newly trained units. */
        T_ASSERT(unit_issueorder(units[i], "smart", &rally));
    }
    uint32_t settled = 0;
    FOR_LOOP(tick, 220) {
        mlc_tick();
        settled = 0;
        FOR_LOOP(i, N) settled += mlc_is_idle(units[i]);
        if (settled == N) break;
    }
    T_EQ(settled, (uint32_t)N);
}

TEST(wc3_move_large_crowd, shift_queued_attack_move_advances_after_crowded_waypoint) {
    enum { N = 12 };
    vec2_t const leg_a = { 200.0f, 0.0f }, leg_b = { 900.0f, 0.0f };
    edict_t *units[N];

    mlc_reset();
    /* Stand a friendly blocker directly on leg_a so attack-moving units settle via the crowd rule and advance to leg_b. */
    (void)mlc_unit(0, leg_a.x, leg_a.y, false, 420.0f);
    FOR_LOOP(i, N) {
        units[i] = mlc_unit(0, -300.0f + (float)(i % 4) * MLC_SPACING,
                            ((float)(i / 4) - 1.0f) * MLC_SPACING, true, 420.0f);
        T_ASSERT(G_IssueUnitPointOrder(units[i], "attack", &leg_a, false, 0, 0.0f));
        T_ASSERT(G_IssueUnitPointOrder(units[i], "move", &leg_b, true, 0, 0.0f));
    }
    uint32_t reached_b = 0;
    FOR_LOOP(tick, 220) {
        mlc_tick();
        reached_b = 0;
        FOR_LOOP(i, N)
            reached_b += mlc_is_idle(units[i]) && Vector2_distance(&units[i]->s.origin2, &leg_b) < 350.0f;
        if (reached_b == N) break;
    }
    fprintf(stderr, "wc3_move_large_crowd: shift-queued reached_b=%u/%u\n", reached_b, (unsigned)N);
    T_EQ(reached_b, (uint32_t)N);
}

#endif
