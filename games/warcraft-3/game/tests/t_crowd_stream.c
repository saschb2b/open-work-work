#ifdef BZ_TESTS
/*
 * t_crowd_stream.c — reinforcements arriving one by one behind a fight (issue #2888, crowd-stream.md).
 *
 * Footmen Frenzy's barracks attack-move one unit after another to the same point. Each arrival used to park behind
 * the last one, so the stream stood in a single file hundreds of units long beside the fight. The same army is sent
 * here as a single file, as a block and through a choke, with fighters of both sides engaged beyond the point.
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

#define CST_CELLS 256 // pathmap cells per side; 8192 world units, room for the march
#define CST_COLLISION 31.0f // world units; Footman and Skeleton Mage UnitBalance collision class
#define CST_SPACING 72.0f // world units; block grid, over one body width
#define CST_STREAM 32u // reinforcements; a file of them is four packed radii long
#define CST_FRONT 6u // fighters per side that keep the fight going
#define CST_FRONT_X -900.0f // world units; the fight, past the acquisition range of a unit at the point
#define CST_ARRIVE_TICKS 420u // ticks (42 s); the last of the stream has walked in and settled
#define CST_QUIET_TICKS 50u // ticks (5 s); window in which the settled crowd may not search
#define CST_RAID_X -450.0f // world units; a raid in sight of the units at the point, not of a file's tail
#define CST_RAID_TICKS 100u // ticks (10 s); time the settled crowd has to join against it
#define CST_JOINED 24u // units; at least this many of the 32 swing at the raid in time
#define CST_PACKED 560.0f // world units; farthest a unit may stand from the point: 32 bodies of radius 31 fill a disc of about 190, a loose crowd twice that
#define CST_QUIET_CHECKS 80u // pathability checks a unit; the half-second gap checks of CST_QUIET_TICKS and no search

typedef enum { CST_FILE, CST_BLOCK, CST_CHOKE } cstArrival_t;

/* One reinforcement order: how the army comes, what it is told and whether a raid follows its arrival. */
typedef struct {
    cstArrival_t arrival;
    cstring_t order;
    bool raid;
} cstScene_t;

/* What one arrival left behind: the farthest and mean distance from the point, how many units still moved or searched
 * once settled, and how many swung at the raid and how soon (mean tick, CST_RAID_TICKS for one that never did). */
typedef struct {
    float far, mean, first;
    uint32_t moved, detours, checks, quiet_detours, quiet_checks, swung;
    double ms;
} cstResult_t;

static uint8_t cst_cells[CST_CELLS * CST_CELLS];
static edict_t *cst_stream[CST_STREAM];

static edict_t *cst_unit(uint32_t player, float x, float y, bool ranged) {
    edict_t *ent = alloc_test_unit(MAKEFOURCC('h', 'f', 'o', 'o'), x, y);
    T_NOT_NULL(ent);
    ent->s.player = player;
    ent->svflags |= SVF_MONSTER;
    ent->movetype = MOVETYPE_STEP;
    ent->collision = CST_COLLISION;
    ent->unitinfo.MoveSpeed = 270.0f;
    ent->unitinfo.TurnSpeed = 0.6f;
    ent->unitinfo.PropWindow = (float)M_PI / 3.0f;
    ent->unitinfo.AcquireRange = ent->runtime.acquisition_range = ranged ? 600.0f : 500.0f;
    ent->s.model = 1; /* IS_HOLLOW requires a model */
    ent->targtype = TARG_GROUND;
    ent->health.value = ent->health.max_value = 1000000.0f; /* the fight outlasts the test */
    ent->stand = unit_stand;
    ent->think = monster_think;
    ent->die = unit_die;
    ent->unit_state->weaps_on = WC3_WEAPS_ON_SET | 1u;
    ent->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = ranged ? WPN_INSTANT : WPN_NORMAL,
        .damageBase = 10, .numberOfDice = 1, .sidesPerDie = 2, .damagePoint = 0.5f, .backswingPoint = 0.5f,
        .cooldown = 1.0f, .range = ranged ? 500.0f : 90.0f, .rangeBuffer = 250.0f,
        .targetsAllowed = WC3_TARGET_FLAG_GROUND);
    gi.LinkEntity(ent);
    unit_stand(ent);
    return ent;
}

static void cst_reset(bool choke) {
    reset_entities();
    setup_test_world();
    memset(cst_cells, 0, sizeof(cst_cells));
    /* A wall across the stream's way at x 608..672 with a 192 gap, three Footmen wide. */
    if (choke) FOR_LOOP(y, CST_CELLS)
        if (y < CST_CELLS / 2 - 3 || y >= CST_CELLS / 2 + 3)
            cst_cells[y * CST_CELLS + CST_CELLS / 2 + 19] = cst_cells[y * CST_CELLS + CST_CELLS / 2 + 20] = 0xff;
    CM_SetupTestPathmap(CST_CELLS, CST_CELLS, cst_cells);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = { -CST_CELLS * 16.0f, -CST_CELLS * 16.0f },
                                          .max = { CST_CELLS * 16.0f, CST_CELLS * 16.0f }));
    gi.ClearWorld();
    level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    FOR_LOOP(p, 2) ((mapInfo_t *)level.mapinfo)->players[p].playerType = kPlayerTypeHuman;
    T_ASSERT(run_test_jass("function main takes nothing returns nothing\nendfunction\n"));
}

static void cst_tick(void) {
    level.started = level.scriptsStarted = true;
    level.time += FRAMETIME;
    globals.RunFrame();
}

