#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"
#include "games/warcraft-3/common/w3_placing.h"

static void doodad_height_yield(void) {}

TEST(wc3_doodad_placement_height, ordinary_unfixed_doodads_follow_the_loaded_terrain) {
    cstring_t const data =
        "ID;PWXL;N;E\n"
        "C;Y1;X1;K\"ID\"\n"
        "C;Y1;X2;K\"file\"\n"
        "C;Y1;X3;K\"floats\"\n"
        "C;Y1;X4;K\"walkable\"\n"
        "C;Y2;X1;K\"D000\"\n"
        "C;Y2;X2;K\"Doodads\\Dungeon\\Props\\Forcewall\\Forcewall.mdl\"\n"
        "C;Y3;X1;K\"LOwb\"\n"
        "C;Y3;X2;K\"Doodads\\LordaeronSummer\\Props\\WheelBarrel\\WheelBarrel.mdl\"\n"
        "C;Y4;X1;K\"D001\"\n"
        "C;Y4;X2;K\"Float.mdl\"\n"
        "C;Y4;X3;K1\n"
        "C;Y5;X1;K\"D002\"\n"
        "C;Y5;X2;K\"Bridge.mdl\"\n"
        "C;Y5;X4;K1\n"
        "E\n";
    war3mapVertex_t const row[] = {
        { .accurate_height = 0x2000, .level = 2 },
        { .accurate_height = 0x2000 + 128 * 4, .level = 2 },
        { .accurate_height = 0x2000 - 192 * 4, .level = 2, .water = 1, .waterlevel = 0x2000 + 96 * 4 },
    };
    war3mapVertex_t vertices[6];
    memcpy(vertices, row, sizeof(row));
    memcpy(vertices + 3, row, sizeof(row));
    war3map_t terrain = { .width = 3, .height = 2, .center = { -128, 0 }, .vertices = vertices };
    struct {
        uint32_t id;
        vec3_t placed;
        uint8_t flags;
        float spawn_z;
    } const cases[] = {
        { MAKEFOURCC('D','0','0','0'), { -128, 16, -128 }, W3_PLACE_FLAGS, 0 },
        { MAKEFOURCC('D','0','0','0'), { 0, 16, 0 }, W3_PLACE_FLAGS, 128 },
        { MAKEFOURCC('D','0','0','0'), { 128, 16, -128 }, W3_PLACE_FLAGS, -192 },
        { MAKEFOURCC('L','O','w','b'), { 0, 32, 160 }, W3_PLACE_FLAGS, 128 },
        { MAKEFOURCC('D','0','0','0'), { 128, 32, -128 }, W3_PLACE_FLAGS | W3_PLACE_FIXED_Z, -128 },
        { MAKEFOURCC('D','0','0','1'), { 128, 64, 54 }, W3_PLACE_FLAGS, 54 },
        { MAKEFOURCC('D','0','0','2'), { 128, 96, 78 }, W3_PLACE_FLAGS | W3_PLACE_FIXED_Z, 78 },
        { MAKEFOURCC('t','s','t','0'), { -128, 32, 37 }, W3_PLACE_FLAGS, 37 },
    };
    doodad_t placement[sizeof(cases) / sizeof(cases[0])] = { 0 };
    uint32_t const count = sizeof(cases) / sizeof(cases[0]);
    setup_test_world();
    reset_entities();
    war3map_t *saved_map = world.map;
    doodad_t *saved_doodads = world.doodads;
    mapInfo_t const saved_info = world.info;
    slkTestData_t *rows = parse_slk_string(data);
    slkTestData_t *saved_rows = G_SetSLKRows("Doodads", rows);
    FOR_LOOP(i, count) {
        placement[i].doodID = cases[i].id;
        placement[i].position = cases[i].placed;
        placement[i].flags = cases[i].flags;
        placement[i].scale = MAKE(vec3_t, 1, 1, 1);
        placement[i].player = 15;
        placement[i].next = i + 1 < count ? &placement[i + 1] : NULL;
    }
    world.map = &terrain;
    world.doodads = placement;
    world.info = (mapInfo_t){ 0 };
    G_SpawnEntities("Maps/TestDoodadHeight.w3x", doodad_height_yield);

    FOR_LOOP(i, count) {
        edict_t const *found = NULL;
        FOR_LOOP(n, globals.num_edicts) {
            edict_t const *ent = &g_edicts[n];
            if (ent->inuse && ent->class_id == cases[i].id &&
                ent->s.origin.x == cases[i].placed.x && ent->s.origin.y == cases[i].placed.y) {
                found = ent;
                break;
            }
        }
        T_NOT_NULL(found);
        if (found) T_FEQ(found->s.origin.z, cases[i].spawn_z, 0.0f);
        T_FEQ(placement[i].position.z, cases[i].placed.z, 0.0f);
    }

    reset_entities();
    world.info = saved_info;
    world.doodads = saved_doodads;
    world.map = saved_map;
    G_SetSLKRows("Doodads", saved_rows);
    free_slk_rows(rows);
}
#endif
