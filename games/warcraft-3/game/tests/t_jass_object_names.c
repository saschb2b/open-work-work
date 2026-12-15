#ifdef BZ_TESTS
#include "t_utils.h"

/* Model the loaded profile files, including an item whose localized Name differs from its SLK comment. */
TEST(wc3_jass_object_names, reads_display_names_from_the_object_data) {
    static cstring_t const profiles =
        "[ratc]\nName=Lokalisierte Testklauen +12\n"
        "[Rhme]\nName=\"Geschmiedet, Eisen\",Stahl,Mithril\n"
        "[AHbz]\nName=Test Blizzard\n";
    static struct {
        cstring_t id;
        cstring_t name;
    } const cases[] = {
        { "'XXXX'", "Default string" },
        { "0", "Default string" },
        { "'Rhme'", "Geschmiedet, Eisen" },
        { "'ratc'", "Lokalisierte Testklauen +12" },
        { "'hfoo'", "Test Soldat" },
        { "'AHbz'", "Test Blizzard" },
    };

    slkTestData_t *items = parse_slk_string(
        "ID;PWXL;N;E\nB;X2;Y2;D0\n"
        "C;X1;Y1;K\"itemID\"\nC;X2;K\"comment\"\n"
        "C;X1;Y2;K\"ratc\"\nC;X2;K\"English test claws\"\nE\n");
    slkTestData_t *upgrades = parse_slk_string(
        "ID;PWXL;N;E\nB;X2;Y2;D0\n"
        "C;X1;Y1;K\"upgradeid\"\nC;X2;K\"maxlevel\"\n"
        "C;X1;Y2;K\"Rhme\"\nC;X2;K3\nE\n");
    slkTestData_t *units = parse_slk_string(
        "ID;PWXL;N;E\nB;X2;Y2;D0\n"
        "C;X1;Y1;K\"unitID\"\nC;X2;K\"Name\"\n"
        "C;X1;Y2;K\"hfoo\"\nC;X2;K\"Test Soldat\"\nE\n");
    slkTestData_t *old_items = G_SetSLKRows("ItemData", items);
    slkTestData_t *old_upgrades = G_SetSLKRows("UpgradeData", upgrades);
    slkTestData_t *old_units = G_SetProfileRows(units);
    bool const added = G_TestPushAbilityConfig(profiles);
    T_ASSERT(added);

    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        char script[350];
        snprintf(script, sizeof(script),
            "function main takes nothing returns nothing\n"
            "  local string name = GetObjectName(%s)\n"
            "  call BJassAssert(name == \"%s\", \"GetObjectName(%s) returned [\" + name + \"]\")\n"
            "endfunction\n", cases[i].id, cases[i].name, cases[i].id);
        T_ASSERT(run_test_jass(script));
    }

    if (added) G_TestPopAbilityConfig();
    G_SetProfileRows(old_units);
    G_SetSLKRows("UpgradeData", old_upgrades);
    G_SetSLKRows("ItemData", old_items);
    free_slk_rows(units);
    free_slk_rows(upgrades);
    free_slk_rows(items);
}
#endif
