#ifdef BZ_TESTS
/*
 * Issue #2759: builder trapped when walled in by towers, measured in retail 1.29.2
 * (docs/games/warcraft-3/pathfinding.md#walled-in-builders-and-building-footprints):
 * - Case-insensitive umvt ("Fly", "FLY") flies over tower rings instead of turning immobile.
 * - SetUnitPathing(u, false) walks across tower rings for Build and Repair, not only Move.
 * - Flying builders repair towers surrounded by other towers instead of failing on ground-only slots.
 * - Buildings block movement only through their baked pathing footprint, never their ucol circle.
 * - Flying units do not block ground building placement and are not displaced by ground construction.
 * - Ghost (Agho) blockers let other units walk through them, matching Aeth, while keeping mover-side collision.
 */
#include "t_utils.h"

#define BWP_CELLS 64u // pathmap cells per side; 2048x2048 world centered on (0, 0)
#define BWP_STEPS 80  // server ticks (8 s at 10 Hz); plenty to cross a 384-unit tower wall

static char const bwp_ability_slk[] =
    "ID;PWXL;N;E\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"DataA1\"\nC;X4;K\"DataB1\"\nC;X5;K\"DataC1\"\nC;X6;K\"DataD1\"\n"
    "C;X7;K\"DataE1\"\nC;X8;K\"Rng1\"\nC;X9;K\"targs1\"\n"
    "C;X1;Y2;K\"Arep\"\nC;X2;K\"Arep\"\nC;X3;K0.35\nC;X4;K1.5\nC;X5;K0\nC;X6;K0.15\nC;X7;K0\nC;X8;K50\n"
    "C;X9;K\"ground,structure,friend,mechanical,nonancient\"\n"
    "C;X1;Y3;K\"Agho\"\nC;X2;K\"Agho\"\nC;X3;K0\nC;X4;K0\nC;X5;K0\nC;X6;K0\nC;X7;K0\nC;X8;K0\nC;X9;K\"_\"\n"
    "E\n";

static uint32_t const bwp_farm = MAKEFOURCC('h', 'h', 'o', 'u');
static uint32_t const bwp_peasant = MAKEFOURCC('h', 'p', 'e', 'a');
static uint32_t const bwp_footman = MAKEFOURCC('h', 'f', 'o', 'o');
static uint32_t const bwp_gryphon = MAKEFOURCC('h', 'g', 'r', 'y');

static void bwp_setup_open_world(void) {
    reset_entities();
    setup_test_world();
    T_ASSERT(run_test_jass("function main takes nothing returns nothing\nendfunction\n"));
    game.clients[0].ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 10000;
    game.clients[0].ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 10000;
    game.clients[0].ps.stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = 100;
}

/* Solid unwalkable (red), flyable (green = 0) pathing texture of w x h cells. */
static pathTex_t *bwp_make_solid_pathtex(uint32_t w, uint32_t h) {
    pathTex_t *pt = gi.MemAlloc(sizeof(*pt) + w * h * sizeof(color32_t));
    pt->width = (uint16_t)w;
    pt->height = (uint16_t)h;
    FOR_LOOP(i, w * h) pt->map[i] = (color32_t){ .r = 0, .g = 0, .b = 255, .a = 255 };
    return pt;
}

/* Completed solid structure baked into the static pathmap. */
static edict_t *bwp_place_tower(float x, float y, uint32_t cells, float collision) {
    static UnitData_t data; /* the "_" movement type every stock building has */
    edict_t *tower = alloc_test_unit(bwp_farm, x, y);
    data = *tower->data.UnitData, data.moveTypeName = "_";
    tower->data.UnitData = &data;
    tower->s.player = 0;
    tower->svflags |= SVF_MONSTER;
    tower->s.flags |= EF_BUILDING;
    tower->runtime.flags |= UNIT_BALANCE_BUILDING;
    tower->aiflags |= AI_IMMOBILE;
    tower->movetype = MOVETYPE_NONE;
    tower->collision = collision;
    tower->targtype = TARG_STRUCTURE;
    tower->s.model = 1;
    tower->health.value = tower->health.max_value = 500.0f;
    tower->pathtex = cells ? bwp_make_solid_pathtex(cells, cells) : NULL;
    gi.LinkEntity(tower);
    return tower;
}

