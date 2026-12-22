#ifdef BZ_TESTS
#include "t_utils.h"
#include "../skills/s_skills.h"

static char const gma_ability_data[] =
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

static UnitAbilities_t gma_mine_abilities = { .abilList = "Agld" };
static UnitAbilities_t gma_peon_abilities = { .abilList = "Ahar" };
static UnitAbilities_t gma_hall_abilities = { .abilList = "Argd" };
static uint8_t gma_pathmap[64 * 64];
enum { GMA_WORKERS = 6 };

void harvestgold_minegold(edict_t *ent);

static edict_t *gma_unit(uint32_t type, float x, float y, UnitAbilities_t *abilities) {
    edict_t *ent = alloc_test_unit(type, x, y);
    ent->data.UnitAbilities = abilities;
    ent->s.player = 0;
    ent->collision = 64;
    ent->movetype = MOVETYPE_NONE;
    ent->s.model = 1;
    ent->health.value = ent->health.max_value = 1000;
    ent->stand = unit_stand;
    ent->die = unit_die;
    return ent;
}

static edict_t *gma_world(slkTestData_t **rows, slkTestData_t **old) {
    reset_entities();
    setup_test_world();
    level.time = 0;
    *rows = parse_slk_string(gma_ability_data);
    *old = G_SetSLKRows("AbilityData", *rows);
    CM_SetupTestPathmap(64, 64, gma_pathmap);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = {-1024.0f, -1024.0f}, .max = {1024.0f, 1024.0f}));
    edict_t *mine = gma_unit(MAKEFOURCC('n', 'g', 'o', 'l'), -400, 0, &gma_mine_abilities);
    mine->resources = 12500;
    mine->s.player = PLAYER_NEUTRAL_PASSIVE;
    gi.LinkEntity(mine);
    edict_t *hall = gma_unit(MAKEFOURCC('o', 'g', 'r', 'e'), 30, 0, &gma_hall_abilities);
    gi.LinkEntity(hall);
    return mine;
}

static edict_t *gma_peon(float x, float y) {
    edict_t *ent = gma_unit(MAKEFOURCC('o', 'p', 'e', 'o'), x, y, &gma_peon_abilities);
    ent->svflags |= SVF_MONSTER;
    ent->collision = 16;
    ent->movetype = MOVETYPE_STEP;
    ent->think = monster_think;
    ent->unitinfo.MoveSpeed = 190;
    gi.LinkEntity(ent);
    unit_stand(ent);
    return ent;
}

static void gma_step(uint32_t frames) {
    FOR_LOOP(i, frames) {
        level.time += FRAMETIME;
        G_RunEntities();
        CM_ProcessPathJobs(65536);
    }
}

