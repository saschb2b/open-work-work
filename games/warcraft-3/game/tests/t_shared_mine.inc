/* #2657. Each bit names the grantor. Revocation starts with both grants and leaves the indicated one. */
enum {
    SHARED_A = 1,
    SHARED_B = 2,
    SHARED_BOTH = SHARED_A | SHARED_B,
    SHARED_REVOKE = 4
};

/* Issue B's order before contact, during occupation or on A's return leg. */
typedef enum {
    SHARED_TOGETHER,
    SHARED_INSIDE,
    SHARED_RETURN,
    SHARED_NO_PASSIVE
} sharedOrder_t;

/* Two peasants beside a one-place mine, with a separate Town Hall on each side. */
static edict_t *shared_mine_unit(uint32_t owner, float x, bool hall) {
    static UnitAbilities_t const deposit = { .abilList = "Argl" }, gather = { .abilList = "Ahar" };
    uint32_t const id = hall ? MAKEFOURCC('h','t','o','w') : MAKEFOURCC('h','p','e','a');
    edict_t *ent = alloc_test_unit(id, x, 0);
    ent->s.player = owner;
    ent->data.UnitAbilities = hall ? &deposit : &gather;
    ent->health.value = ent->health.max_value = 500;
    ent->collision = hall ? 64 : 16;
    ent->movetype = hall ? MOVETYPE_NONE : MOVETYPE_STEP;
    ent->s.model = 1;
    if (!hall) {
        ent->stand = unit_stand;
        ent->think = monster_think;
        ent->unitinfo.MoveSpeed = 190;
        unit_stand(ent);
    }
    gi.LinkEntity(ent);
    return ent;
}

