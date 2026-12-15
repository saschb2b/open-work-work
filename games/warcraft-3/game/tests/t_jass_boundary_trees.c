#ifdef BZ_TESTS
#include "t_utils.h"

TEST(wc3_jass_boundary_trees, enum_skips_boundary_but_keeps_dead_and_dynamic_objects) {
    setup_test_world();
    for (int i = 0; i < 4; i++) {
        edict_t *ent = G_Spawn();
        doodad_t placement = { .flags = i == 0 ? 3 : 2, .treeLife = i == 1 ? 0 : 100, .unitID = i };
        ent->class_id = MAKEFOURCC('L', 'T', 'l', 't');
        ent->s.origin.x = i * 64.0f;
        ent->health.max_value = ent->health.value = 100.0f;
        G_AddDestructable(ent);
        if (i < 3) G_InitializeDestructablePlacement(ent, &placement);
    }
    T_ASSERT(run_test_jass(
        "globals\n"
        "  integer visits = 0\n"
        "endglobals\n"
        "function Visit takes nothing returns nothing\n"
        "  call BJassAssert(GetDestructableX(GetEnumDestructable()) != 0., \"boundary tree visited\")\n"
        "  set visits = visits + 1\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  call EnumDestructablesInRect(Rect(-32., -32., 224., 32.), null, function Visit)\n"
        "  call BJassAssert(visits == 3, \"expected live, dead and dynamic destructables\")\n"
        "endfunction\n"));
}
#endif
