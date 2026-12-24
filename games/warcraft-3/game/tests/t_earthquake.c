#ifdef BZ_TESTS
#include "t_utils.h"

static pfWriteType_t terrain_deform_capture_types[32];
static int32_t terrain_deform_capture_values[32];
static float terrain_deform_capture_floats[16];
static uint32_t terrain_deform_capture_count, terrain_deform_capture_float_count;
static multicast_t terrain_deform_capture_to;
static vec3_t terrain_deform_capture_origin;

static void terrain_deform_capture_write(pfWriteType_t type, void const *data) {
    uint32_t slot = terrain_deform_capture_count++;
    if (slot < sizeof(terrain_deform_capture_types) / sizeof(terrain_deform_capture_types[0])) {
        terrain_deform_capture_types[slot] = type;
        if (type == PF_BYTE || type == PF_LONG) terrain_deform_capture_values[slot] = *(int32_t const *)data;
    }
    if (type == PF_FLOAT && terrain_deform_capture_float_count <
        sizeof(terrain_deform_capture_floats) / sizeof(terrain_deform_capture_floats[0]))
        terrain_deform_capture_floats[terrain_deform_capture_float_count++] = *(float const *)data;
}

static void terrain_deform_capture_multicast(vec3_t const *origin, multicast_t to) {
    terrain_deform_capture_origin = *origin, terrain_deform_capture_to = to;
}

