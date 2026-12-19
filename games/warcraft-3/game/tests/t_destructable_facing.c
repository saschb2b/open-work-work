#ifdef BZ_TESTS
#include "t_utils.h"

/* 1.29.2 ignores the facing CreateDestructable gives a type whose DestructableData fixedRot is not -1: the gates LTg3
 * and LTg4 and the Dalaran building XTbd, all created at 270 degrees, stood at their own 0 and 180 degrees
 * (tools/parity/probes/input-shadow-trees.j). Ours turned a gate across its own pathing texture and shadow. */
TEST(wc3_destructable_facing, a_fixed_rotation_replaces_the_scripts_facing) {
    static struct { uint32_t id; float script, want; } const made[] = {
        { MAKEFOURCC('L','T','g','3'), 270, 0 },
        { MAKEFOURCC('L','T','g','4'), 270, 180 },
        { MAKEFOURCC('L','T','b','r'), 270, 270 }, /* -1: any direction */
        { MAKEFOURCC('L','T','b','r'), 45, 45 },
        { MAKEFOURCC('B','0','0','0'), 45, 45 }, /* a row without the column */
    };
    slkTestData_t *rows = parse_slk_string(
        "ID;PWXL;N;E\n"
        "C;Y1;X1;K\"ID\"\nC;Y1;X2;K\"file\"\nC;Y1;X3;K\"targType\"\nC;Y1;X4;K\"HP\"\nC;Y1;X5;K\"fixedRot\"\n"
        "C;Y2;X1;K\"LTg3\"\nC;Y2;X2;K\"Doodads\\Test\\Test\"\nC;Y2;X3;K\"debris\"\nC;Y2;X4;K100\nC;Y2;X5;K0\n"
        "C;Y3;X1;K\"LTg4\"\nC;Y3;X2;K\"Doodads\\Test\\Test\"\nC;Y3;X3;K\"debris\"\nC;Y3;X4;K100\nC;Y3;X5;K180\n"
        "C;Y4;X1;K\"LTbr\"\nC;Y4;X2;K\"Doodads\\Test\\Test\"\nC;Y4;X3;K\"debris\"\nC;Y4;X4;K100\nC;Y4;X5;K-1\n"
        "C;Y5;X1;K\"B000\"\nC;Y5;X2;K\"Doodads\\Test\\Test\"\nC;Y5;X3;K\"debris\"\nC;Y5;X4;K100\n"
        "E\n");
    reset_entities();
    setup_test_world();
    slkTestData_t *saved = G_SetSLKRows("DestructableData", rows);
    FOR_LOOP(i, sizeof(made) / sizeof(made[0])) {
        float const face = DEG2RAD(made[i].script);
        edict_t const *live = G_CreateDestructable(made[i].id, 256.0f * i, 0, 0, face, 1, 0);
        edict_t const *dead = G_CreateDeadDestructable(made[i].id, 256.0f * i, 512, 0, face, 1, 0);
        T_FEQ(live->facing, DEG2RAD(made[i].want), 0.001f);
        T_FEQ(dead->facing, DEG2RAD(made[i].want), 0.001f);
    }
    reset_entities();
    G_SetSLKRows("DestructableData", saved);
    free_slk_rows(rows);
    setup_test_world();
}
#endif