/* The third listener keeps A's grant and gains or loses B's while B works the second load. */
static void shared_mine_run(sharedOrder_t delay, unsigned grants, unsigned gold) {
    static UnitAbilities_t const ore = { .abilList = "Agld" };
    static uint8_t cells[64 * 64];
    warningFixture_t fixture = warning_test_begin();
    slkTestData_t *rows = parse_slk_string(
        "C;Y1;X1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"DataA1\"\nC;X4;K\"DataB1\"\nC;X5;K\"DataC1\"\n"
        "C;Y2;X1;K\"Agld\"\nC;X2;K\"Agld\"\nC;X3;K12500\nC;X4;K1\nC;X5;K1\n"
        "C;Y3;X1;K\"Ahar\"\nC;X2;K\"Ahar\"\nC;X3;K1\nC;X4;K10\nC;X5;K10\nE\n");
    slkTestData_t *old = G_SetSLKRows("AbilityData", rows);
    level.time = 0;
    CM_SetupTestPathmap(64, 64, cells);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = {-1024,-1024}, .max = {1024,1024}));
    edict_t *mine = alloc_test_unit(MAKEFOURCC('n','g','o','l'), 0, 0);
    mine->data.UnitAbilities = &ore;
    mine->s.player = PLAYER_NEUTRAL_PASSIVE;
    mine->health.value = mine->health.max_value = 1500;
    mine->resources = gold;
    mine->collision = 64;
    mine->die = unit_die;
    G_InitSounds(mine);
    mine->sound->death = WARNING_WORLD;
    edict_t *worker[2], *hall[2];
    bool entered[2] = {0}, loaded[2] = {0};
    FOR_LOOP(i, 2) {
        if (delay != SHARED_NO_PASSIVE) level.alliances[i][1-i] = 1u << ALLIANCE_PASSIVE;
        if (grants & ((1u << i) | SHARED_REVOKE)) level.alliances[i][1-i] |= 1u << ALLIANCE_SHARED_ADVANCED_CONTROL;
        game.clients[i].ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 0;
        hall[i] = shared_mine_unit(i, i ? 480 : -480, true);
        worker[i] = shared_mine_unit(i, i ? 90 : -90, false);
    }
    bool const share = grants == SHARED_BOTH || (grants & SHARED_REVOKE);
    bool const grant = grants & SHARED_B;
    level.alliances[0][2] = 1u << ALLIANCE_SHARED_ADVANCED_CONTROL;
    if (!grant) level.alliances[1][2] = 1u << ALLIANCE_SHARED_ADVANCED_CONTROL;
    unsigned world = 0;
    uint32_t left = 0;
    uint32_t const order = G_OrderId("harvest");
    T_ASSERT(G_IssueTargetOrderById(worker[0], order, mine));
    if (delay == SHARED_TOGETHER) {
        T_ASSERT(G_IssueTargetOrderById(worker[1], order, mine));
        T_EQ(G_ScriptCurrentOrderId(worker[1]), order);
    }
    FOR_LOOP(frame, 45) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
        if (mine->sound->world_pending == WARNING_WORLD) world++;
        CM_ProcessPathJobs(65536);
        if ((delay == SHARED_INSIDE || delay == SHARED_NO_PASSIVE) && !entered[0] && S_GoldMineWorkerIsInside(worker[0]))
            T_EQ(G_IssueTargetOrderById(worker[1], order, mine), share);
        if (delay == SHARED_TOGETHER && !share && frame == 2)
            T_EQ(G_ScriptCurrentOrderId(worker[1]), 0u);
        if (left && G_Time() == left + 1900)
            T_ASSERT(!G_IssueTargetOrderById(worker[1], order, mine));
        if (left && G_Time() == left + 2000) break;
        if ((grants & SHARED_REVOKE) && !entered[1] && S_GoldMineWorkerIsInside(worker[1])) {
            unsigned const src = (grants & SHARED_A) ? 1 : 0;
            T_EQ(mine->resources, gold - 10);
            G_SetPlayerAlliance(&game.clients[src].ps, &game.clients[1-src].ps, ALLIANCE_SHARED_ADVANCED_CONTROL, false);
            G_SetPlayerAlliance(&game.clients[1].ps, &game.clients[2].ps, ALLIANCE_SHARED_ADVANCED_CONTROL, grant);
        }
        FOR_LOOP(i, 2) {
            edict_t *w = worker[i];
            if (S_GoldMineWorkerIsInside(w)) entered[i] = true;
            if (!loaded[i] && w->harvest && w->harvest->gold) {
                loaded[i] = true;
                T_EQ(w->harvest->gold, 10u);
                T_EQ(w->goalentity, hall[i]);
                T_EQ(G_ScriptCurrentOrderId(w), G_OrderId("resumeharvesting"));
                if (!i && delay == SHARED_RETURN) {
                    left = G_Time();
                    T_EQ(G_IssueTargetOrderById(worker[1], order, mine), share);
                }
            }
        }
    }
    FOR_LOOP(i, 2) {
        bool const mines = !i || share;
        T_EQ(entered[i], mines);
        T_EQ(loaded[i], mines);
        T_ASSERT(!worker[i]->harvest || !worker[i]->harvest->gold);
        T_EQ(game.clients[i].ps.stats[PLAYERSTATE_RESOURCE_GOLD], mines ? 10 : 0);
    }
    T_EQ(mine->resources, gold - (share ? 20 : 10));
    if (!share) T_EQ(G_ScriptCurrentOrderId(worker[1]), 0u);
    if (delay == SHARED_RETURN) {
        T_EQ(G_Time() - left, 2000u);
        T_ASSERT(G_IssueTargetOrderById(worker[1], order, mine));
    }
    if (share) {
        unsigned const cue = gold == 20 ? WARNING_MINE_COLLAPSE : WARNING_MINE_LOW;
        T_EQ(warning_plays[1][cue], 1u);
        T_EQ(warning_plays[0][cue], grant ? 1u : 0u);
        T_EQ(warning_plays[2][cue], (grants & SHARED_REVOKE) && grant ? 1u : 0u);
        T_EQ(warning_bad_delivery, 0u);
    }
    T_EQ(world, share && gold == 20 ? 1u : 0u);
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
    warning_test_end(&fixture);
}

TEST(wc3_shared_mine, consecutive) {
    FOR_LOOP(i, 4) shared_mine_run(SHARED_INSIDE, i, 20);
    shared_mine_run(SHARED_RETURN, 0, 20);
    shared_mine_run(SHARED_NO_PASSIVE, 0, 20);
    shared_mine_run(SHARED_NO_PASSIVE, SHARED_BOTH, 20);
}

TEST(wc3_shared_mine, simultaneous) {
    FOR_LOOP(i, 4) shared_mine_run(SHARED_TOGETHER, i, 20);
}

TEST(wc3_shared_mine, change_grant_inside) {
    for (unsigned src = SHARED_A; src <= SHARED_B; src++) {
        shared_mine_run(SHARED_TOGETHER, SHARED_REVOKE | src, 1520);
        shared_mine_run(SHARED_TOGETHER, SHARED_REVOKE | src, 20);
    }
}