TEST(wc3_spell, earthquake_waits_for_effect_delay_slows_ground_and_damages_structures_and_trees) {
    const char slk[] =
        "ID;PWXL;N;EBB;Y2;X14\n"
        "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"targs\"\n"
        "C;Y1;X4;K\"Cost1\"\nC;Y1;X5;K\"Cool1\"\nC;Y1;X6;K\"Rng1\"\n"
        "C;Y1;X7;K\"Dur1\"\nC;Y1;X8;K\"HeroDur1\"\nC;Y1;X9;K\"DataA1\"\n"
        "C;Y1;X10;K\"DataB1\"\nC;Y1;X11;K\"DataC1\"\nC;Y1;X12;K\"Area1\"\n"
        "C;Y1;X13;K\"BuffID1\"\nC;Y1;X14;K\"levels\"\n"
        "C;Y2;X1;K\"AOeq\"\nC;Y2;X2;K\"AOeq\"\nC;Y2;X3;K\"ground,structure,debris,enemy,tree\"\n"
        "C;Y2;X4;K\"0\"\nC;Y2;X5;K\"0\"\nC;Y2;X6;K\"1000\"\n"
        "C;Y2;X7;K\"5\"\nC;Y2;X8;K\"5\"\nC;Y2;X9;K\"2\"\n"
        "C;Y2;X10;K\"10\"\nC;Y2;X11;K\"0.75\"\nC;Y2;X12;K\"300\"\n"
        "C;Y2;X13;K\"BOeq\"\nC;Y2;X14;K\"1\"\nE\n";
    UnitAbilities_t abilities = { .abilList = "AOeq" };
    slkTestData_t *rows = parse_slk_string(slk), *old = G_SetSLKRows("AbilityData", rows);
    edict_t *caster = make_hero(MAKEFOURCC('O','f','a','r'), 500, 500, 0, 0);
    edict_t *ground = alloc_test_unit(MAKEFOURCC('o','g','r','u'), 50, 0);
    edict_t *air = alloc_test_unit(MAKEFOURCC('o','w','y','v'), 60, 0);
    edict_t *building = alloc_test_unit(MAKEFOURCC('o','b','u','r'), 70, 0);
    edict_t *tree = alloc_test_unit(MAKEFOURCC('L','T','l','t'), 80, 0);
    edict_t *rooted_ancient = alloc_test_unit(MAKEFOURCC('h','b','a','r'), 90, 0);
    edict_t *uprooted_ancient = alloc_test_unit(MAKEFOURCC('h','b','a','r'), 100, 0);
    edict_t *thinker = NULL;
    vec2_t point = { 0, 0 };

    caster->data.UnitAbilities = &abilities; caster->s.player = 0;
    ground->s.player = air->s.player = building->s.player = 1;
    rooted_ancient->s.player = uprooted_ancient->s.player = 1;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    ground->targtype = TARG_GROUND; ground->unitinfo.MoveSpeed = 300.0f;
    air->targtype = TARG_AIR; building->targtype = TARG_STRUCTURE; building->s.flags |= EF_BUILDING;
    ground->svflags |= SVF_MONSTER; air->svflags |= SVF_MONSTER; building->svflags |= SVF_MONSTER;
    rooted_ancient->targtype = uprooted_ancient->targtype = TARG_STRUCTURE;
    G_AddAncientRoot(rooted_ancient);
    G_AddAncientRoot(uprooted_ancient);
    G_GetAncientRoot(rooted_ancient)->ability = G_GetAncientRoot(uprooted_ancient)->ability = MAKEFOURCC('A','r','o','o');
    G_GetAncientRoot(rooted_ancient)->mode = ANCIENT_ROOTED;
    rooted_ancient->s.flags |= EF_BUILDING;
    G_GetAncientRoot(uprooted_ancient)->mode = ANCIENT_UPROOTED;
    uprooted_ancient->s.flags &= ~EF_BUILDING;
    rooted_ancient->svflags |= SVF_MONSTER; uprooted_ancient->svflags |= SVF_MONSTER;
    ground->health.value = ground->health.max_value = 500;
    air->health.value = air->health.max_value = 500;
    building->health.value = building->health.max_value = 500;
    rooted_ancient->health.value = rooted_ancient->health.max_value = 500;
    uprooted_ancient->health.value = uprooted_ancient->health.max_value = 500;
    G_AddDestructable(tree);
    tree->svflags &= ~SVF_MONSTER; tree->targtype = TARG_TREE;
    tree->health.value = tree->health.max_value = 500;
    level.time = 0;
    T_ASSERT(S_CastPointTargetSpell(caster, MAKEFOURCC('A','O','e','q'), &point));
    FILTER_EDICTS(ent, ent->think == earthquake_think && ent->owner == caster) { thinker = ent; break; }
    T_NOT_NULL(thinker);
    T_FEQ(building->health.value, 500.0f, 0.001f);
    T_FEQ(tree->health.value, 500.0f, 0.001f);
    T_EQ(G_UnitStatusLevel(ground, MAKEFOURCC('B','O','e','q')), 0);

    level.time = 1999; earthquake_think(thinker);
    T_FEQ(building->health.value, 500.0f, 0.001f);
    level.time = 2000; earthquake_think(thinker);
    T_FEQ(building->health.value, 490.0f, 0.001f);
    T_FEQ(rooted_ancient->health.value, 490.0f, 0.001f);
    T_FEQ(uprooted_ancient->health.value, 500.0f, 0.001f);
    T_EQ(G_UnitStatusLevel(uprooted_ancient, MAKEFOURCC('B','O','e','q')), 1);
    T_FEQ(tree->health.value, 490.0f, 0.001f);
    T_EQ(G_UnitStatusLevel(ground, MAKEFOURCC('B','O','e','q')), 1);
    T_EQ(G_UnitStatusLevel(air, MAKEFOURCC('B','O','e','q')), 0);
    T_FEQ(S_EarthquakeMoveReduction(ground), 0.75f, 0.001f);
    game.constants.minUnitSpeed = 25.0f; /* under the stock 150 Earthquake's own floor shows: t_unit_speed_clamp.c */
    T_FEQ(unit_movedistance(ground), 10.0f * 140.0f / (float)FRAMETIME, 0.001f);

    S_SpellCancelChannel(caster);
    earthquake_think(thinker);
    T_ASSERT(!thinker->inuse);
    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
}

