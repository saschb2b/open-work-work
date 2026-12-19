#ifdef BZ_TESTS
/*
 * Issue #2814: flying and pathing-disabled builders must fly/walk straight across towers
 * instead of detouring around them or snapping destinations out of footprints, matching
 * retail Warcraft III 1.29.2 measurements (docs/games/warcraft-3/pathfinding.md).
 */
#include "t_utils.h"

#define FBD_STEPS 60 // server ticks (6 s at 10 Hz); enough to cross 512u at 250 speed

static char const fbd_ability_slk[] =
    "ID;PWXL;N;E\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"DataA1\"\nC;X4;K\"DataB1\"\nC;X5;K\"DataC1\"\nC;X6;K\"DataD1\"\n"
    "C;X7;K\"DataE1\"\nC;X8;K\"Rng1\"\nC;X9;K\"targs1\"\nC;X10;K\"UnitID1\"\n"
    "C;X1;Y2;K\"Arep\"\nC;X2;K\"Arep\"\nC;X3;K0.35\nC;X4;K1.5\nC;X5;K0\nC;X6;K0.15\nC;X7;K0\nC;X8;K50\n"
    "C;X9;K\"ground,structure,friend,mechanical,nonancient\"\nC;X10;K\"_\"\n"
    "C;X1;Y3;K\"Auns\"\nC;X2;K\"Auns\"\nC;X3;K0.75\nC;X4;K25\nC;X5;K0\nC;X6;K0\nC;X7;K0\nC;X8;K0\n"
    "C;X9;K\"ground,structure,player\"\nC;X10;K\"_\"\n"
    "C;X1;Y4;K\"Aloc\"\nC;X2;K\"Aloc\"\nC;X3;K0\nC;X4;K0\nC;X5;K0\nC;X6;K0\nC;X7;K0\nC;X8;K0\n"
    "C;X9;K\"_\"\nC;X10;K\"_\"\n"
    "C;X1;Y5;K\"Amrf\"\nC;X2;K\"Amrf\"\nC;X3;K\"nmed\"\nC;X4;K0\nC;X5;K0\nC;X6;K0\nC;X7;K0\nC;X8;K0\n"
    "C;X9;K\"_\"\nC;X10;K\"nmdm\"\n"
    "C;X1;Y6;K\"A0cf\"\nC;X2;K\"Amrf\"\nC;X3;K\"hpea\"\nC;X4;K0\nC;X5;K0\nC;X6;K0\nC;X7;K0\nC;X8;K0\n"
    "C;X9;K\"_\"\nC;X10;K\"hgry\"\n"
    "E\n";

static uint32_t const fbd_farm = MAKEFOURCC('h', 'h', 'o', 'u');
static uint32_t const fbd_peasant = MAKEFOURCC('h', 'p', 'e', 'a');
static uint32_t const fbd_acolyte = MAKEFOURCC('u', 'a', 'c', 'o');
static uint32_t const fbd_gryphon = MAKEFOURCC('h', 'g', 'r', 'y');
static uint32_t const fbd_locust = MAKEFOURCC('A', 'l', 'o', 'c');
static uint32_t const fbd_custom_crow = MAKEFOURCC('A', '0', 'c', 'f');

static void fbd_setup_world(void) {
    reset_entities();
    setup_test_world();
    T_ASSERT(run_test_jass("function main takes nothing returns nothing\nendfunction\n"));
    game.clients[0].ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 10000;
    game.clients[0].ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 10000;
    game.clients[0].ps.stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = 100;
}

static pathTex_t *fbd_make_pathtex(uint32_t w, uint32_t h, bool nofly) {
    pathTex_t *pt = gi.MemAlloc(sizeof(*pt) + w * h * sizeof(color32_t));
    pt->width = (uint16_t)w;
    pt->height = (uint16_t)h;
    FOR_LOOP(i, w * h) pt->map[i] = (color32_t){ .r = 255, .g = nofly ? 255 : 0, .b = 255, .a = 255 };
    return pt;
}

