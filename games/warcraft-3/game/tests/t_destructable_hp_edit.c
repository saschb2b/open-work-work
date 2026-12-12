#ifdef BZ_TESTS
/* DestructableMetaData.slk types bhps (Hit Points) as unreal, and World Editor stores the edit as type 2 (unreal).
 * Castle Fight v1.14b gives its wall trees and gates 20000.0 hit points that way; retail 1.29.2 spawns them with
 * 20000. The game kept the destructable's HP as an integer field and dropped every real edit, so the walls kept the
 * stock tree's 50 hit points. */
#include "test.h"
#include "../g_local.h"

void setup_test_world(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

TEST(wc3_destructable_hp_edit, unreal_hit_points_edit_reaches_the_row) {
    static cstring_t const slk =
        "ID;PWXL;N;E\n"
        "C;Y1;X1;K\"ID\"\nC;Y1;X2;K\"HP\"\nC;Y1;X3;K\"Name\"\n"
        "C;Y2;X1;K\"LTlt\"\nC;Y2;X2;K50\nC;Y2;X3;K\"Tree\"\nE\n";
    uint32_t const base_id = MAKEFOURCC('L','T','l','t'), custom_id = MAKEFOURCC('Z','T','w','2');
    float wall = 20000.0f, stump = 1234.5f;
    unitModification_t original_mod = { .modID = MAKEFOURCC('b','h','p','s'), .type = mod_unreal, .data = &stump };
    unitModification_t custom_mod = { .modID = MAKEFOURCC('b','h','p','s'), .type = mod_unreal, .data = &wall };
    unitData_t original = { .originalUnitID = base_id, .numbeOfModifications = 1, .modifications = &original_mod };
    unitData_t custom = {
        .originalUnitID = base_id, .newUnitID = custom_id, .numbeOfModifications = 1, .modifications = &custom_mod
    };
    mapInfo_t mapinfo = {
        .num_originalDestructables = 1, .originalDestructables = &original,
        .num_userCreatedDestructables = 1, .userCreatedDestructables = &custom
    };
    mapInfo_t const *saved_mapinfo;
    slkTestData_t *rows, *saved_rows;

    setup_test_world();
    saved_mapinfo = level.mapinfo;
    level.mapinfo = &mapinfo;
    rows = parse_slk_string(slk);
    saved_rows = G_SetSLKRows("DestructableData", rows);
    G_SetMapUnitOverrides(&mapinfo);

    T_FEQ(G_DestructableData(custom_id)->maxHealth, 20000.0f, 0.001f);
    T_FEQ(G_DestructableData(base_id)->maxHealth, 1234.5f, 0.001f);

    G_SetMapUnitOverrides(NULL);
    G_SetSLKRows("DestructableData", saved_rows);
    free_slk_rows(rows);
    level.mapinfo = saved_mapinfo;
}
#endif