TEST(wc3_spell, earthquake_emits_provisional_random_terrain_pulses_after_effect_delay) {
    const char slk[] =
        "ID;PWXL;N;EBB;Y2;X12\n"
        "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"targs\"\n"
        "C;Y1;X4;K\"Dur1\"\nC;Y1;X5;K\"HeroDur1\"\n"
        "C;Y1;X6;K\"DataA1\"\nC;Y1;X7;K\"DataB1\"\n"
        "C;Y1;X8;K\"DataC1\"\nC;Y1;X9;K\"Area1\"\nC;Y1;X10;K\"levels\"\n"
        "C;Y2;X1;K\"AOeq\"\nC;Y2;X2;K\"AOeq\"\n"
        "C;Y2;X3;K\"ground,structure\"\nC;Y2;X4;K\"4\"\nC;Y2;X5;K\"4\"\n"
        "C;Y2;X6;K\"0.5\"\nC;Y2;X7;K\"0\"\nC;Y2;X8;K\"0.75\"\n"
        "C;Y2;X9;K\"250\"\nC;Y2;X10;K\"1\"\nE\n";
    UnitAbilities_t abilities = { .abilList = "AOeq" };
    slkTestData_t *rows = parse_slk_string(slk), *old = G_SetSLKRows("AbilityData", rows);
    void (*old_write)(pfWriteType_t, void const *) = gi.Write;
    void (*old_multicast)(vec3_t const *, multicast_t) = gi.multicast;
    uint32_t first_deformation_id;
    edict_t *caster = make_hero(MAKEFOURCC('O','f','a','r'), 500, 500, 0, 0), *thinker = NULL;
    vec2_t point = { 500, 700 };

    caster->data.UnitAbilities = &abilities; caster->s.player = 0;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    terrain_deform_capture_count = terrain_deform_capture_float_count = 0;
    gi.Write = terrain_deform_capture_write; gi.multicast = terrain_deform_capture_multicast;
    level.time = 0;
    T_ASSERT(S_CastPointTargetSpell(caster, MAKEFOURCC('A','O','e','q'), &point));
    FILTER_EDICTS(ent, ent->think == earthquake_think && ent->owner == caster) { thinker = ent; break; }
    T_NOT_NULL(thinker);
    T_EQ(terrain_deform_capture_count, 0);
    level.time = 499; earthquake_think(thinker);
    T_EQ(terrain_deform_capture_count, 0);
    level.time = 500; earthquake_think(thinker);
    T_EQ(terrain_deform_capture_count, 16);
    T_EQ(terrain_deform_capture_types[0], PF_BYTE);
    T_EQ(terrain_deform_capture_types[1], PF_BYTE);
    T_EQ(terrain_deform_capture_types[2], PF_LONG);
    T_EQ(terrain_deform_capture_types[3], PF_BYTE);
    T_EQ(terrain_deform_capture_values[0], svc_temp_entity);
    T_EQ(terrain_deform_capture_values[1], TE_TERRAIN_DEFORM);
    T_ASSERT(terrain_deform_capture_values[2] > 0);
    first_deformation_id = (uint32_t)terrain_deform_capture_values[2];
    T_EQ(terrain_deform_capture_values[3], TERRAIN_DEFORM_RANDOM);
    T_EQ(terrain_deform_capture_float_count, 8);
    T_FEQ(terrain_deform_capture_floats[0], 500, 0.001f);
    T_FEQ(terrain_deform_capture_floats[1], 700, 0.001f);
    T_FEQ(terrain_deform_capture_floats[2], 250, 0.001f);
    T_FEQ(terrain_deform_capture_floats[3], -48, 0.001f);
    T_FEQ(terrain_deform_capture_floats[4], 48, 0.001f);
    T_EQ(terrain_deform_capture_types[12], PF_LONG);
    T_EQ(terrain_deform_capture_types[15], PF_BYTE);
    T_EQ(terrain_deform_capture_values[12], 1000);
    T_EQ(terrain_deform_capture_values[14], 200);
    /* Only who sees the middle gets it, as in 1.29.2 the ground in the fog stands still (#2206). */
    T_EQ(terrain_deform_capture_to, MULTICAST_PVS);
    T_FEQ(terrain_deform_capture_origin.x, 500, 0.001f);
    T_FEQ(terrain_deform_capture_origin.y, 700, 0.001f);
    level.time = 1500; earthquake_think(thinker);
    T_EQ(terrain_deform_capture_count, 32);
    T_EQ(terrain_deform_capture_float_count, 16);
    T_EQ(terrain_deform_capture_values[17], TE_TERRAIN_DEFORM);
    T_ASSERT(terrain_deform_capture_values[18] > 0);
    T_ASSERT((uint32_t)terrain_deform_capture_values[18] != first_deformation_id);
    S_SpellCancelChannel(caster); earthquake_think(thinker);
    T_ASSERT(!thinker->inuse);
    gi.Write = old_write; gi.multicast = old_multicast;
    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
}