static edict_t *fbd_place_tower(float x, float y, bool nofly) {
    edict_t *tower = alloc_test_unit(fbd_farm, x, y);
    tower->s.player = 0;
    tower->svflags |= SVF_MONSTER;
    tower->s.flags |= EF_BUILDING;
    tower->runtime.flags |= UNIT_BALANCE_BUILDING;
    tower->aiflags |= AI_IMMOBILE;
    tower->movetype = MOVETYPE_NONE;
    tower->collision = 72.0f;
    tower->targtype = TARG_STRUCTURE;
    tower->s.model = 1;
    tower->health.value = tower->health.max_value = 500.0f;
    tower->pathtex = fbd_make_pathtex(4, 4, nofly);
    gi.LinkEntity(tower);
    return tower;
}

/* 3-tower vertical wall blocking the west side of (0, 0) while north/south/east remain open ground. */
static void fbd_place_west_wall(float x, float cy) {
    fbd_place_tower(x, cy - 128.0f, false);
    fbd_place_tower(x, cy, false);
    fbd_place_tower(x, cy + 128.0f, false);
}

static edict_t *fbd_make_worker(uint32_t id, float x, float y, float col, bool fly,
                                UnitData_t *data, UnitAbilities_t const *abils) {
    edict_t *u = alloc_test_unit(id, x, y);
    *data = *u->data.UnitData;
    data->race = id == fbd_acolyte ? STR_UNDEAD : STR_HUMAN;
    data->moveTypeName = fly ? "fly" : "foot";
    u->data.UnitData = data;
    if (abils) u->data.UnitAbilities = abils;
    u->s.player = 0;
    u->svflags |= SVF_MONSTER;
    u->movetype = MOVETYPE_STEP;
    if (fly) u->aiflags |= AI_FLYING;
    u->stand = unit_stand;
    u->think = monster_think;
    u->collision = col;
    u->unitinfo.MoveSpeed = 250.0f;
    u->unitinfo.PropWindow = (float)M_PI;
    u->facing = 0.0f;
    unit_stand(u);
    gi.LinkEntity(u);
    return u;
}

static float fbd_run_track_dy(edict_t *ent, float base_y, uint32_t frames) {
    float max_dy = 0.0f;
    level.started = level.scriptsStarted = true;
    FOR_LOOP(i, frames) {
        if (!ent->inuse) break;
        level.time += FRAMETIME;
        globals.RunFrame();
        CM_ProcessPathJobs(65536);
        max_dy = MAX(max_dy, fabsf(ent->s.origin2.y - base_y));
    }
    return max_dy;
}