/* Ticks until each of the stream swings at a raid of Footmen; counted into r. */
static void cst_raid(cstResult_t *r) {
    uint32_t swing[CST_STREAM] = { 0 };
    FOR_LOOP(i, CST_FRONT) cst_unit(1, CST_RAID_X, ((float)i - (CST_FRONT - 1) * 0.5f) * CST_SPACING, false);
    FOR_LOOP(tick, CST_RAID_TICKS) {
        cst_tick();
        FOR_LOOP(i, CST_STREAM)
            if (!swing[i] && !strncmp(cst_stream[i]->currentmove->animation, "attack", 6)) swing[i] = tick + 1;
    }
    FOR_LOOP(i, CST_STREAM)
        r->swung += swing[i] != 0, r->first += (float)(swing[i] ? swing[i] : CST_RAID_TICKS) / CST_STREAM;
}

/* Sends the army to the point and measures where it stands once the last unit has had time to arrive. Fighters of
 * both sides hold a front beyond the point all the while, out of the stream's acquisition range. */
static cstResult_t cst_arrive(cstScene_t scene) {
    vec2_t const point = { 0.0f, 0.0f };
    vec2_t settled[CST_STREAM];
    cstResult_t r = { 0 };

    cst_reset(scene.arrival == CST_CHOKE);
    FOR_LOOP(i, CST_FRONT) {
        float const y = ((float)i - (CST_FRONT - 1) * 0.5f) * CST_SPACING;
        cst_unit(0, CST_FRONT_X + 45.0f, y, false);
        cst_unit(1, CST_FRONT_X - 45.0f, y, false);
    }
    FOR_LOOP(i, CST_STREAM) {
        vec2_t const at = scene.arrival == CST_FILE ? MAKE(vec2_t, 800.0f + (float)i * 90.0f, 0.0f) :
            MAKE(vec2_t, 900.0f + (float)(i / 8) * CST_SPACING, ((float)(i % 8) - 3.5f) * CST_SPACING);
        cst_stream[i] = cst_unit(0, at.x, at.y, i % 2);
        T_ASSERT(unit_issueorder(cst_stream[i], scene.order, &point));
    }
    CM_ResetTestPathPerfStats();
    S_MoveCrowdResetStats();
    clock_t const t0 = clock();
    FOR_LOOP(tick, CST_ARRIVE_TICKS) cst_tick();
    r.ms = (double)(clock() - t0) * 1000.0 / CLOCKS_PER_SEC / CST_ARRIVE_TICKS;
    r.detours = S_MoveCrowdDetourSearches();
    r.checks = CM_GetTestPathPerfStats().pathability_checks;
    FOR_LOOP(i, CST_STREAM) {
        float const dist = Vector2_distance(&cst_stream[i]->s.origin2, &point);
        settled[i] = cst_stream[i]->s.origin2, r.far = MAX(r.far, dist), r.mean += dist / CST_STREAM;
    }
    CM_ResetTestPathPerfStats();
    S_MoveCrowdResetStats();
    FOR_LOOP(tick, CST_QUIET_TICKS) cst_tick();
    r.quiet_detours = S_MoveCrowdDetourSearches();
    r.quiet_checks = CM_GetTestPathPerfStats().pathability_checks;
    FOR_LOOP(i, CST_STREAM) r.moved += Vector2_distance(&cst_stream[i]->s.origin2, &settled[i]) > 1.0f;
    if (scene.raid) cst_raid(&r);
    fprintf(stderr, "wc3_crowd_stream: %s %s far=%.0f mean=%.0f moved=%u detours=%u checks=%u quiet_detours=%u "
            "quiet_checks=%u ms_per_tick=%.3f swung=%u first=%.0f\n",
            MAKE(cstring_t[], "file", "block", "choke")[scene.arrival], scene.order, r.far, r.mean, r.moved, r.detours,
            r.checks, r.quiet_detours, r.quiet_checks, r.ms, r.swung, r.first);
    return r;
}

/* However it comes, the stream stands round the point and no longer searches. */
static void cst_packed(cstArrival_t arrival, cstring_t order) {
    cstResult_t const r = cst_arrive(MAKE(cstScene_t, arrival, order));
    T_ASSERT(r.far < CST_PACKED);
    T_EQ(r.moved, 0u);
    T_EQ(r.quiet_detours, 0u);
    T_ASSERT(r.detours < CST_STREAM);
    T_ASSERT(r.quiet_checks < CST_STREAM * CST_QUIET_CHECKS);
}

TEST(wc3_crowd_stream, a_single_file_of_attack_moves_packs_round_the_point) { cst_packed(CST_FILE, "attack"); }
TEST(wc3_crowd_stream, a_block_of_attack_moves_packs_round_the_point) { cst_packed(CST_BLOCK, "attack"); }
TEST(wc3_crowd_stream, attack_moves_through_a_choke_pack_round_the_point) { cst_packed(CST_CHOKE, "attack"); }
TEST(wc3_crowd_stream, a_single_file_of_moves_packs_round_the_point) { cst_packed(CST_FILE, "move"); }

/* The tail of a single file stood out of sight of an enemy at the point; a packed crowd joins the fight. */
TEST(wc3_crowd_stream, a_settled_stream_joins_a_fight_at_the_point) {
    cstResult_t const r = cst_arrive(MAKE(cstScene_t, CST_FILE, "attack", true));
    T_ASSERT(r.swung >= CST_JOINED);
}

#endif
