#ifdef BZ_TESTS

/* A unit's "Upgrades To" list (UnitProfile Upgrade=) works on units too in 1.29.2: Legion TD Mega 3.44's Race Picker
 * e000 is a unit, not a building, and its Upgrade=u001,... list of builder units shows as twelve command buttons, and
 * a click turns it into that builder after its 1 s build time. We accepted only building targets, so its command card
 * was empty and nobody could pick a race. */

#include "../g_local.h"
#include "shared/test.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
slkTestData_t *parse_slk_string(char const *slk_text);
void free_slk_rows(slkTestData_t *rows);
void reset_entities(void);
void setup_test_world(void);

enum {
    UTU_PICKER = MAKEFOURCC('e','0','0','0'),
    UTU_BUILDER = MAKEFOURCC('u','0','0','1'),
};

/* Legion TD's rows as its optimized UnitBalance.slk holds them: no isbldg, no costs, a 1 s build time. */
static const char utu_balance_slk[] =
    "ID;PWXL;N;E\nB;X3;Y3;D0\n"
    "C;X1;Y1;K\"unitBalanceID\"\nC;X2;K\"realHP\"\nC;X3;K\"bldtm\"\n"
    "C;X1;Y2;K\"e000\"\nC;X2;K120\nC;X3;K1\n"
    "C;X1;Y3;K\"u001\"\nC;X2;K400\nC;X3;K1\nE\n";
static const char utu_ui_slk[] =
    "ID;PWXL;N;E\nB;X2;Y3;D0\n"
    "C;X1;Y1;K\"unitUIID\"\nC;X2;K\"file\"\n"
    "C;X1;Y2;K\"e000\"\nC;X2;K\"TestUI\\\\Models\\\\ui_panel.mdx\"\n"
    "C;X1;Y3;K\"u001\"\nC;X2;K\"TestUI\\\\Models\\\\ui_panel.mdx\"\nE\n";

TEST(wc3_unit_upgrade_to_unit, a_unit_upgrades_into_a_unit) {
    static UnitProfile_t const profile = { .upgrade = "u001" };
    slkTestData_t *balance = parse_slk_string(utu_balance_slk), *ui = parse_slk_string(utu_ui_slk);
    slkTestData_t *old_balance, *old_ui;
    gameClient_t *client = &game.clients[0];
    edict_t *picker;

    reset_entities();
    setup_test_world();
    old_balance = G_SetSLKRows("UnitBalance", balance);
    old_ui = G_SetSLKRows("UnitUI", ui);
    memset(client->tech, 0, sizeof(client->tech));
    picker = alloc_test_unit(UTU_PICKER, 0, 0);
    picker->data.UnitProfile = &profile;
    picker->s.player = client->ps.number;

    T_ASSERT(!G_UnitIsStructure(picker));
    T_ASSERT(G_ProducerCanUpgrade(picker, UTU_BUILDER));
    T_ASSERT(G_StartBuildingUpgrade(picker, UTU_BUILDER));
    T_ASSERT(G_BuildingUpgradeActive(picker));
    FOR_LOOP(frame, 1000 / FRAMETIME + 2) level.time += FRAMETIME, G_RunBuildingUpgradeFrame(picker);
    T_EQ(picker->class_id, UTU_BUILDER);
    T_ASSERT(!G_BuildingUpgradeActive(picker));

    reset_entities();
    memset(client->tech, 0, sizeof(client->tech));
    G_SetSLKRows("UnitUI", old_ui);
    G_SetSLKRows("UnitBalance", old_balance);
    free_slk_rows(ui);
    free_slk_rows(balance);
}

#endif