TEST(wc3_spell, earthquake_respects_authored_relationship_and_destructable_tokens) {
    const char slk[] =
        "ID;PWXL;N;EBB;Y2;X14\n"
        "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"targs\"\n"
        "C;Y1;X4;K\"Cost1\"\nC;Y1;X5;K\"Cool1\"\nC;Y1;X6;K\"Rng1\"\n"
        "C;Y1;X7;K\"Dur1\"\nC;Y1;X8;K\"HeroDur1\"\nC;Y1;X9;K\"DataA1\"\n"
        "C;Y1;X10;K\"DataB1\"\nC;Y1;X11;K\"DataC1\"\nC;Y1;X12;K\"Area1\"\n"
        "C;Y1;X13;K\"BuffID1\"\nC;Y1;X14;K\"levels\"\n"
        "C;Y2;X1;K\"AOeq\"\nC;Y2;X2;K\"AOeq\"\nC;Y2;X3;K\"ground,structure,friend,tree\"\n"
        "C;Y2;X4;K\"0\"\nC;Y2;X5;K\"0\"\nC;Y2;X6;K\"1000\"\n"
        "C;Y2;X7;K\"5\"\nC;Y2;X8;K\"5\"\nC;Y2;X9;K\"0\"\n"
        "C;Y2;X10;K\"10\"\nC;Y2;X11;K\"0.75\"\nC;Y2;X12;K\"300\"\n"
        "C;Y2;X13;K\"BOeq\"\nC;Y2;X14;K\"1\"\nE\n";
    UnitAbilities_t abilities = { .abilList = "AOeq" };
    slkTestData_t *rows = parse_slk_string(slk), *old = G_SetSLKRows("AbilityData", rows);
    edict_t *caster = make_hero(MAKEFOURCC('O','f','a','r'), 500, 500, 500, 500);
    edict_t *friend_ground = alloc_test_unit(MAKEFOURCC('o','g','r','u'), 50, 0);
    edict_t *friend_building = alloc_test_unit(MAKEFOURCC('o','b','u','r'), 60, 0);
    edict_t *enemy_ground = alloc_test_unit(MAKEFOURCC('o','g','r','u'), 70, 0);
    edict_t *enemy_building = alloc_test_unit(MAKEFOURCC('o','b','u','r'), 80, 0);
    edict_t *tree = alloc_test_unit(MAKEFOURCC('L','T','l','t'), 90, 0);
    edict_t *debris = alloc_test_unit(MAKEFOURCC('B','0','0','0'), 100, 0);
    edict_t *thinker = NULL;
    vec2_t point = { 0, 0 };

    caster->data.UnitAbilities = &abilities; caster->s.player = 0;
    friend_ground->s.player = friend_building->s.player = 0;
    enemy_ground->s.player = enemy_building->s.player = 1;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    friend_ground->targtype = enemy_ground->targtype = TARG_GROUND;
    friend_building->targtype = enemy_building->targtype = TARG_STRUCTURE;
    friend_building->s.flags |= EF_BUILDING; enemy_building->s.flags |= EF_BUILDING;
    friend_ground->svflags |= SVF_MONSTER; friend_building->svflags |= SVF_MONSTER;
    enemy_ground->svflags |= SVF_MONSTER; enemy_building->svflags |= SVF_MONSTER;
    friend_ground->health.value = friend_ground->health.max_value = 500;
    friend_building->health.value = friend_building->health.max_value = 500;
    enemy_ground->health.value = enemy_ground->health.max_value = 500;
    enemy_building->health.value = enemy_building->health.max_value = 500;
    G_AddDestructable(tree);
    tree->svflags &= ~SVF_MONSTER; tree->targtype = TARG_TREE;
    G_AddDestructable(debris);
    debris->svflags &= ~SVF_MONSTER; debris->targtype = TARG_DEBRIS;
    tree->health.value = tree->health.max_value = 500;
    debris->health.value = debris->health.max_value = 500;

    level.time = 0;
    T_ASSERT(S_CastPointTargetSpell(caster, MAKEFOURCC('A','O','e','q'), &point));
    FILTER_EDICTS(ent, ent->think == earthquake_think && ent->owner == caster) { thinker = ent; break; }
    T_NOT_NULL(thinker);
    earthquake_think(thinker);

    T_EQ(G_UnitStatusLevel(friend_ground, MAKEFOURCC('B','O','e','q')), 1);
    T_FEQ(friend_building->health.value, 490.0f, 0.001f);
    T_EQ(G_UnitStatusLevel(enemy_ground, MAKEFOURCC('B','O','e','q')), 0);
    T_FEQ(enemy_building->health.value, 500.0f, 0.001f);
    T_FEQ(tree->health.value, 490.0f, 0.001f);
    T_FEQ(debris->health.value, 500.0f, 0.001f);

    S_SpellCancelChannel(caster); earthquake_think(thinker);
    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
}

