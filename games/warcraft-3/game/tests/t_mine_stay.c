#ifdef BZ_TESTS
/*
 * How long a worker stays in a one-worker Gold Mine (#1900). Agld's mining duration is 1.0 s, and 1.29.2 let five
 * Peons out of a full mine once a second (econ-harvest probe: 840 gold in 84 s, a deposit every 0.99 s). A waiting
 * worker let in by the leaving one ticked its first 100 ms in that same frame when its edict came later in the frame,
 * so it left after 0.9 s: Open Work Work's Peons mined 920 gold in the same 84 s.
 */
#include "t_utils.h"

#define MST_CELLS 64 // pathing cells per side of the open test map, 2048 world units
#define MST_MINE_X -400.0f // world x of the mine centre; the Great Hall stands east of it on the same line
#define MST_GAP 430.0f // mine to hall, centre to centre: legs of about 245 as at 1.29.2's 45-degree site
#define MST_WORKERS 6 // one more than a mine fed on 5.0 s trips takes at 1.0 s each, so workers queue
#define MST_FRAMES 400 // server frames of 100 ms a run lasts, 40 s
#define MST_STAYS 16 // stays recorded per worker; a queued worker gets in at most once in 6 s

static char const mst_slk[] =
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

static uint8_t mst_pathmap[MST_CELLS * MST_CELLS];

/* A worker of the run and the times it entered and left the mine, in ms of level time. */
typedef struct {
    edict_t *ent;
    uint32_t enter[MST_STAYS], leave[MST_STAYS];
    uint32_t nenter, nleave;
    bool hidden;
} mstWorker_t;

static edict_t *mst_unit(uint32_t class_id, float x, float y, float collision, cstring_t abilities) {
    static UnitAbilities_t abil[MST_WORKERS + 2];
    static uint32_t next;
    edict_t *ent = alloc_test_unit(class_id, x, y);
    UnitAbilities_t *ab = &abil[next++ % (MST_WORKERS + 2)];
    ab->abilList = abilities;
    ent->data.UnitAbilities = ab, ent->collision = collision, ent->s.player = 0;
    ent->health.value = ent->health.max_value = 1000.0f;
    return ent;
}

/* An open world with a Gold Mine and a Great Hall, and MST_WORKERS Peons sent to harvest it. */
static edict_t *mst_world(mstWorker_t *w) {
    edict_t *mine, *hall;
    reset_entities(); setup_test_world(); level.time = 0;
    memset(mst_pathmap, 0, sizeof(mst_pathmap));
    CM_SetupTestPathmap(MST_CELLS, MST_CELLS, mst_pathmap);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = {-1024.0f, -1024.0f}, .max = {1024.0f, 1024.0f}));
    mine = mst_unit(MAKEFOURCC('n','g','o','l'), MST_MINE_X, 0, 64.0f, "Agld");
    mine->resources = 12500, mine->s.player = PLAYER_NEUTRAL_PASSIVE, mine->movetype = MOVETYPE_NONE, mine->s.model = 1;
    gi.LinkEntity(mine);
    hall = mst_unit(MAKEFOURCC('o','g','r','e'), MST_MINE_X + MST_GAP, 0, 64.0f, "Argd");
    hall->movetype = MOVETYPE_NONE, hall->s.model = 1;
    gi.LinkEntity(hall);
    FOR_LOOP(i, MST_WORKERS) {
        edict_t *ent = mst_unit(MAKEFOURCC('o','p','e','o'), MST_MINE_X + 120.0f, -100.0f + 40.0f * i, 16.0f, "Ahar");
        ent->movetype = MOVETYPE_STEP, ent->unitinfo.MoveSpeed = 190.0f;
        ent->stand = unit_stand, ent->die = unit_die, ent->think = monster_think;
        gi.LinkEntity(ent);
        unit_stand(ent);
        w[i] = (mstWorker_t){ .ent = ent };
        harvest_gold_start(ent, mine);
    }
    return mine;
}

/* Runs the real frame loop and records each worker's mine entries and exits (hidden while inside). */
static void mst_run(mstWorker_t *w, uint32_t frames) {
    FOR_LOOP(frame, frames) {
        level.time += FRAMETIME;
        G_RunEntities();
        CM_ProcessPathJobs(65536);
        FOR_LOOP(i, MST_WORKERS) {
            bool const hidden = w[i].ent->s.renderfx & RF_HIDDEN;
            if (hidden && !w[i].hidden && w[i].nenter < MST_STAYS)
                w[i].enter[w[i].nenter++] = level.time;
            if (!hidden && w[i].hidden && w[i].nleave < MST_STAYS)
                w[i].leave[w[i].nleave++] = level.time;
            w[i].hidden = hidden;
        }
    }
}

static void mst_install(slkTestData_t **rows, slkTestData_t **old) {
    *rows = parse_slk_string(mst_slk), *old = G_SetSLKRows("AbilityData", *rows);
}

static void mst_restore(slkTestData_t *rows, slkTestData_t *old) {
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

/* Every stay is the mine's 1.0 s, whichever edict the waiter is and whoever let it in, and a full mine lets one worker
 * out a second. */
TEST(wc3_mine_stay, every_worker_stays_one_second) {
    slkTestData_t *rows, *old;
    mstWorker_t w[MST_WORKERS];
    uint32_t stays = 0, queued = 0;

    mst_install(&rows, &old);
    mst_world(w);
    mst_run(w, MST_FRAMES);
    FOR_LOOP(i, MST_WORKERS) for (uint32_t n = 0; n < w[i].nleave; n++, stays++)
        T_EQ(w[i].leave[n] - w[i].enter[n], 1000u);
    FOR_LOOP(i, MST_WORKERS) FOR_LOOP(j, MST_WORKERS) for (uint32_t n = 0; n < w[i].nenter; n++)
        for (uint32_t m = 0; m < w[j].nleave; m++)
            queued += i != j && w[i].enter[n] == w[j].leave[m]; /* let in the frame the other left */
    T_ASSERT(stays >= 20);
    T_ASSERT(queued >= 10); /* the mine was full: the run covers the waiters' admission */
    mst_restore(rows, old);
}

/* A save keeps when the worker inside entered, so it leaves on time after a load. (The fixture's hand-set abilities
 * are not saved, so the loaded world is not played on.) */
TEST(wc3_mine_stay, a_save_keeps_the_entry_time) {
    cstring_t path = Test_TempPath("mine-stay.bin");
    slkTestData_t *rows, *old;
    mstWorker_t w[MST_WORKERS];
    goldMine_t *gmine = NULL;
    uint32_t entered = 0;

    mst_install(&rows, &old);
    mst_world(w);
    for (uint32_t frame = 0; frame < MST_FRAMES && !gmine; frame++) {
        mst_run(w, 1);
        FOR_LOOP(i, MST_WORKERS) if (!gmine && S_GoldMineWorkerIsInside(w[i].ent)) gmine = G_GetGoldMine(w[i].ent);
    }
    T_NOT_NULL(gmine);
    entered = gmine ? gmine->entered : 0;
    T_ASSERT(entered > 0);
    T_ASSERT(WriteGame(path));
    if (gmine) gmine->entered = 0;
    T_ASSERT(ReadGame(path));
    gmine = NULL;
    FOR_LOOP(i, MST_WORKERS) if (!gmine && S_GoldMineWorkerIsInside(w[i].ent)) gmine = G_GetGoldMine(w[i].ent);
    T_NOT_NULL(gmine);
    T_EQ(gmine ? gmine->entered : 0, entered);
    remove(path);
    mst_restore(rows, old);
}
#endif