/* Eight 4x4 (128x128) towers forming a sealed ring around (cx, cy). */
static void bwp_place_ring(float cx, float cy) {
    static float const off[8][2] = {
        { -128, -128 }, { 0, -128 }, { 128, -128 },
        { -128,    0 },              { 128,    0 },
        { -128,  128 }, { 0,  128 }, { 128,  128 },
    };
    FOR_LOOP(i, 8) bwp_place_tower(cx + off[i][0], cy + off[i][1], 4, 72.0f);
    CM_BakeStaticObstacles();
}

static void bwp_step_unit(edict_t *ent, uint32_t frames) {
    level.started = level.scriptsStarted = true;
    FOR_LOOP(i, frames) {
        if (!ent->inuse) break;
        level.time += FRAMETIME;
        globals.RunFrame();
        CM_ProcessPathJobs(65536);
    }
}

/* 1.29.2 recognizes umvt case-insensitively ("Fly", "FLY"): both spawn as flyers and fly over a tower ring. */
TEST(wc3_builder_wall_pathing, case_insensitive_fly_movetp_escapes_tower_ring) {
    static cstring_t const cases[] = { "Fly", "FLY" };
    FOR_LOOP(c, 2) {
        unitModification_t edit = { .modID = MAKEFOURCC('u', 'm', 'v', 't'), .type = mod_moveType, .data = (void *)cases[c] };
        unitData_t row = { .originalUnitID = bwp_peasant, .numbeOfModifications = 1, .modifications = &edit };
        mapInfo_t map = { .num_originalUnits = 1, .originalUnits = &row };
        vec2_t const at = { 0.0f, 0.0f }, dest = { 384.0f, 0.0f };

        bwp_setup_open_world();
        G_SetMapUnitOverrides(&map);
        bwp_place_ring(0.0f, 0.0f);
        edict_t *builder = unit_create(0, bwp_peasant, &at, 0.0f);
        T_NOT_NULL(builder);
        T_ASSERT((builder->aiflags & AI_FLYING) != 0);
        T_ASSERT((builder->aiflags & AI_IMMOBILE) == 0);
        T_EQ(M_UnitStaticPathingFlags(builder), CM_PATHING_UNFLYABLE);
        T_ASSERT(G_IssuePointOrderById(builder, G_OrderId("move"), &dest));
        bwp_step_unit(builder, BWP_STEPS);
        T_ASSERT(builder->s.origin2.x > 300.0f);
        reset_entities();
        G_SetMapUnitOverrides(NULL);
    }
}