TEST(wc3_spell, earthquake_uses_shared_mechanical_target_filter) {
    const char slk[] =
        "ID;PWXL;N;EBB;Y2;X14\n"
        "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"targs\"\n"
        "C;Y1;X4;K\"Cost1\"\nC;Y1;X5;K\"Cool1\"\nC;Y1;X6;K\"Rng1\"\n"
        "C;Y1;X7;K\"Dur1\"\nC;Y1;X8;K\"HeroDur1\"\nC;Y1;X9;K\"DataA1\"\n"
        "C;Y1;X10;K\"DataB1\"\nC;Y1;X11;K\"DataC1\"\nC;Y1;X12;K\"Area1\"\n"
        "C;Y1;X13;K\"BuffID1\"\nC;Y1;X14;K\"levels\"\n"
        "C;Y2;X1;K\"AOeq\"\nC;Y2;X2;K\"AOeq\"\nC;Y2;X3;K\"ground,structure,friend,mechanical\"\n"
        "C;Y2;X4;K\"0\"\nC;Y2;X5;K\"0\"\nC;Y2;X6;K\"1000\"\n"
        "C;Y2;X7;K\"5\"\nC;Y2;X8;K\"5\"\nC;Y2;X9;K\"0\"\n"
        "C;Y2;X10;K\"10\"\nC;Y2;X11;K\"0.75\"\nC;Y2;X12;K\"300\"\n"
        "C;Y2;X13;K\"BOeq\"\nC;Y2;X14;K\"1\"\nE\n";
    UnitAbilities_t abilities = { .abilList = "AOeq" };
    slkTestData_t *rows = parse_slk_string(slk), *old = G_SetSLKRows("AbilityData", rows);
    edict_t *caster = make_hero(MAKEFOURCC('O','f','a','r'), 500, 500, 500, 500);
    edict_t *mechanical = alloc_test_unit(MAKEFOURCC('o','b','u','r'), 60, 0);
    edict_t *organic = alloc_test_unit(MAKEFOURCC('h','t','o','w'), 70, 0);
    edict_t *thinker = NULL;
    vec2_t point = { 0, 0 };
    caster->data.UnitAbilities = &abilities; caster->s.player = 0;
    mechanical->s.player = organic->s.player = 0;
    mechanical->targtype = TARG_MECHANICAL; organic->targtype = TARG_ORGANIC;
    mechanical->s.flags |= EF_BUILDING; organic->s.flags |= EF_BUILDING;
    mechanical->svflags |= SVF_MONSTER; organic->svflags |= SVF_MONSTER;
    mechanical->health.value = mechanical->health.max_value = 500;
    organic->health.value = organic->health.max_value = 500;
    level.time = 0;
    T_ASSERT(S_CastPointTargetSpell(caster, MAKEFOURCC('A','O','e','q'), &point));
    FILTER_EDICTS(ent, ent->think == earthquake_think && ent->owner == caster) { thinker = ent; break; }
    T_NOT_NULL(thinker);
    earthquake_think(thinker);
    T_FEQ(mechanical->health.value, 490.0f, 0.001f);
    T_FEQ(organic->health.value, 500.0f, 0.001f);
    S_SpellCancelChannel(caster); earthquake_think(thinker);
    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
}

/* The retail mask names no relationship: Earthquake stays enemy-only, and as an area
 * effect it still slows enemies the caster cannot see. */
