#ifdef BZ_TESTS

#include "t_utils.h"

#define AUTOCAST_ENABLE_HINT "|cffc3dbffMit Rechtsklick automatisches Zaubern aktivieren.|r"
#define AUTOCAST_DISABLE_HINT "|cffc3dbffMit Rechtsklick automatisches Zaubern deaktivieren.|r"

static char const autocast_hint_profiles[] =
    "[Ahea]\nArt=BTNHeal.blp\nTip=Heilen\nUbertip=Heilt eine verwundete Einheit.\n"
    "Untip=\"" AUTOCAST_ENABLE_HINT "\"\nUnubertip=\"" AUTOCAST_DISABLE_HINT "\"\n"
    "[Arep]\n"
    "Untip=\"" AUTOCAST_ENABLE_HINT "\"\nUnubertip=\"" AUTOCAST_DISABLE_HINT "\"\n"
    "[Ahrp]\nArt=BTNRepair.blp\nTip=Reparieren\nUbertip=Repariert ein beschädigtes Gebäude.\n";

static char const autocast_hint_abilities[] =
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\nC;Y1;X4;K\"Cost1\"\n"
    "C;Y2;X1;K\"Ahea\"\nC;Y2;X2;K\"Ahea\"\nC;Y2;X3;K\"1\"\nC;Y2;X4;K\"5\"\n"
    "C;Y3;X1;K\"Arep\"\nC;Y3;X2;K\"Arep\"\nC;Y3;X3;K\"1\"\n"
    "C;Y4;X1;K\"Ahrp\"\nC;Y4;X2;K\"Arep\"\nC;Y4;X3;K\"1\"\nE\n";

typedef struct {
    uint32_t unit;
    cstring_t code, title, description;
    float mana;
    bool starts_on;
} autocastHintCase_t;

static void autocast_hint_check(autocastHintCase_t const *test) {
    UnitAbilities_t const abilities = { .abilList = test->code };
    edict_t *unit = alloc_test_unit(test->unit, 0, 0);
    uint32_t const code = FS_SLKKey(test->code);
    char base[512] = "";
    unit->data.UnitAbilities = &abilities;
    unit->mana.value = 100;

    FOR_LOOP(i, 3) {
        bool const on = i == 1 ? !test->starts_on : test->starts_on;
        cstring_t const hint = on ? AUTOCAST_DISABLE_HINT : AUTOCAST_ENABLE_HINT;
        cstring_t const opposite = on ? AUTOCAST_ENABLE_HINT : AUTOCAST_DISABLE_HINT;
        gameCommandButton_t button;
        char tooltip[512];

        T_ASSERT(G_SetUnitAutocast(unit, code, on));
        T_ASSERT(G_BuildCommandButton(unit, test->code, false, 0, &button));
        T_EQ(button.alternate_active, on);
        T_STREQ(button.tooltip, test->title);
        T_FEQ(button.manacost, test->mana, 0.001f);
        UI_FormatCommandTooltip(&button, tooltip, sizeof(tooltip));
        T_NOT_NULL(strstr(tooltip, test->description));
        T_NULL(strstr(tooltip, opposite));
        char *line = strstr(tooltip, hint);
        T_NOT_NULL(line);
        if (line) *line = '\0';
        if (!i) snprintf(base, sizeof(base), "%s", tooltip);
        T_STREQ(tooltip, base);
    }
    unit->data.UnitAbilities = NULL;
}

TEST(wc3_autocast_tooltip, heal_and_repair_follow_the_authored_toggle_hints) {
    static autocastHintCase_t const cases[] = {
        { MAKEFOURCC('h','m','p','r'), "Ahea", "Heilen", "Heilt eine verwundete Einheit.", 5.0f, true },
        { MAKEFOURCC('h','p','e','a'), "Arep", "Repair", "Repairs a damaged structure.", 0.0f, false },
        { MAKEFOURCC('h','p','e','a'), "Ahrp", "Reparieren", "Repariert ein beschädigtes Gebäude.", 0.0f, false },
    };
    slkTestData_t *rows = parse_slk_string(autocast_hint_abilities);
    slkTestData_t *saved = G_SetSLKRows("AbilityData", rows);

    T_ASSERT(G_TestPushAbilityConfig(autocast_hint_profiles));
    FOR_LOOP(i, sizeof(cases) / sizeof(*cases)) autocast_hint_check(&cases[i]);
    G_TestPopAbilityConfig();
    G_SetSLKRows("AbilityData", saved);
    free_slk_rows(rows);
}

#endif
