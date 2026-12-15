#ifdef BZ_TESTS
/*
 * A harvesting Peasant's gold trip (#1674). In 1.29.2 a worker walks its first trip at its own speed; from then on
 * each mine exit sets its speed so that a leg takes 2.0 s, up to 1.2 times its speed, so a trip is 5.0 s from any mine
 * close enough (docs/games/warcraft-3/harvest-timing.md#mining-gold). Open Work Work walked every leg at the unit's
 * speed: a trip was 1.0 s plus the walk, 3.6 s on a 245-unit leg.
 */
#include "t_utils.h"

#define GTP_CELLS 64 // pathing cells per side of the open test map, 2048 world units
#define GTP_MINE_X -400.0f // world x of the mine centre; the Town Hall stands east of it on the same line
#define GTP_FRAMES 600 // server frames of 100 ms a run lasts, 60 s: the first trip and seven or more paced ones
#define GTP_EVENTS 24 // deposits recorded per worker; a run makes at most 60 s / 3.4 s of them

static char const gtp_slk[] =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"alias\"\n"
    "C;Y1;X2;K\"code\"\n"
    "C;Y1;X3;K\"Data11\"\n"
    "C;Y1;X4;K\"Data12\"\n"
    "C;Y1;X5;K\"Data13\"\n"
    "C;Y2;X1;K\"Agld\"\n"
    "C;Y2;X2;K\"Agld\"\n"
    "C;Y2;X3;K12500\n"
    "C;Y2;X4;K1\n"
    "C;Y2;X5;K1\n"
    "C;Y3;X1;K\"Ahar\"\n"
    "C;Y3;X2;K\"Ahar\"\n"
    "C;Y3;X3;K10\n"
    "C;Y3;X4;K10\n"
    "C;Y3;X5;K10\n"
    "E\n";

static uint8_t gtp_pathmap[GTP_CELLS * GTP_CELLS];

/* When a worker of the run entered the mine and deposited, in ms of level time. */
typedef struct {
    edict_t *ent;
    uint32_t enter[GTP_EVENTS], deposit[GTP_EVENTS];
    uint32_t nenter, ndeposit;
    bool hidden, carrying;
} gtpWorker_t;

static edict_t *gtp_unit(uint32_t class_id, float x, float y, float collision, cstring_t abilities) {
    static UnitAbilities_t abil[4];
    static uint32_t next;
    edict_t *ent = alloc_test_unit(class_id, x, y);
    UnitAbilities_t *ab = &abil[next++ % 4];
    ab->abilList = abilities;
    ent->data.UnitAbilities = ab, ent->collision = collision, ent->s.player = 0;
    ent->health.value = ent->health.max_value = 1000.0f;
    return ent;
}

/* An open world with a Gold Mine and a Town Hall `gap` apart, centre to centre. */
static edict_t *gtp_world(float gap) {
    edict_t *mine, *hall;
    reset_entities(); setup_test_world(); level.time = 0;
    memset(gtp_pathmap, 0, sizeof(gtp_pathmap));
    CM_SetupTestPathmap(GTP_CELLS, GTP_CELLS, gtp_pathmap);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = {-1024.0f, -1024.0f}, .max = {1024.0f, 1024.0f}));
    mine = gtp_unit(MAKEFOURCC('n','g','o','l'), GTP_MINE_X, 0, 64.0f, "Agld");
    mine->resources = 12500, mine->s.player = PLAYER_NEUTRAL_PASSIVE, mine->movetype = MOVETYPE_NONE, mine->s.model = 1;
    gi.LinkEntity(mine);
    hall = gtp_unit(MAKEFOURCC('h','t','o','w'), GTP_MINE_X + gap, 0, 64.0f, "Argd");
    hall->movetype = MOVETYPE_NONE, hall->s.model = 1;
    gi.LinkEntity(hall);
    return mine;
}

static void gtp_worker(gtpWorker_t *w, edict_t *mine, float y) {
    edict_t *ent = gtp_unit(MAKEFOURCC('h','p','e','a'), GTP_MINE_X + 100.0f, y, 16.0f, "Ahar");
    ent->movetype = MOVETYPE_STEP, ent->unitinfo.MoveSpeed = 190.0f;
    ent->stand = unit_stand, ent->die = unit_die, ent->think = monster_think;
    gi.LinkEntity(ent);
    unit_stand(ent);
    *w = (gtpWorker_t){ .ent = ent };
    harvest_gold_start(ent, mine);
}

