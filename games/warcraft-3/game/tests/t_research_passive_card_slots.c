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
    "C;Y10;X1;K\"Afla\"\nC;X2;K\"Afla\"\nC;X3;K1\nC;X4;K1\n"
    "C;Y11;X1;K\"Asal\"\nC;X2;K\"Asal\"\nC;X3;K1\nC;X4;K1\n"
    "C;Y12;X1;K\"Alam\"\nC;X2;K\"Alam\"\nC;X3;K1\nC;X4;K1\nE\n";

static char const rpc_upgrades[] =
    "C;Y1;X1;K\"upgradeid\"\nC;X2;K\"maxlevel\"\n"
    "C;Y2;X1;K\"Rhhb\"\nC;X2;K1\nC;Y3;X1;K\"Rhgb\"\nC;X2;K1\n"
    "C;Y4;X1;K\"Rhfc\"\nC;X2;K1\nC;Y5;X1;K\"Rhfs\"\nC;X2;K1\n"
    "C;Y6;X1;K\"Rhse\"\nC;X2;K1\nC;Y7;X1;K\"Rhcd\"\nC;X2;K1\n"
    "C;Y8;X1;K\"Rhss\"\nC;X2;K1\nC;Y9;X1;K\"Rhfl\"\nC;X2;K1\n"
    "C;Y10;X1;K\"Ropg\"\nC;X2;K1\nE\n";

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
    "[Asps]\nArt=BTNSpellSteal.blp\nButtonpos=0,2\n"
    "[Asal]\nArt=PASBTNPillage.blp\nButtonpos=1,2\nRequires=Ropg\n[Ropg]\nName=Pillage\n"
    "[Alam]\nArt=BTNSacrifice.blp\nButtonpos=3,2\nRequires=usep\n[usep]\nName=Pit\n";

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
    { "ogru", "Asal", "Ropg", "Pillage", { .abilList = "Asal" }, 1, 2, true }, /* #3368: left out before its research */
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

static cstring_t const rpc_tables[] = { "AbilityData", "UpgradeData" };
static slkTestData_t *rpc_old[2]; /* the fixture's rows of rpc_tables */

static gameClient_t *rpc_begin(void) {
    slkTestData_t *rows[] = { parse_slk_string(rpc_abilities), parse_slk_string(rpc_upgrades) };
    setup_test_world();
    FOR_LOOP(i, 2) rpc_old[i] = G_SetSLKRows(rpc_tables[i], rows[i]);
    T_ASSERT(G_TestPushAbilityConfig(rpc_config));
    return G_GetPlayerEntityByNumber(0)->client;
}

static void rpc_end(void) {
    G_TestPopAbilityConfig();
    reset_entities();
    FOR_LOOP(i, 2) free_slk_rows(G_SetSLKRows(rpc_tables[i], rpc_old[i]));
}

static edict_t *rpc_unit(gameClient_t const *owner, rpcCase_t const *test) {
    edict_t *unit = alloc_test_unit(FS_SLKKey(test->unit), 0, 0);
    unit->s.player = owner->ps.number;
    unit->data.UnitAbilities = &test->abilities;
    return unit;
}

TEST(wc3_research_passive_card_slots, shows_the_authored_slots_before_and_after_research) {
    gameClient_t *owner = rpc_begin();
    FOR_LOOP(i, sizeof(rpc_cases) / sizeof(*rpc_cases)) {
        rpcCase_t const *test = rpc_cases + i;
        edict_t *unit = rpc_unit(owner, test);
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
    rpc_end();
}

/* A passive whose research the map forbids is left out, as an active ability is. Not measured for passives. */
TEST(wc3_research_passive_card_slots, a_forbidden_research_hides_its_passive) {
    gameCommandButton_t buttons[12];
    gameClient_t *owner = rpc_begin();
    edict_t *unit = rpc_unit(owner, rpc_cases + sizeof(rpc_cases) / sizeof(*rpc_cases) - 1);
    G_SetPlayerTechMaxAllowed(owner, MAKEFOURCC('R','o','p','g'), 0);
    T_EQ(G_GetCommandButtons(unit, buttons, sizeof(buttons) / sizeof(*buttons)), 0);
    G_SetPlayerTechMaxAllowed(owner, MAKEFOURCC('R','o','p','g'), -1);
    rpc_end();
}

/* #3368: a building is a requirement as well. It counts once it is finished, and only its owner's. */
TEST(wc3_research_passive_card_slots, a_building_opens_an_ability) {
    rpcCase_t const test = { "uaco", "Alam", NULL, "Pit", { .abilList = "Alam" }, 3, 2 };
    gameClient_t *owner = rpc_begin();
    edict_t *unit = rpc_unit(owner, &test), *pit = alloc_test_unit(MAKEFOURCC('u','s','e','p'), 500, 0);
    pit->s.player = 1;
    rpc_check_button(unit, &test, true);
    T_ASSERT(!G_UnitAbilityResearchAvailable(unit, MAKEFOURCC('A','l','a','m')));
    pit->s.player = owner->ps.number;
    G_AddConstruction(pit);
    rpc_check_button(unit, &test, true);
    G_FreeConstruction(pit);
    rpc_check_button(unit, &test, false);
    T_ASSERT(G_UnitAbilityResearchAvailable(unit, MAKEFOURCC('A','l','a','m')));
    rpc_end();
}
#endif