/* 1.29.2 lets a SetUnitPathing(u, false) builder walk straight through a tower ring to build and repair outside. */
TEST(wc3_builder_wall_pathing, no_pathing_builder_builds_and_repairs_across_tower_ring) {
    slkTestData_t *rows = parse_slk_string(bwp_ability_slk), *old = G_SetSLKRows("AbilityData", rows);
    UnitData_t data;
    UnitProfile_t profile = { .builds = "hhou" };
    UnitAbilities_t abils = { .abilList = "AHbu,Arep" };
    vec2_t const site = { 384.0f, 0.0f };

    bwp_setup_open_world();
    bwp_place_ring(0.0f, 0.0f);
    edict_t *builder = alloc_test_unit(bwp_peasant, 0.0f, 0.0f);
    data = *builder->data.UnitData;
    data.race = STR_HUMAN;
    data.moveTypeName = "foot";
    builder->data.UnitData = &data;
    builder->data.UnitProfile = &profile;
    builder->data.UnitAbilities = &abils;
    builder->s.player = 0;
    builder->svflags |= SVF_MONSTER;
    builder->movetype = MOVETYPE_STEP;
    builder->stand = unit_stand;
    builder->think = monster_think;
    builder->collision = 16.0f;
    builder->unitinfo.MoveSpeed = 250.0f;
    unit_stand(builder);
    G_SetUnitFlag(builder, UNIT_FLAG_NO_PATHING, true);
    gi.LinkEntity(builder);

    T_ASSERT(G_IssueBuildOrder(builder, bwp_farm, &site));
    bwp_step_unit(builder, BWP_STEPS);
    edict_t *built = NULL;
    FILTER_EDICTS(ent, ent->inuse && ent->s.class_id == bwp_farm && !(ent->s.flags & EF_NOT_SELECTABLE) &&
                  Vector2_distance(&ent->s.origin2, &site) < 64.0f) built = ent;
    T_NOT_NULL(built);
    T_ASSERT(builder->s.origin2.x > 220.0f);

    /* Move back inside the ring and repair a damaged tower outside it. */
    builder->stand(builder);
    builder->s.origin2 = (vec2_t){ 0.0f, 0.0f };
    builder->s.origin.x = 0.0f;
    builder->s.origin.y = 0.0f;
    gi.LinkEntity(builder);
    static UnitBalance_t const repair_bal = { .maxHealth = 500, .reptm = 10, .buildTime = 10 };
    edict_t *damaged = bwp_place_tower(-384.0f, 0.0f, 4, 72.0f);
    damaged->data.UnitBalance = &repair_bal;
    CM_BakeStaticObstacles();
    damaged->health.value = 100.0f;
    T_ASSERT(G_IssueTargetOrderById(builder, G_OrderId("repair"), damaged));
    bwp_step_unit(builder, BWP_STEPS);
    T_ASSERT(builder->s.origin2.x < -220.0f);
    T_ASSERT(damaged->health.value > 100.0f);

    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
    reset_entities();
}

/* A flying builder flies over a ring of towers to repair a damaged tower that has no walkable ground beside it. */
TEST(wc3_builder_wall_pathing, flying_builder_repairs_walled_in_tower) {
    slkTestData_t *rows = parse_slk_string(bwp_ability_slk), *old = G_SetSLKRows("AbilityData", rows);
    UnitData_t data;
    UnitAbilities_t abils = { .abilList = "AHbu,Arep" };

    static UnitBalance_t const repair_bal = { .maxHealth = 500, .reptm = 10, .buildTime = 10 };
    bwp_setup_open_world();
    bwp_place_ring(384.0f, 0.0f);
    edict_t *damaged = bwp_place_tower(384.0f, 0.0f, 4, 72.0f);
    damaged->data.UnitBalance = &repair_bal;
    CM_BakeStaticObstacles();
    damaged->health.value = 100.0f;

    edict_t *builder = alloc_test_unit(bwp_peasant, 0.0f, 0.0f);
    data = *builder->data.UnitData;
    data.race = STR_HUMAN;
    data.moveTypeName = "fly";
    builder->data.UnitData = &data;
    builder->data.UnitAbilities = &abils;
    builder->s.player = 0;
    builder->svflags |= SVF_MONSTER;
    builder->movetype = MOVETYPE_STEP;
    builder->aiflags |= AI_FLYING;
    builder->stand = unit_stand;
    builder->think = monster_think;
    builder->collision = 16.0f;
    builder->unitinfo.MoveSpeed = 250.0f;
    unit_stand(builder);
    gi.LinkEntity(builder);

    T_ASSERT(G_IssueTargetOrderById(builder, G_OrderId("repair"), damaged));
    bwp_step_unit(builder, BWP_STEPS);
    T_ASSERT(builder->s.origin2.x > 220.0f);
    T_ASSERT(damaged->health.value > 100.0f);

    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
    reset_entities();
}