/* Runs the real frame loop and records each worker's mine entries and deposits. */
static void gtp_run(gtpWorker_t *w, uint32_t count) {
    FOR_LOOP(frame, GTP_FRAMES) {
        level.time += FRAMETIME;
        G_RunEntities();
        CM_ProcessPathJobs(65536);
        FOR_LOOP(i, count) {
            bool const hidden = w[i].ent->s.renderfx & RF_HIDDEN;
            bool const carrying = w[i].ent->harvest && w[i].ent->harvest->gold > 0;
            if (hidden && !w[i].hidden && w[i].nenter < GTP_EVENTS)
                w[i].enter[w[i].nenter++] = level.time;
            if (!carrying && w[i].carrying && w[i].ndeposit < GTP_EVENTS)
                w[i].deposit[w[i].ndeposit++] = level.time;
            w[i].hidden = hidden, w[i].carrying = carrying;
        }
    }
}

/* The deposit-to-deposit time of trip `n` (the trip that ends with deposit n + 1), in seconds. */
static float gtp_trip(gtpWorker_t const *w, uint32_t n) {
    return n + 1 < w->ndeposit ? (w->deposit[n + 1] - w->deposit[n]) / 1000.0f : 0.0f;
}

/* The walk from leaving the mine to the deposit of trip `n`, in seconds: the mine holds a worker 1.0 s. */
static float gtp_return_leg(gtpWorker_t const *w, uint32_t n) {
    return n < w->ndeposit && n < w->nenter ? (w->deposit[n] - w->enter[n]) / 1000.0f - 1.0f : 0.0f;
}

static void gtp_install(slkTestData_t **rows, slkTestData_t **old) {
    *rows = parse_slk_string(gtp_slk), *old = G_SetSLKRows("AbilityData", *rows);
}

