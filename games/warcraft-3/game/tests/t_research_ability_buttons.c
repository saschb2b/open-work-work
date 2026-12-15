#ifdef BZ_TESTS
#include "t_utils.h"

/* Gate-only upgrades have no rlev effect. The ability profile names them. */
static char const rab_abilities[] =
    "C;Y1;X1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"checkDep\"\nC;X4;K\"levels\"\n"
    "C;Y2;X1;K\"Adef\"\nC;X2;K\"Adef\"\nC;X3;K1\nC;X4;K1\n"
    "C;Y3;X1;K\"Afla\"\nC;X2;K\"Afla\"\nC;X3;K1\nC;X4;K1\n"
    "C;Y4;X1;K\"Aweb\"\nC;X2;K\"Aweb\"\nC;X3;K1\nC;X4;K1\n"
    "C;Y5;X1;K\"Acn2\"\nC;X2;K\"Acan\"\nC;X3;K1\nC;X4;K1\n"
    "C;Y6;X1;K\"Aliq\"\nC;X2;K\"Aliq\"\nC;X3;K1\nC;X4;K1\n"
    "C;Y7;X1;K\"Aap1\"\nC;X2;K\"Aap1\"\nC;X3;K1\nC;X4;K1\nE\n";

static char const rab_upgrades[] =
    "C;Y1;X1;K\"upgradeid\"\nC;X2;K\"maxlevel\"\n"
    "C;Y2;X1;K\"Rhde\"\nC;X2;K1\nC;Y3;X1;K\"Rhfl\"\nC;X2;K1\n"
    "C;Y4;X1;K\"Ruwb\"\nC;X2;K1\nC;Y5;X1;K\"Ruac\"\nC;X2;K1\n"
    "C;Y6;X1;K\"Rolf\"\nC;X2;K1\nC;Y7;X1;K\"Rupc\"\nC;X2;K1\nE\n";

static char const rab_config[] =
    "[Adef]\nArt=BTNDefend.blp\nButtonpos=0,2\nRequires=Rhde\n[Rhde]\nName=Defend\n"
    "[Afla]\nArt=BTNFlare.blp\nButtonpos=0,2\nRequires=Rhfl\n[Rhfl]\nName=Flare\n"
    "[Aweb]\nArt=BTNWebOn.blp\nButtonpos=0,2\nRequires=Ruwb\n[Ruwb]\nName=Web\n"
    "[Acn2]\nArt=BTNCannibalize.blp\nButtonpos=0,2\nRequires=Ruac\n[Ruac]\nName=Cannibalize\n"
    "[Aliq]\nArt=PASBTNLiquidFire.blp\nButtonpos=1,2\nRequires=Rolf\n[Rolf]\nName=Liquid Fire\n"
    "[Aap1]\nArt=PASBTNPlagueCloud.blp\nButtonpos=1,2\nRequires=Rupc\n[Rupc]\nName=Disease Cloud\n";

/* The six recorded command-card slots and the research each profile names. */
typedef struct {
    cstring_t unit, code, tech, name;
    UnitBalance_t balance;
    UnitAbilities_t abilities;
    bool passive;
} rabCase_t;

static rabCase_t const rab_cases[] = {
    { "hfoo", "Adef", "Rhde", "Defend", { .upgrades = "Rhde" }, { .abilList = "Adef" } },
    { "hmtm", "Afla", "Rhfl", "Flare", { .upgrades = "Rhfl" }, { .abilList = "Afla" } },
    { "ucry", "Aweb", "Ruwb", "Web", { .upgrades = "Ruwb" }, { .abilList = "Aweb" } },
    { "uabo", "Acn2", "Ruac", "Cannibalize", { .upgrades = "Rupc" }, { .abilList = "Acn2,Aap1" } },
    { "uabo", "Aap1", "Rupc", "Disease Cloud", { .upgrades = "Rupc" }, { .abilList = "Acn2,Aap1" }, true },
    { "otbr", "Aliq", "Rolf", "Liquid Fire", { .upgrades = "Rotr" }, { .abilList = "Aliq" }, true },
};

/* The in-engine command path still refreshes layout without a connected renderer. */
static void rab_write(pfWriteType_t type, void const *data) { (void)type; (void)data; }
static void rab_unicast(edict_t *ent) { (void)ent; }

/* Read an authored slot after changing the owner's researched upgrade level. */
static void rab_check_button(edict_t *ent, rabCase_t const *test, bool locked) {
    gameCommandButton_t buttons[16];
    uint8_t count = G_GetCommandButtons(ent, buttons, sizeof(buttons) / sizeof(*buttons));
    FOR_LOOP(i, count) {
        gameCommandButton_t const *button = buttons + i;
        if (strcmp(button->command, test->code)) continue;
        T_EQ(button->indicator, test->passive);
        T_EQ(button->disabled, locked || test->passive);
        T_EQ(button->indicator_dimmed, locked && test->passive);
        T_EQ(button->unmet, locked);
        if (locked) T_NOT_NULL(strstr(button->ubertip, test->name));
        return;
    }
    T_ASSERT(false);
}

/* Stock Cannibalize and Liquid Fire are absent from their units' Upgrades Used lists. */
TEST(wc3_research_ability_buttons, profile_research_dims_commands_and_passives_until_complete) {
    static cstring_t const tables[] = { "AbilityData", "UpgradeData" };
    slkTestData_t *rows[] = { parse_slk_string(rab_abilities), parse_slk_string(rab_upgrades) }, *old[2];
    edict_t *clent = G_GetPlayerEntityByNumber(0);
    gameClient_t *client = clent->client;
    void (*old_write)(pfWriteType_t, void const *) = gi.Write;
    void (*old_unicast)(edict_t *) = gi.unicast;

    gi.Write = rab_write;
    gi.unicast = rab_unicast;
    FOR_LOOP(i, sizeof(tables) / sizeof(*tables)) old[i] = G_SetSLKRows(tables[i], rows[i]);
    T_ASSERT(G_TestPushAbilityConfig(rab_config));
    FOR_LOOP(i, sizeof(rab_cases) / sizeof(*rab_cases)) {
        rabCase_t const *test = rab_cases + i;
        uint32_t const tech = FS_SLKKey(test->tech);
        bool const flare = !strcmp(test->code, "Afla");
        edict_t *ent = alloc_test_unit(FS_SLKKey(test->unit), 0, 0);
        ent->s.player = client->ps.number;
        ent->data.UnitBalance = &test->balance;
        ent->data.UnitAbilities = &test->abilities;
        G_SelectEntity(client, ent);
        rab_check_button(ent, test, true);
        if (flare) {
            G_ClientCommand(clent, 2, (cstring_t[]){ "button", "Afla" });
            T_NULL(client->menu.on_location_selected);
        }
        G_SetPlayerTechResearched(client, tech, 1);
        rab_check_button(ent, test, false);
        if (flare) {
            G_ClientCommand(clent, 2, (cstring_t[]){ "button", "Afla" });
            T_NOT_NULL(client->menu.on_location_selected);
            CMD_CancelCommand(clent);
        }
        G_SetPlayerTechResearched(client, tech, 0);
        G_DeselectEntity(client, ent);
    }
    G_TestPopAbilityConfig();
    gi.Write = old_write;
    gi.unicast = old_unicast;
    reset_entities();
    FOR_LOOP(i, sizeof(tables) / sizeof(*tables)) {
        free_slk_rows(G_SetSLKRows(tables[i], old[i]));
        free_slk_rows(old[i]);
        free_slk_rows(rows[i]);
    }
}
#endif