/* 1.29.2: M_MoveStandPoint and player/group/patrol moves keep exact targets for SetUnitPathing(u, false). */
TEST(wc3_flying_builder_direct, no_pathing_stand_point_and_group_slots_never_snap) {
    UnitData_t data1, data2;
    vec2_t const on_tower = { 0.0f, 0.0f };
    vec2_t const past_ring = { 384.0f, 0.0f };
    vec2_t out;

    fbd_setup_world();
    /* Sealed 8-tower ring around (0, 0) plus a tower at (0, 0) for direct-on-tower click. */
    static float const ring[8][2] = {
        { -128, -128 }, { 0, -128 }, { 128, -128 },
        { -128,    0 },              { 128,    0 },
        { -128,  128 }, { 0,  128 }, { 128,  128 },
    };
    FOR_LOOP(i, 8) fbd_place_tower(ring[i][0], ring[i][1], false);
    CM_BakeStaticObstacles();

    edict_t *u1 = fbd_make_worker(fbd_peasant, 0.0f, 0.0f, 16.0f, false, &data1, NULL);
    G_SetUnitFlag(u1, UNIT_FLAG_NO_PATHING, true);
    /* Clicking past a sealed wall or onto a tower must keep the exact point, not snap to the near wall. */
    T_ASSERT(M_MoveStandPoint(u1, &past_ring, &out));
    T_ASSERT(fabsf(out.x - past_ring.x) < 0.01f);
    T_ASSERT(fabsf(out.y - past_ring.y) < 0.01f);

    vec2_t const on_wall = { 128.0f, 0.0f };
    T_ASSERT(M_MoveStandPoint(u1, &on_wall, &out));
    T_ASSERT(fabsf(out.x - on_wall.x) < 0.01f);
    T_ASSERT(fabsf(out.y - on_wall.y) < 0.01f);

    /* Player right-click (S_MovePlayerGroupOrder) with one NO_PATHING builder walks straight out over the wall. */
    edict_t *clent = G_GetPlayerEntityByNumber(0);
    T_NOT_NULL(clent);
    G_SelectEntity(clent->client, u1);
    T_ASSERT(S_MovePlayerGroupOrder(clent, &past_ring, "move"));
    float const max_dy = fbd_run_track_dy(u1, 0.0f, FBD_STEPS);
    T_ASSERT(u1->s.origin2.x > 350.0f);
    T_ASSERT(max_dy < 1.0f);

    /* GroupPointOrder with two NO_PATHING builders onto a tower keeps both slots over the tower, matching flyers. */
    fbd_setup_world();
    fbd_place_tower(0.0f, 0.0f, false);
    CM_BakeStaticObstacles();
    u1 = fbd_make_worker(fbd_peasant, -256.0f, -64.0f, 16.0f, false, &data1, NULL);
    edict_t *u2 = fbd_make_worker(fbd_peasant, -256.0f, 64.0f, 16.0f, false, &data2, NULL);
    G_SetUnitFlag(u1, UNIT_FLAG_NO_PATHING, true);
    G_SetUnitFlag(u2, UNIT_FLAG_NO_PATHING, true);
    edict_t *grp[2] = { u1, u2 };
    T_ASSERT(S_MoveScriptGroupOrder(grp, 2, G_OrderId("move"), &on_tower));
    T_NOT_NULL(u1->goalentity);
    T_NOT_NULL(u2->goalentity);
    T_ASSERT(fabsf(u1->goalentity->s.origin2.x) < 1.0f);
    T_ASSERT(fabsf(u2->goalentity->s.origin2.x) < 1.0f);
    T_ASSERT(fabsf(fabsf(u1->goalentity->s.origin2.y) - 64.0f) < 1.0f);
    T_ASSERT(fabsf(fabsf(u2->goalentity->s.origin2.y) - 64.0f) < 1.0f);

    /* Player Patrol click onto a tower with NO_PATHING keeps the exact tower coordinate. */
    fbd_setup_world();
    fbd_place_tower(0.0f, 0.0f, false);
    CM_BakeStaticObstacles();
    u1 = fbd_make_worker(fbd_peasant, -256.0f, 0.0f, 16.0f, false, &data1, NULL);
    G_SetUnitFlag(u1, UNIT_FLAG_NO_PATHING, true);
    clent = G_GetPlayerEntityByNumber(0);
    G_SelectEntity(clent->client, u1);
    ability_t const *patrol = FindAbilityForCommand(STR_CmdPatrol);
    T_NOT_NULL(patrol);
    S_AbilityCommand(clent, patrol);
    T_NOT_NULL(clent->client->menu.on_location_selected);
    if (clent->client->menu.on_location_selected) {
        T_ASSERT(clent->client->menu.on_location_selected(clent, &on_tower));
        T_NOT_NULL(u1->orders->patrol_b);
        if (u1->orders->patrol_b) {
            T_ASSERT(fabsf(u1->orders->patrol_b->s.origin2.x) < 0.01f);
            T_ASSERT(fabsf(u1->orders->patrol_b->s.origin2.y) < 0.01f);
        }
    }
    reset_entities();
}