static void gtp_restore(slkTestData_t *rows, slkTestData_t *old) {
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

#include "t_gold_first_entry.inc"
#include "t_gold_departure.inc"

/* A mine 430 from the hall, legs about 245 long as at 1.29.2's 45-degree site: the first trip walks at 190, every
 * later one settles at 5.0 s (1.29.2: 4.9 to 5.0 s; the walk at 190 took 1.45 to 1.5 s a leg). */
TEST(wc3_gold_trip_pace, a_near_mine_settles_at_five_seconds_a_trip) {
    slkTestData_t *rows, *old;
    gtpWorker_t w;

    gtp_install(&rows, &old);
    gtp_worker(&w, gtp_world(430.0f), 0.0f);
    gtp_run(&w, 1);
    T_ASSERT(w.ndeposit >= 8);
    T_ASSERT(gtp_return_leg(&w, 0) < 1.6f); /* the first trip walks at the unit's own 190 */
    for (uint32_t n = 3; n + 1 < w.ndeposit; n++) {
        T_ASSERT(fabsf(gtp_trip(&w, n) - 5.0f) <= 0.15f);
        T_ASSERT(fabsf(gtp_return_leg(&w, n) - 2.0f) <= 0.15f);
    }
    gtp_restore(rows, old);
}

/* A mine 800 from the hall, legs about 610 long: a 2.0 s leg would take 305 a second, so the worker stops at 1.2 times
 * its 190, 228 (1.29.2: 227.9, legs of 2.85 s, after first-trip legs of 3.4 s). */
TEST(wc3_gold_trip_pace, a_far_mine_caps_the_pace_at_one_point_two) {
    slkTestData_t *rows, *old;
    gtpWorker_t w;
    float first;

    gtp_install(&rows, &old);
    gtp_worker(&w, gtp_world(800.0f), 0.0f);
    gtp_run(&w, 1);
    T_ASSERT(w.ndeposit >= 6);
    first = gtp_return_leg(&w, 0);
    for (uint32_t n = 2; n < w.ndeposit; n++)
        T_ASSERT(fabsf(gtp_return_leg(&w, n) - first / 1.2f) <= 0.15f);
    T_ASSERT(first > 2.5f);
    gtp_restore(rows, old);
}

/* Two Peasants on the one-worker mine each keep their own 5.0 s trip, entering in turn (1.29.2: both at 5.0 s,
 * entering 1.0 to 1.2 s apart). The wait for the mine is part of the timed trip, so the two slow into slots. */
TEST(wc3_gold_trip_pace, two_workers_each_keep_five_seconds) {
    slkTestData_t *rows, *old;
    gtpWorker_t w[2];
    edict_t *mine;

    gtp_install(&rows, &old);
    mine = gtp_world(430.0f);
    gtp_worker(&w[0], mine, -40.0f);
    gtp_worker(&w[1], mine, 40.0f);
    gtp_run(w, 2);
    FOR_LOOP(i, 2) {
        T_ASSERT(w[i].ndeposit >= 8);
        for (uint32_t n = 4; n + 1 < w[i].ndeposit; n++)
            T_ASSERT(fabsf(gtp_trip(&w[i], n) - 5.0f) <= 0.15f);
    }
    for (uint32_t n = 4; n < w[0].nenter && n < w[1].nenter; n++) {
        uint32_t const a = w[0].enter[n], b = w[1].enter[n];
        T_ASSERT((a > b ? a - b : b - a) >= 1000); /* one worker in the mine at a time */
    }
    gtp_restore(rows, old);
}

/* The pace is the harvest's own: it sets the speed of the gold walks only, a plain move walks at the unit's speed,
 * and a new gather order walks its first trip at the unit's speed again. */
TEST(wc3_gold_trip_pace, the_pace_belongs_to_the_gold_walks) {
    slkTestData_t *rows, *old;
    gtpWorker_t w;
    edict_t *mine;
    float pace;

    gtp_install(&rows, &old);
    mine = gtp_world(430.0f);
    gtp_worker(&w, mine, 0.0f);
    gtp_run(&w, 1);
    T_ASSERT(w.ndeposit >= 8);
    pace = G_GetGoldMine(w.ent) ? G_GetGoldMine(w.ent)->pace : 0.0f;
    T_ASSERT(pace > 0.5f && pace < 0.9f); /* the near mine slowed it, as 1.29.2's 45-degree site to about 0.7 */
    for (int frame = 0; frame < 60 && !(w.ent->harvest && !(w.ent->s.renderfx & RF_HIDDEN)); frame++) {
        level.time += FRAMETIME;
        G_RunEntities();
    }
    T_ASSERT(w.ent->harvest && !(w.ent->s.renderfx & RF_HIDDEN)); /* walking the gold back */
    T_EQ(S_GoldTripPace(w.ent), pace);
    T_ASSERT(G_IssuePointOrderById(w.ent, G_OrderId("move"), &MAKE(vec2_t, w.ent->s.origin.x, 600.0f)));
    T_EQ(S_GoldTripPace(w.ent), 1.0f);
    harvest_gold_start(w.ent, mine);
    T_EQ(G_GetGoldMine(w.ent)->pace, 0.0f);
    T_EQ(S_GoldTripPace(w.ent), 1.0f);
    gtp_restore(rows, old);
}

/* A save keeps a worker's pace and the trip it is timing. (The fixture's hand-set abilities are not saved, so the
 * loaded world is not played on.) */
TEST(wc3_gold_trip_pace, a_save_keeps_the_pace) {
    cstring_t path = Test_TempPath("gold-trip-pace.bin");
    slkTestData_t *rows, *old;
    gtpWorker_t w;
    goldMine_t *gmine;
    float pace;
    uint32_t paced_at;

    gtp_install(&rows, &old);
    gtp_worker(&w, gtp_world(430.0f), 0.0f);
    gtp_run(&w, 1);
    T_NOT_NULL(gmine = G_GetGoldMine(w.ent));
    pace = gmine ? gmine->pace : 0.0f, paced_at = gmine ? gmine->paced_at : 0;
    T_ASSERT(pace > 0.5f && pace < 0.9f);
    T_ASSERT(WriteGame(path));
    if (gmine)
        gmine->pace = 1.0f, gmine->paced_at = 0;
    T_ASSERT(ReadGame(path));
    T_NOT_NULL(gmine = G_GetGoldMine(w.ent));
    T_EQ(gmine ? gmine->pace : 0.0f, pace);
    T_EQ(gmine ? gmine->paced_at : 0, paced_at);
    remove(path);
    gtp_restore(rows, old);
}
#endif
