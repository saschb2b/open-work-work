#ifdef BZ_TESTS
#include "t_utils.h"

static char const rpc_abilities[] =
    "C;Y1;X1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"checkDep\"\nC;X4;K\"levels\"\n"
    "C;Y2;X1;K\"Asth\"\nC;X2;K\"Asth\"\nC;X3;K1\nC;X4;K1\n"
    "C;Y3;X1;K\"Agyb\"\nC;X2;K\"Agyb\"\nC;X3;K1\nC;X4;K1\n"
    "C;Y4;X1;K\"Aflk\"\nC;X2;K\"Aflk\"\nC;X3;K1\nC;X4;K1\n"
    "C;Y5;X1;K\"Afsh\"\nC;X2;K\"Afsh\"\nC;X3;K1\nC;X4;K1\n"
    "C;Y6;X1;K\"Adts\"\nC;X2;K\"Adts\"\nC;X3;K1\nC;X4;K1\n"
    "C;Y7;X1;K\"AHta\"\nC;X2;K\"AIta\"\nC;X3;K1\nC;X4;K1\n"
    "C;Y8;X1;K\"Aclf\"\nC;X2;K\"Aclf\"\nC;X3;K1\nC;X4;K1\n"
    "C;Y9;X1;K\"Acmg\"\nC;X2;K\"Acmg\"\nC;X3;K1\nC;X4;K1\n"
    "C;Y10;X1;K\"Afla\"\nC;X2;K\"Afla\"\nC;X3;K1\nC;X4;K1\nE\n";

static char const rpc_upgrades[] =
    "C;Y1;X1;K\"upgradeid\"\nC;X2;K\"maxlevel\"\n"
    "C;Y2;X1;K\"Rhhb\"\nC;X2;K1\nC;Y3;X1;K\"Rhgb\"\nC;X2;K1\n"
    "C;Y4;X1;K\"Rhfc\"\nC;X2;K1\nC;Y5;X1;K\"Rhfs\"\nC;X2;K1\n"
    "C;Y6;X1;K\"Rhse\"\nC;X2;K1\nC;Y7;X1;K\"Rhcd\"\nC;X2;K1\n"
    "C;Y8;X1;K\"Rhss\"\nC;X2;K1\nC;Y9;X1;K\"Rhfl\"\nC;X2;K1\nE\n";

static char const rpc_config[] =
    "[Asth]\nArt=PASBTNStormHammer.blp\nButtonpos=0,2\nRequires=Rhhb\n[Rhhb]\nName=Storm Hammers\n"
    "[Agyb]\nArt=PASBTNHumanArtilleryUpOne.blp\nButtonpos=1,2\nRequires=Rhgb\n[Rhgb]\nName=Flying Machine Bombs\n"
    "[Aflk]\nArt=PASBTNFlakCannons.blp\nButtonpos=2,2\nRequires=Rhfc\n[Rhfc]\nName=Flak Cannons\n"
    "[Afsh]\nArt=PASBTNFragmentationBombs.blp\nButtonpos=1,2\nRequires=Rhfs\n[Rhfs]\nName=Fragmentation Shards\n"
    "[Adts]\nArt=PASBTNMagicalSentry.blp\nButtonpos=2,1\nRequires=Rhse\n[Rhse]\nName=Magic Sentry\n"
    "[AHta]\nArt=BTNReveal.blp\nButtonpos=0,2\nRequires=Rhse\n"
    "[Aclf]\nArt=BTNCloudOfFog.blp\nButtonpos=1,2\nRequires=Rhcd\n[Rhcd]\nName=Cloud\n"
    "[Acmg]\nArt=BTNControlMagic.blp\nButtonpos=1,2\nRequires=Rhss\n[Rhss]\nName=Control Magic\n"
    "[Afla]\nArt=BTNFlare.blp\nButtonpos=0,2\nRequires=Rhfl\n[Rhfl]\nName=Flare\n"
    "[Agyv]\nArt=PASBTNFlyingMachineTrueSight.blp\nButtonpos=0,2\n"
    "[Amls]\nArt=BTNMagicLariet.blp\nButtonpos=0,2\n"
    "[Asps]\nArt=BTNSpellSteal.blp\nButtonpos=0,2\n";

typedef struct {
    cstring_t unit, ability, tech, requirement;
    UnitAbilities_t abilities;
    uint8_t x, y;
    bool passive;
} rpcCase_t;

