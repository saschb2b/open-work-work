#ifdef BZ_TESTS
/* The Frozen Throne's DestructableData.slk has colorR/colorG/colorB, World Editor's "Art - Tinting Color", and a map
 * edits them as bvcr/bvcg/bvcb. Retail 1.29.2 draws the destructable in that tint: Castle Fight v1.14b's lane walls
 * (B00L, from ZTw2) are red (100, 20, 20). The game read the columns and never used them, and the edits had no
 * field. Reign of Chaos's table has no such columns, so its destructables stay untinted. */
#include "test.h"
#include "../g_local.h"

void setup_test_world(void);
void reset_entities(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

static edict_t *tint_spawn(uint32_t id) {
    edict_t *ent = G_Spawn();
    ent->class_id = id;
    SP_CallSpawn(ent);
    return ent;
}

static bool tint_is(edict_t const *ent, uint8_t r, uint8_t g, uint8_t b) {
    return G_UnitHasFlag(ent, UNIT_FLAG_VERTEX_COLOR_SET) && ent->vertex_color.r == r && ent->vertex_color.g == g &&
           ent->vertex_color.b == b && ent->vertex_color.a == 255;
}

TEST(wc3_destructable_tint, authored_and_map_tint_reach_the_spawned_destructable) {
    static cstring_t const tft =
        "ID;PWXL;N;E\n"
        "C;Y1;X1;K\"ID\"\nC;Y1;X2;K\"file\"\nC;Y1;X3;K\"HP\"\n"
        "C;Y1;X4;K\"colorR\"\nC;Y1;X5;K\"colorG\"\nC;Y1;X6;K\"colorB\"\n"
        "C;Y2;X1;K\"LTlt\"\nC;Y2;X2;K\"Tree\"\nC;Y2;X3;K50\nC;Y2;X4;K255\nC;Y2;X5;K255\nC;Y2;X6;K255\n"
        "C;Y3;X1;K\"ZTw2\"\nC;Y3;X2;K\"Wall\"\nC;Y3;X3;K50\nC;Y3;X4;K200\nC;Y3;X5;K180\nC;Y3;X6;K160\nE\n";
    static cstring_t const roc =
        "ID;PWXL;N;E\n"
        "C;Y1;X1;K\"ID\"\nC;Y1;X2;K\"file\"\nC;Y1;X3;K\"HP\"\n"
        "C;Y2;X1;K\"LTlt\"\nC;Y2;X2;K\"Tree\"\nC;Y2;X3;K50\nE\n";
    uint32_t const tree = MAKEFOURCC('L','T','l','t'), wall = MAKEFOURCC('Z','T','w','2');
    uint32_t const lane = MAKEFOURCC('B','0','0','L');
    int32_t red = 100, green = 20, blue = 20;
    unitModification_t mods[] = {
        { .modID = MAKEFOURCC('b','v','c','r'), .type = mod_int, .data = &red },
        { .modID = MAKEFOURCC('b','v','c','g'), .type = mod_int, .data = &green },
        { .modID = MAKEFOURCC('b','v','c','b'), .type = mod_int, .data = &blue },
    };
    unitData_t custom = { .originalUnitID = wall, .newUnitID = lane, .numbeOfModifications = 3, .modifications = mods };
    mapInfo_t mapinfo = { .num_userCreatedDestructables = 1, .userCreatedDestructables = &custom };
    mapInfo_t const *saved_mapinfo;
    slkTestData_t *rows, *saved;

    reset_entities();
    setup_test_world();
    saved_mapinfo = level.mapinfo;
    level.mapinfo = &mapinfo;
    rows = parse_slk_string(tft);
    saved = G_SetSLKRows("DestructableData", rows);
    G_SetMapUnitOverrides(&mapinfo);

    T_ASSERT(!G_UnitHasFlag(tint_spawn(tree), UNIT_FLAG_VERTEX_COLOR_SET));
    T_ASSERT(tint_is(tint_spawn(wall), 200, 180, 160));
    T_ASSERT(tint_is(tint_spawn(lane), 100, 20, 20));

    G_SetMapUnitOverrides(NULL);
    G_SetSLKRows("DestructableData", saved);
    free_slk_rows(rows);
    rows = parse_slk_string(roc);
    saved = G_SetSLKRows("DestructableData", rows);
    T_ASSERT(!G_UnitHasFlag(tint_spawn(tree), UNIT_FLAG_VERTEX_COLOR_SET));

    G_SetSLKRows("DestructableData", saved);
    free_slk_rows(rows);
    level.mapinfo = saved_mapinfo;
}
#endif