static void gma_cleanup(slkTestData_t *rows, slkTestData_t *old) {
    reset_entities();
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

TEST(wc3_gold_mine_admission, crossed_arrival_stays_in_order_after_save) {
    slkTestData_t *rows, *old;
    cstring_t path = Test_TempPath("mine-wait-order.bin");
    edict_t *mine = gma_world(&rows, &old);
    edict_t *older = gma_peon(-235, 0);
    edict_t *occupant = gma_peon(-480, 0);
    edict_t *younger = gma_peon(-400, 80);

    T_ASSERT(G_IssueUnitTargetOrder(occupant, "harvest", mine, false, 0));
    gma_step(1);
    T_ASSERT(S_GoldMineWorkerIsInside(occupant));
    T_ASSERT(G_IssueUnitTargetOrder(older, "harvest", mine, false, 0));
    gma_step(1);
    T_ASSERT(G_IssueUnitTargetOrder(younger, "harvest", mine, false, 0));
    gma_step(1);
    T_ASSERT(older->currentmove->travel);
    T_STREQ(younger->currentmove->animation, "stand");
    gma_step(6);
    T_STREQ(older->currentmove->animation, "stand");
    T_ASSERT(S_GoldMineWorkerIsInside(occupant));
    T_ASSERT(!S_GoldMineWorkerIsInside(older));
    T_ASSERT(!S_GoldMineWorkerIsInside(younger));

    T_ASSERT(WriteGame(path));
    T_ASSERT(ReadGame(path));
    /* The save reloads authored ability rows by unit type. Reattach the synthetic rows used by this fixture. */
    mine->data.UnitAbilities = &gma_mine_abilities;
    older->data.UnitAbilities = younger->data.UnitAbilities = occupant->data.UnitAbilities = &gma_peon_abilities;
    gma_step(2);
    T_ASSERT(S_GoldMineWorkerIsInside(younger));
    T_ASSERT(!S_GoldMineWorkerIsInside(older));
    T_EQ(mine->resources, 12490u);
    gma_step(10);
    T_ASSERT(S_GoldMineWorkerIsInside(older));
    T_ASSERT(!S_GoldMineWorkerIsInside(younger));
    T_EQ(mine->resources, 12480u);
    remove(path);
    gma_cleanup(rows, old);
}

TEST(wc3_gold_mine_admission, a_cancelled_wait_rejoins_behind_an_existing_waiter) {
    slkTestData_t *rows, *old;
    edict_t *mine = gma_world(&rows, &old);
    edict_t *first = gma_peon(-400, -80);
    edict_t *occupant = gma_peon(-480, 0);
    edict_t *second = gma_peon(-400, 80);

    T_ASSERT(G_IssueUnitTargetOrder(occupant, "harvest", mine, false, 0));
    gma_step(1);
    T_ASSERT(S_GoldMineWorkerIsInside(occupant));
    T_ASSERT(G_IssueUnitTargetOrder(first, "harvest", mine, false, 0));
    gma_step(1);
    T_ASSERT(G_IssueUnitTargetOrder(second, "harvest", mine, false, 0));
    gma_step(1);
    T_STREQ(first->currentmove->animation, "stand");
    T_STREQ(second->currentmove->animation, "stand");
    T_ASSERT(unit_issueimmediateorder(first, "stop"));
    T_NOT_NULL(G_GetGoldMine(first));
    if (G_GetGoldMine(first))
        T_EQ(G_GetGoldMine(first)->waiting_since, 0u);
    T_ASSERT(G_IssueUnitTargetOrder(first, "harvest", mine, false, 0));
    gma_step(1);
    /* A retry at a full mine must keep the original timestamp. Resetting the second waiter's timestamp here
     * would tie it with the lower edict that just rejoined. */
    harvestgold_minegold(second);
    T_ASSERT(!S_GoldMineWorkerIsInside(second));
    gma_step(7);
    T_ASSERT(S_GoldMineWorkerIsInside(second));
    T_ASSERT(!S_GoldMineWorkerIsInside(first));
    gma_cleanup(rows, old);
}

TEST(wc3_gold_mine_admission, six_peons_take_turns_without_shortening_the_stay) {
    slkTestData_t *rows, *old;
    edict_t *mine = gma_world(&rows, &old);
    edict_t *workers[GMA_WORKERS];
    uint32_t entries[GMA_WORKERS] = {0}, last_entered[GMA_WORKERS] = {0};
    bool inside[GMA_WORKERS] = {false};
    FOR_LOOP(i, GMA_WORKERS) {
        workers[i] = gma_peon(-280, -100.0f + 40.0f * i);
        T_ASSERT(G_IssueUnitTargetOrder(workers[i], "harvest", mine, false, 0));
    }
    FOR_LOOP(frame, 400) {
        gma_step(1);
        FOR_LOOP(i, GMA_WORKERS) {
            bool const hidden = S_GoldMineWorkerIsInside(workers[i]);
            if (hidden && !inside[i]) {
                last_entered[i] = level.time;
                entries[i]++;
            } else if (!hidden && inside[i]) {
                T_EQ(level.time - last_entered[i], 1000u);
            }
            inside[i] = hidden;
        }
    }
    FOR_LOOP(i, GMA_WORKERS)
        T_ASSERT(entries[i] >= 5u);
    T_EQ(mine->resources, 12110u);
    gma_cleanup(rows, old);
}

/* 1.29.2's netted miners stayed outside a free mine for the 12 s of their nets and went on afterwards (net-on-workers.j,
 * #2139). One that waits its turn is passed over, and has no miner before it to call it in later. */
TEST(wc3_gold_mine_admission, a_netted_waiter_is_passed_over_and_goes_in_when_it_is_free) {
    slkTestData_t *rows, *old;
    edict_t *mine = gma_world(&rows, &old);
    edict_t *occupant = gma_peon(-480, 0);
    edict_t *held = gma_peon(-400, -80);
    edict_t *next = gma_peon(-400, 80);

    T_ASSERT(G_IssueUnitTargetOrder(occupant, "harvest", mine, false, 0));
    gma_step(1);
    T_ASSERT(S_GoldMineWorkerIsInside(occupant));
    T_ASSERT(G_IssueUnitTargetOrder(held, "harvest", mine, false, 0));
    gma_step(1);
    T_ASSERT(G_IssueUnitTargetOrder(next, "harvest", mine, false, 0));
    gma_step(1);
    T_STREQ(held->currentmove->animation, "stand");
    T_NOT_NULL(unit_applystatus(held, &(status_application_t){ .buff = "Beng", .level = 1, .duration = 3.0f }));
    S_NetEndsWork(held); /* waiting is no work */
    gma_step(12);
    T_ASSERT(S_GoldMineWorkerIsInside(next));
    T_ASSERT(!S_GoldMineWorkerIsInside(held));
    gma_step(10);
    T_ASSERT(!S_GoldMineWorkerIsInside(next));
    T_ASSERT(!S_GoldMineWorkerIsInside(held));
    T_EQ(G_GetCurrentOrderId(held), G_OrderId("harvest"));
    gma_step(10);
    T_ASSERT(S_GoldMineWorkerIsInside(held));
    gma_cleanup(rows, old);
}

TEST(wc3_gold_mine_admission, a_netted_worker_beside_the_mine_goes_in_when_it_is_free) {
    slkTestData_t *rows, *old;
    edict_t *mine = gma_world(&rows, &old);
    edict_t *worker = gma_peon(-400, -80);

    T_ASSERT(G_IssueUnitTargetOrder(worker, "harvest", mine, false, 0));
    T_ASSERT(worker->currentmove->travel);
    T_NOT_NULL(unit_applystatus(worker, &(status_application_t){ .buff = "Beng", .level = 1, .duration = 1.0f }));
    gma_step(8);
    T_ASSERT(!S_GoldMineWorkerIsInside(worker));
    T_EQ(G_GetCurrentOrderId(worker), G_OrderId("harvest"));
    gma_step(5);
    T_ASSERT(S_GoldMineWorkerIsInside(worker));
    gma_cleanup(rows, old);
}
#endif
