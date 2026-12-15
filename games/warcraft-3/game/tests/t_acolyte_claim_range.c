#ifdef BZ_TESTS
#include "t_utils.h"

static char const acr_slk[] =
    "ID;PWXL;N;E\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"DataA1\"\nC;X4;K\"DataB1\"\n"
    "C;X5;K\"DataC1\"\nC;X6;K\"DataD1\"\nC;X7;K\"Rng1\"\n"
    "C;X1;Y2;K\"Agld\"\nC;X2;K\"Agld\"\nC;X3;K12500\nC;X4;K1\nC;X5;K1\n"
    "C;X1;Y3;K\"Abgm\"\nC;X2;K\"Abgm\"\nC;X3;K10\nC;X4;K1\nC;X5;K5\nC;X6;K200\n"
    "C;X1;Y4;K\"Aaha\"\nC;X2;K\"Aaha\"\nC;X7;K200\n"
    "C;X1;Y5;K\"A0ha\"\nC;X2;K\"Aaha\"\nC;X7;K120\n"
    "E\n";

static UnitAbilities_t const acr_parent_abilities = { .abilList = "Agld" };
static UnitAbilities_t const acr_mine_abilities = { .abilList = "Abgm" };
static UnitAbilities_t const acr_stock_abilities = { .abilList = "Aaha" };
static UnitAbilities_t const acr_custom_abilities = { .abilList = "A0ha" };
static UnitBalance_t const acr_mine_balance = { .collision = 50 };

typedef struct {
    slkTestData_t *rows, *old;
    edict_t *mine;
    pathTex_t *path;
} acrFixture_t;

static acrFixture_t acr_begin_mine(void) {
    reset_entities();
    setup_test_world();
    level.time = 0;
    acrFixture_t fix = {0};
    fix.rows = parse_slk_string(acr_slk);
    fix.old = G_SetSLKRows("AbilityData", fix.rows);
    edict_t *parent = alloc_test_unit(MAKEFOURCC('n', 'g', 'o', 'l'), 512, 512);
    parent->data.UnitAbilities = &acr_parent_abilities;
    parent->resources = 12500;
    fix.mine = alloc_test_unit(MAKEFOURCC('u', 'g', 'o', 'l'), 512, 512);
    fix.mine->data.UnitAbilities = &acr_mine_abilities;
    fix.mine->data.UnitBalance = &acr_mine_balance;
    fix.mine->s.player = game.clients[0].ps.number;
    fix.mine->collision = 128;
    T_ASSERT(S_MineOverlayBind(fix.mine, parent));

    /* A 16-cell path texture with an eight-cell no-walk core, as in the stock Gold Mine. */
    fix.path = calloc(1, sizeof(pathTex_t) + 16 * 16 * sizeof(color32_t));
    fix.path->width = fix.path->height = 16;
    for (uint32_t y = 4; y < 12; y++)
        for (uint32_t x = 4; x < 12; x++)
            fix.path->map[y * 16 + x].b = 255;
    fix.mine->pathtex = fix.path;
    return fix;
}

static void acr_end_mine(acrFixture_t *fix) {
    fix->mine->pathtex = NULL;
    reset_entities();
    free(fix->path);
    G_SetSLKRows("AbilityData", fix->old);
    free_slk_rows(fix->rows);
}

static edict_t *acr_worker(float dx, float dy, UnitAbilities_t const *abilities) {
    edict_t *worker = alloc_test_unit(MAKEFOURCC('u', 'a', 'c', 'o'), 512 + dx, 512 + dy);
    worker->data.UnitAbilities = abilities;
    worker->s.player = game.clients[0].ps.number;
    worker->svflags |= SVF_MONSTER;
    worker->movetype = MOVETYPE_STEP;
    worker->stand = unit_stand;
    worker->think = monster_think;
    worker->collision = 16;
    worker->unitinfo.MoveSpeed = 220;
    worker->facing = atan2f(-dy, -dx);
    unit_stand(worker);
    gi.LinkEntity(worker);
    return worker;
}

static void acr_tick(void) {
    level.time += FRAMETIME;
    G_RunEntities();
    CM_ProcessPathJobs(65536);
}

static bool acr_claims_at_start(edict_t *mine, float dx, float dy, UnitAbilities_t const *abilities) {
    edict_t *worker = acr_worker(dx, dy, abilities);
    T_ASSERT(S_AcolyteHarvestOrder(worker, mine));
    acr_tick();
    bool const active = S_AcolyteHarvestIsActive(worker);
    G_FreeEdict(worker);
    return active;
}

#include "t_acolyte_slot_positions.inc"
#include "t_acolyte_departure.inc"

TEST(wc3_acolyte_claim_range, same_authored_reach_on_the_axis_and_diagonal) {
    acrFixture_t fix = acr_begin_mine();
    T_ASSERT(acr_claims_at_start(fix.mine, 264, 0, &acr_stock_abilities));
    T_ASSERT(!acr_claims_at_start(fix.mine, 268, 0, &acr_stock_abilities));
    T_ASSERT(acr_claims_at_start(fix.mine, 264 * 0.6f, -264 * 0.8f, &acr_stock_abilities));
    T_ASSERT(!acr_claims_at_start(fix.mine, 268 * 0.6f, -268 * 0.8f, &acr_stock_abilities));
    T_ASSERT(acr_claims_at_start(fix.mine, 184, 0, &acr_custom_abilities));
    T_ASSERT(!acr_claims_at_start(fix.mine, 188, 0, &acr_custom_abilities));
    acr_end_mine(&fix);
}

TEST(wc3_acolyte_claim_range, an_unfinished_foreign_or_full_mine_has_no_slot) {
    acrFixture_t fix = acr_begin_mine();
    edict_t *worker = acr_worker(240, 0, &acr_stock_abilities);
    uint32_t const owner = fix.mine->s.player;
    fix.mine->s.player = (owner + 1) % MAX_PLAYERS;
    T_ASSERT(!G_IssueUnitTargetOrder(worker, "harvest", fix.mine, false, worker->s.player));
    fix.mine->s.player = owner;
    G_AddConstruction(fix.mine);
    T_ASSERT(!G_IssueUnitTargetOrder(worker, "harvest", fix.mine, false, worker->s.player));
    G_FreeConstruction(fix.mine);

    FOR_LOOP(i, 5) {
        edict_t *miner = acr_worker(240, 0, &acr_stock_abilities);
        T_ASSERT(G_IssueUnitTargetOrder(miner, "harvest", fix.mine, false, miner->s.player));
        acr_tick();
        T_ASSERT(S_AcolyteHarvestIsActive(miner));
    }
    T_ASSERT(G_IssueUnitTargetOrder(worker, "harvest", fix.mine, false, worker->s.player));
    acr_tick();
    T_ASSERT(!S_AcolyteHarvestIsActive(worker));
    acr_end_mine(&fix);
}
#endif