static rpcCase_t const rpc_cases[] = {
    { "hgry", "Asth", "Rhhb", "Storm Hammers", { .abilList = "Asth" }, 0, 2, true },
    { "hgyr", "Agyb", "Rhgb", "Flying Machine Bombs", { .abilList = "Agyb,Agyv,Aflk" }, 1, 2, true },
    { "hgyr", "Aflk", "Rhfc", "Flak Cannons", { .abilList = "Agyb,Agyv,Aflk" }, 2, 2, true },
    { "hmtm", "Afsh", "Rhfs", "Fragmentation Shards", { .abilList = "Afla,Afsh" }, 1, 2, true },
    { "hatw", "Adts", "Rhse", "Magic Sentry", { .abilList = "AHta,Adts" }, 2, 1, true },
    { "hatw", "AHta", "Rhse", "Magic Sentry", { .abilList = "AHta,Adts" }, 0, 2 },
    { "hdhw", "Aclf", "Rhcd", "Cloud", { .abilList = "Aclf,Amls" }, 1, 2 },
    { "hspt", "Acmg", "Rhss", "Control Magic", { .abilList = "Asps,Acmg" }, 1, 2 },
    { "hmtm", "Afla", "Rhfl", "Flare", { .abilList = "Afla,Afsh" }, 0, 2 },
    { "hgyr", "Agyv", NULL, NULL, { .abilList = "Agyb,Agyv,Aflk" }, 0, 2, true },
    { "hdhw", "Amls", NULL, NULL, { .abilList = "Aclf,Amls" }, 0, 2 },
    { "hspt", "Asps", NULL, NULL, { .abilList = "Asps,Acmg" }, 0, 2 },
};

static void rpc_check_button(edict_t *unit, rpcCase_t const *test, bool locked) {
    gameCommandButton_t buttons[12];
    uint8_t const count = G_GetCommandButtons(unit, buttons, sizeof(buttons) / sizeof(*buttons));
    FOR_LOOP(i, count) if (!strcmp(buttons[i].command, test->ability)) {
        T_EQ(buttons[i].x, test->x);
        T_EQ(buttons[i].y, test->y);
        T_EQ(buttons[i].indicator, test->passive);
        T_EQ(buttons[i].disabled, locked || test->passive);
        T_EQ(buttons[i].indicator_dimmed, locked && test->passive);
        T_EQ(buttons[i].unmet, locked);
        if (locked) T_NOT_NULL(strstr(buttons[i].ubertip, test->requirement));
        return;
    }
    T_ASSERT(false);
}

TEST(wc3_research_passive_card_slots, shows_the_authored_slots_before_and_after_research) {
    cstring_t const tables[] = { "AbilityData", "UpgradeData" };
    slkTestData_t *rows[] = { parse_slk_string(rpc_abilities), parse_slk_string(rpc_upgrades) }, *old[2];
    setup_test_world();
    gameClient_t *owner = G_GetPlayerEntityByNumber(0)->client;
    FOR_LOOP(i, sizeof(tables) / sizeof(*tables)) old[i] = G_SetSLKRows(tables[i], rows[i]);
    T_ASSERT(G_TestPushAbilityConfig(rpc_config));
    FOR_LOOP(i, sizeof(rpc_cases) / sizeof(*rpc_cases)) {
        rpcCase_t const *test = rpc_cases + i;
        edict_t *unit = alloc_test_unit(FS_SLKKey(test->unit), 0, 0);
        unit->s.player = owner->ps.number;
        unit->data.UnitAbilities = &test->abilities;
        if (test->tech) {
            uint32_t const tech = FS_SLKKey(test->tech);
            G_SetPlayerTechResearched(owner, tech, 0);
            rpc_check_button(unit, test, true);
            G_SetPlayerTechResearched(owner, tech, 1);
            rpc_check_button(unit, test, false);
            G_SetPlayerTechResearched(owner, tech, 0);
        } else {
            rpc_check_button(unit, test, false);
        }
    }
    G_TestPopAbilityConfig();
    reset_entities();
    FOR_LOOP(i, sizeof(tables) / sizeof(*tables)) {
        free_slk_rows(G_SetSLKRows(tables[i], old[i]));
        free_slk_rows(old[i]);
    }
}
#endif
