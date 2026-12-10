#ifdef BZ_TESTS
#include "test.h"
#include "../g_local.h"
#include "../g_unitrow.h"

void reset_entities(void);
void setup_test_world(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

#define UT(a, b, c, d) MAKEFOURCC(a, b, c, d)

static char const ut_upgrades[] =
    "ID;PWXL;N;E\nB;X8;Y2;D0\n"
    "C;X1;Y1;K\"upgradeid\"\nC;X2;K\"global\"\nC;X3;K\"maxlevel\"\nC;X4;K\"class\"\n"
    "C;X5;K\"effect1\"\nC;X6;K\"base1\"\nC;X7;K\"effect2\"\nC;X8;K\"base2\"\n"
    "C;X1;Y2;K\"RTbs\"\nC;X2;K0\nC;X3;K3\nC;X4;K\"armor\"\n"
    "C;X5;K\"rhpx\"\nC;X6;K50\nC;X7;K\"\"\nC;X8;K0\nE\n";

/* Footmen Frenzy stores upgrade effect fourccs (rats, rmov, rhpo, rhpr, ratx,
 * rmvx) and upgrade class (melee) as TRIGSTR_NNN references in war3map.w3q,
 * alongside the UpgradeData global flag (glob). */
TEST(wc3_upgrade_w3q_trigstr, resolves_trigstr_effects_class_and_global_flag) {
    float f_ats = 0.15f, f_mov = 0.10f;
    int32_t i_glob = 1;
    unitModification_t mods[] = {
        { UT('g','e','f','2'), mod_string, 0, 0, "TRIGSTR_741" },
        { UT('g','b','a','2'), mod_real,   0, 0, &f_ats },
        { UT('g','e','f','3'), mod_string, 0, 0, "TRIGSTR_2698" },
        { UT('g','b','a','3'), mod_real,   0, 0, &f_mov },
        { UT('g','c','l','s'), mod_string, 0, 0, "TRIGSTR_642" },
        { UT('g','l','o','b'), mod_int,    0, 0, &i_glob },
    };
    unitData_t custom = { UT('R','T','b','s'), UT('R','0','0','4'),
                          sizeof(mods) / sizeof(*mods), mods };
    mapTrigStr_t s_cls = { .id = 642, .text = "melee" };
    mapTrigStr_t s_ats = { .id = 741, .text = "rats", .next = &s_cls };
    mapTrigStr_t s_mov = { .id = 2698, .text = "rmov", .next = &s_ats };
    mapInfo_t info = {
        .strings = &s_mov,
        .num_userCreatedUpgrades = 1,
        .userCreatedUpgrades = &custom,
    };
    slkTestData_t *rows = parse_slk_string(ut_upgrades);
    slkTestData_t *old = G_SetSLKRows("UpgradeData", rows);

    reset_entities();
    setup_test_world();
    /* Leave level.mapinfo->strings unset to verify resolution uses info, as
     * G_LoadMap calls G_SetMapUpgradeOverrides before G_SpawnEntities. */
    ((mapInfo_t *)level.mapinfo)->strings = NULL;

    G_SetMapUpgradeOverrides(&info);
    UpgradeData_t const *row = G_UpgradeData(UT('R','0','0','4'));
    T_NOT_NULL(row);
    T_EQ(row->effect[0], UT('r','h','p','x'));
    T_EQ(row->effect[1], UT('r','a','t','s'));
    T_EQ(row->effect[2], UT('r','m','o','v'));
    T_FEQ(row->effectBase[1], 0.15f, 0.001f);
    T_FEQ(row->effectBase[2], 0.10f, 0.001f);
    T_STREQ(row->upgradeClass, "melee");
    T_ASSERT(row->global);

    G_SetMapUpgradeOverrides(NULL);
    G_SetSLKRows("UpgradeData", old);
    free_slk_rows(rows);
}
#endif