/* 1.29.2: flying builder ordered to Repair or Unsummon a tower behind other towers flies straight over them. */
TEST(wc3_flying_builder_direct, flying_repair_and_unsummon_fly_straight_over_towers) {
    slkTestData_t *rows = parse_slk_string(fbd_ability_slk), *old = G_SetSLKRows("AbilityData", rows);
    UnitData_t data;
    UnitAbilities_t const rep_abils = { .abilList = "AHbu,Arep" };
    UnitAbilities_t const uns_abils = { .abilList = "AUbu,Auns" };
    static UnitBalance_t const rep_bal = { .maxHealth = 500, .reptm = 10, .buildTime = 10 };

    /* Half-walled damaged tower: west blocked by 3 towers, north/south/east open ground. */
    fbd_setup_world();
    fbd_place_west_wall(-128.0f, 0.0f);
    edict_t *damaged = fbd_place_tower(0.0f, 0.0f, false);
    damaged->data.UnitBalance = &rep_bal;
    CM_BakeStaticObstacles();
    damaged->health.value = 100.0f;

    edict_t *builder = fbd_make_worker(fbd_peasant, -256.0f, 0.0f, 16.0f, true, &data, &rep_abils);
    T_ASSERT(G_IssueTargetOrderById(builder, G_OrderId("repair"), damaged));
    float max_dy = fbd_run_track_dy(builder, 0.0f, FBD_STEPS);
    T_ASSERT(damaged->health.value > 100.0f);
    T_ASSERT(max_dy < 1.0f);

    /* Same layout with an under-construction Human tower. */
    fbd_setup_world();
    fbd_place_west_wall(-128.0f, 0.0f);
    edict_t *inprog = fbd_place_tower(0.0f, 0.0f, false);
    inprog->data.UnitBalance = &rep_bal;
    builder = fbd_make_worker(fbd_peasant, -256.0f, 0.0f, 16.0f, true, &data, &rep_abils);
    T_ASSERT(G_StartHumanConstruction(builder, inprog));
    CM_BakeStaticObstacles();
    T_ASSERT(G_IssueTargetOrderById(builder, G_OrderId("repair"), inprog));
    max_dy = fbd_run_track_dy(builder, 0.0f, FBD_STEPS);
    T_ASSERT(inprog->health.value > 55.0f);
    T_ASSERT(max_dy < 1.0f);

    /* Same layout for flying Acolyte Unsummon: must fly straight instead of detouring to an open ground slot. */
    fbd_setup_world();
    fbd_place_west_wall(-128.0f, 0.0f);
    edict_t *target = fbd_place_tower(0.0f, 0.0f, false);
    target->data.UnitBalance = &rep_bal;
    target->data.UnitData = &(UnitData_t){ .race = STR_UNDEAD }; /* Unsummon takes no other race (#2837) */
    CM_BakeStaticObstacles();

    edict_t *aco = fbd_make_worker(fbd_acolyte, -256.0f, 0.0f, 16.0f, true, &data, &uns_abils);
    T_ASSERT(G_IssueTargetOrderById(aco, G_OrderId("unsummon"), target));
    max_dy = fbd_run_track_dy(aco, 0.0f, FBD_STEPS);
    T_ASSERT(target->health.value < 500.0f);
    T_ASSERT(max_dy < 1.0f);

    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
    reset_entities();
}

/* 1.29.2: runtime UnitAddAbility(u, 'Aloc') applies Locust pathing-disabled traits immediately. */
TEST(wc3_flying_builder_direct, runtime_locust_add_walks_straight_through_towers) {
    slkTestData_t *rows = parse_slk_string(fbd_ability_slk), *old = G_SetSLKRows("AbilityData", rows);
    UnitData_t data;
    vec2_t const dest = { 256.0f, 0.0f };

    fbd_setup_world();
    fbd_place_tower(0.0f, 0.0f, false);
    CM_BakeStaticObstacles();

    edict_t *u = fbd_make_worker(fbd_peasant, -256.0f, 0.0f, 16.0f, false, &data, NULL);
    T_ASSERT(G_ActorAddSkill(u, fbd_locust));
    T_ASSERT(G_UnitHasFlag(u, UNIT_FLAG_NO_PATHING));
    T_ASSERT(u->collision < 0.001f);
    T_ASSERT(G_IssuePointOrderById(u, G_OrderId("move"), &dest));
    float const max_dy = fbd_run_track_dy(u, 0.0f, FBD_STEPS);
    T_ASSERT(u->s.origin2.x > 220.0f);
    T_ASSERT(max_dy < 1.0f);

    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
    reset_entities();
}