/* 1.29.2 blocks movement by a building's baked pathing texture, never its ucol circle (Z_col31, P_nopath_bldg). */
TEST(wc3_builder_wall_pathing, buildings_block_by_footprint_not_collision_circle) {
    vec2_t const dest = { 256.0f, 0.0f };

    /* Two 6x6 (192x192) towers with ucol=120 leave a 64-unit (2-cell) gap at y in [-32, 32]. */
    bwp_setup_open_world();
    bwp_place_tower(0.0f, -128.0f, 6, 120.0f);
    bwp_place_tower(0.0f,  128.0f, 6, 120.0f);
    CM_BakeStaticObstacles();
    edict_t *foot = alloc_test_unit(bwp_footman, -256.0f, 0.0f);
    foot->s.player = 0;
    foot->svflags |= SVF_MONSTER;
    foot->movetype = MOVETYPE_STEP;
    foot->stand = unit_stand;
    foot->think = monster_think;
    foot->collision = 31.0f;
    foot->unitinfo.MoveSpeed = 270.0f;
    gi.LinkEntity(foot);
    T_ASSERT(G_IssuePointOrderById(foot, G_OrderId("move"), &dest));
    float gap_max_y = 0.0f;
    level.started = level.scriptsStarted = true;
    FOR_LOOP(i, BWP_STEPS) {
        level.time += FRAMETIME;
        globals.RunFrame();
        CM_ProcessPathJobs(65536);
        gap_max_y = MAX(gap_max_y, fabsf(foot->s.origin2.y));
    }
    T_ASSERT(foot->s.origin2.x > 200.0f);
    T_ASSERT(gap_max_y < 32.0f);

    /* A building without a pathing texture lets ground units walk straight through its centre despite ucol=72. */
    bwp_setup_open_world();
    bwp_place_tower(0.0f, 0.0f, 0, 72.0f);
    CM_BakeStaticObstacles();
    edict_t *peasant = alloc_test_unit(bwp_peasant, -128.0f, 0.0f);
    peasant->s.player = 0;
    peasant->svflags |= SVF_MONSTER;
    peasant->movetype = MOVETYPE_STEP;
    peasant->stand = unit_stand;
    peasant->think = monster_think;
    peasant->collision = 16.0f;
    peasant->unitinfo.MoveSpeed = 220.0f;
    gi.LinkEntity(peasant);
    T_ASSERT(G_IssuePointOrderById(peasant, G_OrderId("move"), &dest));
    float max_y = 0.0f;
    level.started = level.scriptsStarted = true;
    FOR_LOOP(i, 40) {
        level.time += FRAMETIME;
        globals.RunFrame();
        CM_ProcessPathJobs(65536);
        max_y = MAX(max_y, fabsf(peasant->s.origin2.y));
    }
    T_ASSERT(peasant->s.origin2.x > 180.0f);
    T_ASSERT(max_y < 1.0f);
    reset_entities();
}

/* 1.29.2 places ground buildings under enemy or paused flyers and never displaces flyers on build start. */
TEST(wc3_builder_wall_pathing, flying_units_do_not_block_or_displace_for_ground_buildings) {
    vec2_t const site = { 64.0f, 64.0f };
    vec2_t snapped;

    bwp_setup_open_world();
    edict_t *builder = alloc_test_unit(bwp_peasant, -64.0f, 64.0f);
    builder->s.player = 0;
    builder->svflags |= SVF_MONSTER;
    builder->collision = 16.0f;
    gi.LinkEntity(builder);
    T_EQ(G_EvaluateBuildPlacement(builder, bwp_farm, &site, &snapped), PLACE_OK);

    /* Enemy flying unit directly over the site does not block ground placement. */
    edict_t *enemy_flyer = alloc_test_unit(bwp_gryphon, snapped.x, snapped.y);
    enemy_flyer->s.player = 1;
    enemy_flyer->svflags |= SVF_MONSTER;
    enemy_flyer->movetype = MOVETYPE_STEP;
    enemy_flyer->aiflags |= AI_FLYING;
    enemy_flyer->collision = 16.0f;
    gi.LinkEntity(enemy_flyer);
    T_EQ(G_EvaluateBuildPlacement(builder, bwp_farm, &site, &snapped), PLACE_OK);

    /* Paused allied flying unit directly over the site does not block ground placement either. */
    enemy_flyer->s.player = 0;
    G_SetUnitFlag(enemy_flyer, UNIT_FLAG_PAUSED, true);
    T_EQ(G_EvaluateBuildPlacement(builder, bwp_farm, &site, &snapped), PLACE_OK);

    /* Unpaused allied flying unit over a spawned structure is not displaced by G_DisplaceBuildOccupants. */
    G_SetUnitFlag(enemy_flyer, UNIT_FLAG_PAUSED, false);
    edict_t *tower = bwp_place_tower(snapped.x, snapped.y, 4, 72.0f);
    T_ASSERT(G_DisplaceBuildOccupants(builder, tower));
    T_ASSERT(!enemy_flyer->movement || !enemy_flyer->movement->displacement_active);
    reset_entities();
}