TEST(wc3_spell, earthquake_retail_mask_is_enemy_only_and_reaches_invisible_units) {
    const char slk[] =
        "ID;PWXL;N;EBB;Y2;X14\n"
        "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"targs\"\n"
        "C;Y1;X4;K\"Cost1\"\nC;Y1;X5;K\"Cool1\"\nC;Y1;X6;K\"Rng1\"\n"
        "C;Y1;X7;K\"Dur1\"\nC;Y1;X8;K\"HeroDur1\"\nC;Y1;X9;K\"DataA1\"\n"
        "C;Y1;X10;K\"DataB1\"\nC;Y1;X11;K\"DataC1\"\nC;Y1;X12;K\"Area1\"\n"
        "C;Y1;X13;K\"BuffID1\"\nC;Y1;X14;K\"levels\"\n"
        "C;Y2;X1;K\"AOeq\"\nC;Y2;X2;K\"AOeq\"\nC;Y2;X3;K\"ground,structure,debris,tree\"\n"
        "C;Y2;X4;K\"0\"\nC;Y2;X5;K\"0\"\nC;Y2;X6;K\"1000\"\n"
        "C;Y2;X7;K\"5\"\nC;Y2;X8;K\"5\"\nC;Y2;X9;K\"0\"\n"
        "C;Y2;X10;K\"10\"\nC;Y2;X11;K\"0.75\"\nC;Y2;X12;K\"300\"\n"
        "C;Y2;X13;K\"BOeq\"\nC;Y2;X14;K\"1\"\nE\n";
    UnitAbilities_t abilities = { .abilList = "AOeq" };
    slkTestData_t *rows = parse_slk_string(slk), *old = G_SetSLKRows("AbilityData", rows);
    edict_t *caster = make_hero(MAKEFOURCC('O','f','a','r'), 500, 500, 500, 500);
    edict_t *friend_building = alloc_test_unit(MAKEFOURCC('o','b','u','r'), 60, 0);
    edict_t *enemy_building = alloc_test_unit(MAKEFOURCC('o','b','u','r'), 80, 0);
    edict_t *hidden_enemy = alloc_test_unit(MAKEFOURCC('o','g','r','u'), 70, 0);
    edict_t *thinker = NULL;
    vec2_t point = { 0, 0 };

    caster->data.UnitAbilities = &abilities; caster->s.player = 0;
    friend_building->s.player = 0;
    enemy_building->s.player = hidden_enemy->s.player = 1;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    friend_building->targtype = enemy_building->targtype = TARG_STRUCTURE;
    friend_building->s.flags |= EF_BUILDING; enemy_building->s.flags |= EF_BUILDING;
    hidden_enemy->targtype = TARG_GROUND;
    friend_building->svflags |= SVF_MONSTER; enemy_building->svflags |= SVF_MONSTER;
    hidden_enemy->svflags |= SVF_MONSTER;
    friend_building->health.value = friend_building->health.max_value = 500;
    enemy_building->health.value = enemy_building->health.max_value = 500;
    hidden_enemy->health.value = hidden_enemy->health.max_value = 500;
    hidden_enemy->runtime.flags |= UNIT_BALANCE_PERMANENT_INVISIBLE;
    G_InitVisibility(hidden_enemy);
    hidden_enemy->vision->reveal_until = 0;

    level.time = 0;
    T_ASSERT(S_UnitIsInvisibleToPlayer(hidden_enemy, 0));
    T_ASSERT(S_CastPointTargetSpell(caster, MAKEFOURCC('A','O','e','q'), &point));
    FILTER_EDICTS(ent, ent->think == earthquake_think && ent->owner == caster) { thinker = ent; break; }
    T_NOT_NULL(thinker);
    earthquake_think(thinker);

    /* The caster's own building is the one target the two builds disagree on. */
#ifdef WC3_EARTHQUAKE_FRIENDLY_FIRE
    T_FEQ(friend_building->health.value, 490.0f, 0.001f);
#else
    T_FEQ(friend_building->health.value, 500.0f, 0.001f);
#endif
    T_FEQ(enemy_building->health.value, 490.0f, 0.001f);
    T_EQ(G_UnitStatusLevel(hidden_enemy, MAKEFOURCC('B','O','e','q')), 1);

    S_SpellCancelChannel(caster); earthquake_think(thinker);
    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
}

#endif