/* Custom Crow Form ability (code copied from Amrf) morphs a ground builder into a flying form that flies over towers. */
TEST(wc3_flying_builder_direct, custom_raven_form_morphs_builder_to_fly_over_towers) {
    slkTestData_t *rows = parse_slk_string(fbd_ability_slk), *old = G_SetSLKRows("AbilityData", rows);
    vec2_t const at = { -256.0f, 0.0f }, dest = { 256.0f, 0.0f };

    fbd_setup_world();
    fbd_place_west_wall(0.0f, 0.0f);
    CM_BakeStaticObstacles();

    edict_t *u = unit_create(0, fbd_peasant, &at, 0.0f);
    T_NOT_NULL(u);
    T_ASSERT(!(u->aiflags & AI_FLYING));
    T_ASSERT(G_ActorAddSkill(u, fbd_custom_crow));
    T_ASSERT(unit_issueimmediateorder(u, "ravenform"));
    T_EQ(u->class_id, fbd_gryphon);
    T_ASSERT((u->aiflags & AI_FLYING) != 0);

    T_ASSERT(G_IssuePointOrderById(u, G_OrderId("move"), &dest));
    float const max_dy = fbd_run_track_dy(u, 0.0f, FBD_STEPS);
    T_ASSERT(u->s.origin2.x > 220.0f);
    T_ASSERT(max_dy < 1.0f);

    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
    reset_entities();
}

/* 1.29.2: flying builders (ucol=16 and ucol=0) fly straight over completed and in-progress towers to build/move. */
TEST(wc3_flying_builder_direct, flying_builder_builds_and_moves_straight_over_tower_cluster) {
    slkTestData_t *rows = parse_slk_string(fbd_ability_slk), *old = G_SetSLKRows("AbilityData", rows);
    UnitData_t data;
    UnitProfile_t const profile = { .builds = "hhou" };
    UnitAbilities_t const abils = { .abilList = "AHbu,Arep" };
    vec2_t const site = { 256.0f, 0.0f };

    /* Completed + under-construction tower wall at x=0; flying builder builds at (+256, 0) with max_dy < 1. */
    fbd_setup_world();
    fbd_place_tower(0.0f, -128.0f, false);
    fbd_place_tower(0.0f,  128.0f, false);
    edict_t *inprog = fbd_place_tower(0.0f, 0.0f, false);
    edict_t *helper = fbd_make_worker(fbd_peasant, 96.0f, 0.0f, 16.0f, false, &data, &abils);
    T_ASSERT(G_StartHumanConstruction(helper, inprog));
    CM_BakeStaticObstacles();

    UnitData_t fdata;
    edict_t *builder = fbd_make_worker(fbd_peasant, -256.0f, 0.0f, 16.0f, true, &fdata, &abils);
    builder->data.UnitProfile = &profile;
    T_ASSERT(G_IssueBuildOrder(builder, fbd_farm, &site));
    float max_dy = fbd_run_track_dy(builder, 0.0f, FBD_STEPS);
    T_ASSERT(builder->s.origin2.x > 100.0f);
    T_ASSERT(max_dy < 1.0f);

    /* Zero-collision flying builder moves straight over a 3-tower wall and onto a tower via player right-click. */
    fbd_setup_world();
    fbd_place_west_wall(0.0f, 0.0f);
    CM_BakeStaticObstacles();
    edict_t *fly0 = fbd_make_worker(fbd_peasant, -256.0f, 0.0f, 0.0f, true, &fdata, NULL);
    edict_t *clent = G_GetPlayerEntityByNumber(0);
    G_SelectEntity(clent->client, fly0);
    vec2_t const on_tower = { 0.0f, 0.0f };
    T_ASSERT(S_MovePlayerGroupOrder(clent, &on_tower, "move"));
    max_dy = fbd_run_track_dy(fly0, 0.0f, FBD_STEPS);
    T_ASSERT(fabsf(fly0->s.origin2.x) < 1.0f);
    T_ASSERT(max_dy < 1.0f);

    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
    reset_entities();
}

/* Negative control: flying builder still detours around a tower whose pathTex marks green nofly cells. */
TEST(wc3_flying_builder_direct, flying_builder_still_detours_around_nofly_tower) {
    UnitData_t data;
    vec2_t const dest = { 256.0f, 0.0f };

    fbd_setup_world();
    fbd_place_tower(0.0f, 0.0f, true);
    CM_BakeStaticObstacles();

    edict_t *u = fbd_make_worker(fbd_peasant, -256.0f, 0.0f, 16.0f, true, &data, NULL);
    T_ASSERT(G_IssuePointOrderById(u, G_OrderId("move"), &dest));
    float const max_dy = fbd_run_track_dy(u, 0.0f, FBD_STEPS);
    T_ASSERT(u->s.origin2.x > 220.0f);
    T_ASSERT(max_dy > 48.0f);
    reset_entities();
}

#endif