/* 1.29.2 lets units walk straight through an Agho (Ghost) blocker while Agho movers still detour around normal units. */
TEST(wc3_builder_wall_pathing, ghost_agho_blocker_is_walk_through_asymmetrically) {
    slkTestData_t *rows = parse_slk_string(bwp_ability_slk), *old = G_SetSLKRows("AbilityData", rows);
    UnitAbilities_t const ghost = { .abilList = "Agho" };
    vec2_t const dest = { 160.0f, 0.0f };

    /* Plain mover walks straight through an Agho blocker. */
    bwp_setup_open_world();
    edict_t *blocker = alloc_test_unit(bwp_peasant, 80.0f, 0.0f);
    blocker->s.player = 0;
    blocker->svflags |= SVF_MONSTER;
    blocker->movetype = MOVETYPE_STEP;
    blocker->s.model = 1;
    blocker->collision = 16.0f;
    blocker->stand = unit_stand;
    blocker->data.UnitAbilities = &ghost;
    S_UnitAbilityEvent(blocker, A_UNIT_INIT);
    unit_stand(blocker);
    gi.LinkEntity(blocker);

    edict_t *mover = alloc_test_unit(bwp_peasant, 0.0f, 0.0f);
    mover->s.player = 0;
    mover->svflags |= SVF_MONSTER;
    mover->movetype = MOVETYPE_STEP;
    mover->collision = 16.0f;
    mover->stand = unit_stand;
    mover->think = monster_think;
    mover->unitinfo.MoveSpeed = 220.0f;
    gi.LinkEntity(mover);
    T_ASSERT(G_IssuePointOrderById(mover, G_OrderId("move"), &dest));
    float max_y = 0.0f;
    level.started = level.scriptsStarted = true;
    FOR_LOOP(i, 40) {
        level.time += FRAMETIME;
        globals.RunFrame();
        CM_ProcessPathJobs(65536);
        max_y = MAX(max_y, fabsf(mover->s.origin2.y));
    }
    T_ASSERT(mover->s.origin2.x > 120.0f);
    T_ASSERT(max_y < 1.0f);

    /* An Agho mover still detours around a plain blocker (asymmetric, 1.29.2 G_agho_vs_plain). */
    bwp_setup_open_world();
    edict_t *plain = alloc_test_unit(bwp_peasant, 80.0f, 0.0f);
    plain->s.player = 0;
    plain->svflags |= SVF_MONSTER;
    plain->movetype = MOVETYPE_STEP;
    plain->s.model = 1;
    plain->collision = 16.0f;
    plain->stand = unit_stand;
    unit_stand(plain);
    gi.LinkEntity(plain);

    edict_t *ghost_mover = alloc_test_unit(bwp_peasant, 0.0f, 0.0f);
    ghost_mover->s.player = 0;
    ghost_mover->svflags |= SVF_MONSTER;
    ghost_mover->movetype = MOVETYPE_STEP;
    ghost_mover->collision = 16.0f;
    ghost_mover->stand = unit_stand;
    ghost_mover->think = monster_think;
    ghost_mover->unitinfo.MoveSpeed = 220.0f;
    ghost_mover->data.UnitAbilities = &ghost;
    S_UnitAbilityEvent(ghost_mover, A_UNIT_INIT);
    gi.LinkEntity(ghost_mover);
    T_ASSERT(G_IssuePointOrderById(ghost_mover, G_OrderId("move"), &dest));
    max_y = 0.0f;
    level.started = level.scriptsStarted = true;
    FOR_LOOP(i, 50) {
        level.time += FRAMETIME;
        globals.RunFrame();
        CM_ProcessPathJobs(65536);
        max_y = MAX(max_y, fabsf(ghost_mover->s.origin2.y));
    }
    T_ASSERT(ghost_mover->s.origin2.x > 120.0f);
    T_ASSERT(max_y > 10.0f);

    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
    reset_entities();
}

#endif
