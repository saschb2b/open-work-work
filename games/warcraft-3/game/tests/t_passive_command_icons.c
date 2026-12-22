#ifdef BZ_TESTS
#include "t_utils.h"

static char const pci_abilities_slk[] =
    "ID;PWXL;N;E\nB;X7;Y29;D0\n"
    "C;Y1;X1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"hero\"\nC;X4;K\"item\"\nC;X5;K\"levels\"\nC;X6;K\"reqLevel\"\nC;X7;K\"checkDep\"\n"
    "C;Y2;X1;K\"AUts\"\nC;X2;K\"AUts\"\nC;X3;K1\nC;X4;K0\nC;X5;K3\nC;X6;K1\nC;X7;K0\n"
    "C;Y3;X1;K\"ANth\"\nC;X2;K\"AUts\"\nC;X3;K0\nC;X4;K0\nC;X5;K1\nC;X6;K0\nC;X7;K0\n"
    "C;Y4;X1;K\"ANt2\"\nC;X2;K\"AUts\"\nC;X3;K0\nC;X4;K0\nC;X5;K1\nC;X6;K0\nC;X7;K0\n"
    "C;Y5;X1;K\"A0ts\"\nC;X2;K\"AUts\"\nC;X3;K1\nC;X4;K0\nC;X5;K3\nC;X6;K1\nC;X7;K0\n"
    "C;Y6;X1;K\"A0sh\"\nC;X2;K\"AUts\"\nC;X3;K0\nC;X4;K0\nC;X5;K2\nC;X6;K0\nC;X7;K0\n"
    "C;Y7;X1;K\"AOcr\"\nC;X2;K\"AOcr\"\nC;X3;K1\nC;X4;K0\nC;X5;K3\nC;X6;K1\nC;X7;K0\n"
    "C;Y8;X1;K\"ACct\"\nC;X2;K\"AOcr\"\nC;X3;K0\nC;X4;K0\nC;X5;K1\nC;X6;K0\nC;X7;K0\n"
    "C;Y9;X1;K\"A0cr\"\nC;X2;K\"AOcr\"\nC;X3;K1\nC;X4;K0\nC;X5;K3\nC;X6;K1\nC;X7;K0\n"
    "C;Y10;X1;K\"Amim\"\nC;X2;K\"Amim\"\nC;X3;K0\nC;X4;K0\nC;X5;K1\nC;X6;K0\nC;X7;K0\n"
    "C;Y11;X1;K\"ACmi\"\nC;X2;K\"Amim\"\nC;X3;K0\nC;X4;K0\nC;X5;K1\nC;X6;K0\nC;X7;K0\n"
    "C;Y12;X1;K\"ACm2\"\nC;X2;K\"Amim\"\nC;X3;K0\nC;X4;K0\nC;X5;K1\nC;X6;K0\nC;X7;K0\n"
    "C;Y13;X1;K\"ACm3\"\nC;X2;K\"Amim\"\nC;X3;K0\nC;X4;K0\nC;X5;K1\nC;X6;K0\nC;X7;K0\n"
    "C;Y14;X1;K\"A0mi\"\nC;X2;K\"Amim\"\nC;X3;K1\nC;X4;K0\nC;X5;K3\nC;X6;K1\nC;X7;K0\n"
    "C;Y15;X1;K\"Afbk\"\nC;X2;K\"Afbk\"\nC;X3;K0\nC;X4;K0\nC;X5;K1\nC;X6;K0\nC;X7;K0\n"
    "C;Y16;X1;K\"Afbt\"\nC;X2;K\"Afbk\"\nC;X3;K0\nC;X4;K0\nC;X5;K1\nC;X6;K0\nC;X7;K0\n"
    "C;Y17;X1;K\"A0fb\"\nC;X2;K\"Afbk\"\nC;X3;K1\nC;X4;K0\nC;X5;K3\nC;X6;K1\nC;X7;K0\n"
    "C;Y18;X1;K\"Assk\"\nC;X2;K\"Assk\"\nC;X3;K0\nC;X4;K0\nC;X5;K1\nC;X6;K0\nC;X7;K0\n"
    "C;Y19;X1;K\"Ansk\"\nC;X2;K\"Assk\"\nC;X3;K0\nC;X4;K0\nC;X5;K1\nC;X6;K0\nC;X7;K0\n"
    "C;Y20;X1;K\"A0ss\"\nC;X2;K\"Assk\"\nC;X3;K1\nC;X4;K0\nC;X5;K3\nC;X6;K1\nC;X7;K0\n"
    "C;Y21;X1;K\"Arsk\"\nC;X2;K\"Arsk\"\nC;X3;K0\nC;X4;K0\nC;X5;K1\nC;X6;K0\nC;X7;K0\n"
    "C;Y22;X1;K\"ACrk\"\nC;X2;K\"Arsk\"\nC;X3;K0\nC;X4;K0\nC;X5;K1\nC;X6;K0\nC;X7;K0\n"
    "C;Y23;X1;K\"ACsk\"\nC;X2;K\"Arsk\"\nC;X3;K0\nC;X4;K0\nC;X5;K1\nC;X6;K0\nC;X7;K0\n"
    "C;Y24;X1;K\"A0rs\"\nC;X2;K\"Arsk\"\nC;X3;K1\nC;X4;K0\nC;X5;K3\nC;X6;K1\nC;X7;K0\n"
    "C;Y25;X1;K\"Atru\"\nC;X2;K\"Atru\"\nC;X3;K0\nC;X4;K0\nC;X5;K1\nC;X6;K0\nC;X7;K0\n"
    "C;Y26;X1;K\"Adtg\"\nC;X2;K\"Atru\"\nC;X3;K0\nC;X4;K0\nC;X5;K1\nC;X6;K0\nC;X7;K0\n"
    "C;Y27;X1;K\"A0tr\"\nC;X2;K\"Atru\"\nC;X3;K1\nC;X4;K0\nC;X5;K3\nC;X6;K1\nC;X7;K0\n"
    "C;Y28;X1;K\"Aap1\"\nC;X2;K\"Aapl\"\nC;X3;K0\nC;X4;K0\nC;X5;K1\nC;X6;K0\nC;X7;K0\n"
    "C;Y29;X1;K\"A0dc\"\nC;X2;K\"Aapl\"\nC;X3;K1\nC;X4;K0\nC;X5;K3\nC;X6;K1\nC;X7;K0\nE\n";

static char const pci_unit_abilities_slk[] =
    "ID;PWXL;N;E\nB;X7;Y14;D0\n"
    "C;Y1;X1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"hero\"\nC;X4;K\"item\"\nC;X5;K\"levels\"\nC;X6;K\"reqLevel\"\nC;X7;K\"checkDep\"\n"
    "C;Y2;X1;K\"AUts\"\nC;X2;K\"AUts\"\nC;X3;K1\nC;X4;K0\nC;X5;K3\nC;X6;K1\nC;X7;K0\n"
    "C;Y3;X1;K\"ANth\"\nC;X2;K\"AUts\"\nC;X3;K0\nC;X4;K0\nC;X5;K1\nC;X6;K0\nC;X7;K0\n"
    "C;Y4;X1;K\"ANt2\"\nC;X2;K\"AUts\"\nC;X3;K0\nC;X4;K0\nC;X5;K1\nC;X6;K0\nC;X7;K0\n"
    "C;Y5;X1;K\"A0sh\"\nC;X2;K\"AUts\"\nC;X3;K0\nC;X4;K0\nC;X5;K2\nC;X6;K0\nC;X7;K0\n"
    "C;Y6;X1;K\"Amim\"\nC;X2;K\"Amim\"\nC;X3;K0\nC;X4;K0\nC;X5;K1\nC;X6;K0\nC;X7;K0\n"
    "C;Y7;X1;K\"A0um\"\nC;X2;K\"Amim\"\nC;X3;K0\nC;X4;K0\nC;X5;K1\nC;X6;K0\nC;X7;K0\n"
    "C;Y8;X1;K\"Adtg\"\nC;X2;K\"Atru\"\nC;X3;K0\nC;X4;K0\nC;X5;K1\nC;X6;K0\nC;X7;K0\n"
    "C;Y9;X1;K\"ACct\"\nC;X2;K\"AOcr\"\nC;X3;K0\nC;X4;K0\nC;X5;K1\nC;X6;K0\nC;X7;K0\n"
    "C;Y10;X1;K\"AIcs\"\nC;X2;K\"AOcr\"\nC;X3;K0\nC;X4;K1\nC;X5;K1\nC;X6;K0\nC;X7;K0\n"
    "C;Y11;X1;K\"AImx\"\nC;X2;K\"Amim\"\nC;X3;K0\nC;X4;K1\nC;X5;K1\nC;X6;K0\nC;X7;K0\n"
    "C;Y12;X1;K\"AIdd\"\nC;X2;K\"AIdd\"\nC;X3;K0\nC;X4;K1\nC;X5;K1\nC;X6;K0\nC;X7;K0\n"
    "C;Y13;X1;K\"Asth\"\nC;X2;K\"Asth\"\nC;X3;K0\nC;X4;K0\nC;X5;K1\nC;X6;K0\nC;X7;K1\n"
    "C;Y14;X1;K\"A0st\"\nC;X2;K\"Asth\"\nC;X3;K0\nC;X4;K0\nC;X5;K1\nC;X6;K0\nC;X7;K1\nE\n";

static char const pci_upgrades_slk[] =
    "ID;PWXL;N;E\nB;X2;Y3;D0\n"
    "C;Y1;X1;K\"upgradeid\"\nC;X2;K\"maxlevel\"\n"
    "C;Y2;X1;K\"Rupc\"\nC;X2;K1\n"
    "C;Y3;X1;K\"Rhhb\"\nC;X2;K1\nE\n";

static char const pci_config[] =
    "[AUts]\nArt=PASBTNThornShield.blp\nButtonpos=1,2\nTip=Spiked Carapace - [Level 1],Spiked Carapace - [Level 2]\n"
    "[ANth]\nArt=PASBTNThornShield.blp\nButtonpos=1,2\nTip=Spiked Shell\n"
    "[ANt2]\nArt=PASBTNThornShield.blp\nButtonpos=2,2\nTip=Dragon Turtle Spiked Shell\n"
    "[A0ts]\nArt=PASBTNThornShield.blp\nButtonpos=1,2\nTip=Stachelpanzer - [Stufe 1],Stachelpanzer - [Stufe 2]\n"
    "[A0sh]\nArt=PASBTNCustomShell.blp\nButtonpos=2,2\nTip=Custom Carapace\n"
    "[AOcr]\nArt=PASBTNCriticalStrike.blp\nButtonpos=1,2\nTip=Critical Strike - [Level 1]\n"
    "[ACct]\nArt=PASBTNCriticalStrike.blp\nButtonpos=0,2\nTip=Creep Critical Strike\n"
    "[A0cr]\nArt=PASBTNCustomCrit.blp\nButtonpos=1,2\nTip=Custom Critical Strike\n"
    "[Amim]\nArt=PASBTNMagicImmunity.blp\nButtonpos=2,2\nTip=Spell Immunity\n"
    "[ACmi]\nArt=PASBTNMagicImmunity.blp\nButtonpos=2,2\nTip=Creep Magic Immunity\n"
    "[ACm2]\nArt=PASBTNMagicImmunity.blp\nButtonpos=2,2\nTip=Archimonde Magic Immunity\n"
    "[ACm3]\nArt=PASBTNMagicImmunity.blp\nButtonpos=2,2\nTip=Dragon Magic Immunity\n"
    "[A0mi]\nArt=PASBTNCustomImmunity.blp\nButtonpos=2,2\nTip=Custom Spell Immunity\n"
    "[A0um]\nArt=PASBTNUnitImmunity.blp\nButtonpos=1,2\nTip=Unit Spell Immunity\n"
    "[Afbk]\nArt=PASBTNFeedBack.blp\nButtonpos=3,2\nTip=Feedback\n"
    "[Afbt]\nArt=PASBTNFeedBack.blp\nButtonpos=3,2\nTip=Tower Feedback\n"
    "[A0fb]\nArt=PASBTNCustomFeedback.blp\nButtonpos=3,2\nTip=Custom Feedback\n"
    "[Assk]\nArt=PASBTNHardenedSkin.blp\nButtonpos=0,2\nTip=Hardened Skin\n"
    "[Ansk]\nArt=PASBTNHardenedSkin.blp\nButtonpos=2,2\nTip=Turtle Hardened Skin\n"
    "[A0ss]\nArt=PASBTNCustomHardened.blp\nButtonpos=0,2\nTip=Custom Hardened Skin\n"
    "[Arsk]\nArt=PASBTNResistantSkin.blp\nButtonpos=1,2\nTip=Resistant Skin\n"
    "[ACrk]\nArt=PASBTNResistantSkin.blp\nButtonpos=1,2\nTip=Creep Resistant Skin\n"
    "[ACsk]\nArt=PASBTNResistantSkin.blp\nButtonpos=2,2\nTip=Naga Resistant Skin\n"
    "[A0rs]\nArt=PASBTNCustomResistant.blp\nButtonpos=1,2\nTip=Custom Resistant Skin\n"
    "[Atru]\nArt=PASBTNShadeTrueSight.blp\nButtonpos=0,2\nTip=True Sight\n"
    "[Agyv]\nArt=PASBTNFlyingMachineTrueSight.blp\nButtonpos=0,2\nTip=Flying True Sight\n"
    "[A0tr]\nArt=PASBTNCustomTrueSight.blp\nButtonpos=0,2\nTip=Custom True Sight\n"
    "[Aap1]\nArt=PASBTNPlagueCloud.blp\nButtonpos=1,2\nTip=Disease Cloud\n"
    "[A0dc]\nArt=PASBTNCustomPlague.blp\nButtonpos=1,2\nTip=Custom Disease Cloud\n"
    "[ANde]\nArt=PASBTNDemolish.blp\nButtonpos=1,1\nTip=Demolish\n"
    "[AIcs]\nArt=PASBTNItemCrit.blp\nButtonpos=0,2\nTip=Item Crit\n"
    "[AImx]\nArt=PASBTNItemImmunity.blp\nButtonpos=1,2\nTip=Item Immunity\n"
    "[AIdd]\nArt=PASBTNItemDefend.blp\nButtonpos=2,2\nTip=Item Defend\n"
    "[A0st]\nArt=PASBTNStormHammer.blp\nButtonpos=0,2\nTip=Custom Storm Hammers\nRequires=Rhhb\n"
    "[Rhhb]\nName=Storm Hammers\n";

static int pci_count_command(gameCommandButton_t const *buttons, uint8_t count, cstring_t code) {
    int matches = 0;
    FOR_LOOP(i, count) if (!strcmp(buttons[i].command, code)) matches++;
    return matches;
}

static gameCommandButton_t const *pci_find_command(gameCommandButton_t const *buttons, uint8_t count, cstring_t code) {
    FOR_LOOP(i, count) if (!strcmp(buttons[i].command, code)) return buttons + i;
    return NULL;
}

static edict_t *pci_spawn_hero(cstring_t unit_code, UnitBalance_t const *bal, UnitAbilities_t const *ab) {
    edict_t *hero = alloc_test_unit(FS_SLKKey(unit_code), 0, 0);
    hero->s.player = 0;
    hero->data.UnitBalance = bal;
    hero->data.UnitAbilities = ab;
    G_HeroInitializeProgression(hero);
    hero->unit_state->hero.level = 5;
    hero->unit_state->hero.skillpoints = 5;
    return hero;
}

TEST(wc3_passive_command_icons, hero_spiked_carapace_shows_single_icon) {
    static UnitBalance_t const hero_bal = { .strength = 20, .agility = 14, .intelligence = 14, .speed = 290 };
    static UnitAbilities_t const stock_ab = { .abilList = "AInv", .heroAbilList = "AUts" };
    static UnitAbilities_t const custom_ab = { .abilList = "AInv", .heroAbilList = "A0ts" };
    slkTestData_t *ab_rows = parse_slk_string(pci_abilities_slk), *old_ab;
    gameCommandButton_t buttons[12];
    gameCommandButton_t const *btn;
    uint8_t count;

    reset_entities();
    setup_test_world();
    old_ab = G_SetSLKRows("AbilityData", ab_rows);
    T_ASSERT(G_TestPushAbilityConfig(pci_config));

    edict_t *crypt_lord = pci_spawn_hero("Ucrl", &hero_bal, &stock_ab);
    T_ASSERT(G_HeroLearnSkill(crypt_lord, FS_SLKKey("AUts")));
    count = G_GetCommandButtons(crypt_lord, buttons, sizeof(buttons) / sizeof(*buttons));
    T_EQ(pci_count_command(buttons, count, "AUts"), 1);
    T_EQ(pci_count_command(buttons, count, "ANth"), 0);
    T_EQ(pci_count_command(buttons, count, "ANt2"), 0);
    btn = pci_find_command(buttons, count, "AUts");
    T_NOT_NULL(btn);
    if (btn) {
        T_EQ(btn->x, 1);
        T_EQ(btn->y, 2);
        T_EQ(btn->level, 1);
        T_STREQ(btn->tooltip, "Spiked Carapace - [Level 1]");
    }

    edict_t *avalanche = pci_spawn_hero("Ucrl", &hero_bal, &custom_ab);
    T_ASSERT(G_HeroLearnSkill(avalanche, FS_SLKKey("A0ts")));
    count = G_GetCommandButtons(avalanche, buttons, sizeof(buttons) / sizeof(*buttons));
    T_EQ(pci_count_command(buttons, count, "A0ts"), 1);
    T_EQ(pci_count_command(buttons, count, "AUts"), 0);
    T_EQ(pci_count_command(buttons, count, "ANth"), 0);
    T_EQ(pci_count_command(buttons, count, "ANt2"), 0);
    btn = pci_find_command(buttons, count, "A0ts");
    T_NOT_NULL(btn);
    if (btn) {
        T_EQ(btn->x, 1);
        T_EQ(btn->y, 2);
        T_EQ(btn->level, 1);
        T_STREQ(btn->tooltip, "Stachelpanzer - [Stufe 1]");
    }

    T_ASSERT(G_HeroLearnSkill(avalanche, FS_SLKKey("A0ts")));
    count = G_GetCommandButtons(avalanche, buttons, sizeof(buttons) / sizeof(*buttons));
    T_EQ(pci_count_command(buttons, count, "A0ts"), 1);
    T_EQ(pci_count_command(buttons, count, "ANth"), 0);
    T_EQ(pci_count_command(buttons, count, "ANt2"), 0);
    btn = pci_find_command(buttons, count, "A0ts");
    T_NOT_NULL(btn);
    if (btn) {
        T_EQ(btn->level, 2);
        T_STREQ(btn->tooltip, "Stachelpanzer - [Stufe 2]");
    }

    G_TestPopAbilityConfig();
    reset_entities();
    free(G_SetSLKRows("AbilityData", old_ab));
    free(old_ab);
    free_slk_rows(ab_rows);
}

TEST(wc3_passive_command_icons, hero_aliased_passives_do_not_duplicate_sibling_indicators) {
    static UnitBalance_t const hero_bal = { .strength = 18, .agility = 22, .intelligence = 16, .speed = 320 };
    typedef struct {
        cstring_t learned;
        cstring_t forbidden[4];
    } pciHeroCase_t;
    static pciHeroCase_t const cases[] = {
        { "AOcr", { "ACct", NULL } },
        { "A0cr", { "AOcr", "ACct", NULL } },
        { "A0mi", { "Amim", "ACmi", "ACm2", "ACm3" } },
        { "A0fb", { "Afbk", "Afbt", NULL } },
        { "A0ss", { "Assk", "Ansk", NULL } },
        { "A0rs", { "Arsk", "ACrk", "ACsk", NULL } },
        { "A0tr", { "Atru", "Agyv", "Adtg", NULL } },
        { "A0dc", { "Aap1", "Aapl", "Apts", NULL } },
    };
    slkTestData_t *ab_rows = parse_slk_string(pci_abilities_slk), *old_ab;
    slkTestData_t *up_rows = parse_slk_string(pci_upgrades_slk), *old_up;
    gameCommandButton_t buttons[12];
    /* A row for each Hero that lasts until the reset. One declared in the loop was gone by the last research, which
     * reads the default autocast of every unit (#3296). */
    UnitAbilities_t rows[sizeof(cases) / sizeof(*cases)] = { 0 };

    reset_entities();
    setup_test_world();
    old_ab = G_SetSLKRows("AbilityData", ab_rows);
    old_up = G_SetSLKRows("UpgradeData", up_rows);
    T_ASSERT(G_TestPushAbilityConfig(pci_config));
    G_SetPlayerTechResearched(&game.clients[0], FS_SLKKey("Rupc"), 1);

    FOR_LOOP(c, sizeof(cases) / sizeof(*cases)) {
        rows[c] = MAKE(UnitAbilities_t, .abilList = "AInv", .heroAbilList = cases[c].learned);
        edict_t *hero = pci_spawn_hero("Obla", &hero_bal, &rows[c]);
        T_ASSERT(G_HeroLearnSkill(hero, FS_SLKKey(cases[c].learned)));
        uint8_t const count = G_GetCommandButtons(hero, buttons, sizeof(buttons) / sizeof(*buttons));
        T_EQ(pci_count_command(buttons, count, cases[c].learned), 1);
        FOR_LOOP(f, 4) if (cases[c].forbidden[f])
            T_EQ(pci_count_command(buttons, count, cases[c].forbidden[f]), 0);
    }

    G_SetPlayerTechResearched(&game.clients[0], FS_SLKKey("Rupc"), 0);
    G_TestPopAbilityConfig();
    reset_entities();
    free(G_SetSLKRows("AbilityData", old_ab));
    free(old_ab);
    free_slk_rows(ab_rows);
    free(G_SetSLKRows("UpgradeData", old_up));
    free(old_up);
    free_slk_rows(up_rows);
}

TEST(wc3_passive_command_icons, unit_stock_and_custom_passives_emit_only_owned_rawcode) {
    static UnitAbilities_t const ab_anth = { .abilList = "ANth" };
    static UnitAbilities_t const ab_ant2 = { .abilList = "ANt2" };
    static UnitAbilities_t const ab_amim = { .abilList = "Amim" };
    static UnitAbilities_t const ab_adtg = { .abilList = "Adtg" };
    static UnitAbilities_t const ab_acct = { .abilList = "ACct" };
    static UnitAbilities_t const ab_empty = { .abilList = "" };
    slkTestData_t *ab_rows = parse_slk_string(pci_unit_abilities_slk), *old_ab;
    gameCommandButton_t buttons[12];
    gameCommandButton_t const *btn;
    uint8_t count;

    reset_entities();
    setup_test_world();
    old_ab = G_SetSLKRows("AbilityData", ab_rows);
    T_ASSERT(G_TestPushAbilityConfig(pci_config));

    /* Stock ANth unit emits ANth only. */
    edict_t *unit = alloc_test_unit(FS_SLKKey("ntrd"), 0, 0);
    unit->data.UnitAbilities = &ab_anth;
    count = G_GetCommandButtons(unit, buttons, sizeof(buttons) / sizeof(*buttons));
    T_EQ(pci_count_command(buttons, count, "ANth"), 1);
    T_EQ(pci_count_command(buttons, count, "ANt2"), 0);
    T_EQ(pci_count_command(buttons, count, "AUts"), 0);
    btn = pci_find_command(buttons, count, "ANth");
    T_ASSERT(btn && btn->indicator && btn->disabled);

    /* Stock ANt2 unit emits ANt2 only. */
    unit->data.UnitAbilities = &ab_ant2;
    count = G_GetCommandButtons(unit, buttons, sizeof(buttons) / sizeof(*buttons));
    T_EQ(pci_count_command(buttons, count, "ANt2"), 1);
    T_EQ(pci_count_command(buttons, count, "ANth"), 0);
    T_EQ(pci_count_command(buttons, count, "AUts"), 0);

    /* Stock Amim unit emits Amim only. */
    unit->data.UnitAbilities = &ab_amim;
    count = G_GetCommandButtons(unit, buttons, sizeof(buttons) / sizeof(*buttons));
    T_EQ(pci_count_command(buttons, count, "Amim"), 1);
    T_EQ(pci_count_command(buttons, count, "ACmi"), 0);
    T_EQ(pci_count_command(buttons, count, "ACm2"), 0);
    T_EQ(pci_count_command(buttons, count, "ACm3"), 0);

    /* Stock Owl Scout Adtg still emits Atru True Sight indicator. */
    edict_t *owl = alloc_test_unit(FS_SLKKey("nowl"), 64, 0);
    owl->data.UnitAbilities = &ab_adtg;
    count = G_GetCommandButtons(owl, buttons, sizeof(buttons) / sizeof(*buttons));
    T_EQ(pci_count_command(buttons, count, "Atru"), 1);
    btn = pci_find_command(buttons, count, "Atru");
    T_ASSERT(btn && btn->indicator && btn->disabled);

    /* Stock ACct unit emits ACct only. */
    unit->data.UnitAbilities = &ab_acct;
    count = G_GetCommandButtons(unit, buttons, sizeof(buttons) / sizeof(*buttons));
    T_EQ(pci_count_command(buttons, count, "ACct"), 1);
    T_EQ(pci_count_command(buttons, count, "AOcr"), 0);

    /* Robo-Goblin (Nrob) retains synthesized Demolish (ANde) even when abilList omits it. */
    edict_t *nrob = alloc_test_unit(FS_SLKKey("Nrob"), 128, 0);
    nrob->data.UnitAbilities = &ab_empty;
    count = G_GetCommandButtons(nrob, buttons, sizeof(buttons) / sizeof(*buttons));
    T_EQ(pci_count_command(buttons, count, "ANde"), 1);
    btn = pci_find_command(buttons, count, "ANde");
    T_ASSERT(btn && btn->indicator && btn->disabled);

    G_TestPopAbilityConfig();
    reset_entities();
    free(G_SetSLKRows("AbilityData", old_ab));
    free(old_ab);
    free_slk_rows(ab_rows);
}

TEST(wc3_passive_command_icons, custom_and_research_unit_passives_emit_exact_indicator) {
    static UnitAbilities_t const ab_a0sh = { .abilList = "A0sh" };
    static UnitAbilities_t const ab_items = { .abilList = "AIcs,AImx,AIdd" };
    static UnitAbilities_t const ab_a0st = { .abilList = "A0st" };
    static UnitAbilities_t const ab_empty = { .abilList = "" };
    slkTestData_t *ab_rows = parse_slk_string(pci_unit_abilities_slk), *old_ab;
    slkTestData_t *up_rows = parse_slk_string(pci_upgrades_slk), *old_up;
    gameCommandButton_t buttons[12];
    gameCommandButton_t const *btn;
    uint8_t count;

    reset_entities();
    setup_test_world();
    old_ab = G_SetSLKRows("AbilityData", ab_rows);
    old_up = G_SetSLKRows("UpgradeData", up_rows);
    T_ASSERT(G_TestPushAbilityConfig(pci_config));

    /* Custom w3a unit passive A0sh (code=AUts) emits A0sh once with its own art/tip/pos, even after SetUnitAbilityLevel. */
    edict_t *unit = alloc_test_unit(FS_SLKKey("ntrd"), 0, 0);
    unit->data.UnitAbilities = &ab_a0sh;
    count = G_GetCommandButtons(unit, buttons, sizeof(buttons) / sizeof(*buttons));
    T_EQ(pci_count_command(buttons, count, "A0sh"), 1);
    T_EQ(pci_count_command(buttons, count, "ANth"), 0);
    T_EQ(pci_count_command(buttons, count, "ANt2"), 0);
    btn = pci_find_command(buttons, count, "A0sh");
    T_ASSERT(btn && btn->indicator && btn->disabled && btn->x == 2 && btn->y == 2);
    if (btn) {
        T_STREQ(btn->art, "PASBTNCustomShell.blp");
        T_STREQ(btn->tooltip, "Custom Carapace");
    }
    T_EQ(G_UnitSetAbilityLevel(unit, FS_SLKKey("A0sh"), 2), 2);
    count = G_GetCommandButtons(unit, buttons, sizeof(buttons) / sizeof(*buttons));
    T_EQ(pci_count_command(buttons, count, "A0sh"), 1);

    /* Dynamically added custom passive A0um (code=Amim) emits once and disappears on removal. */
    edict_t *dyn = alloc_test_unit(FS_SLKKey("hfoo"), 192, 0);
    dyn->data.UnitAbilities = &ab_empty;
    T_ASSERT(G_ActorAddSkill(dyn, FS_SLKKey("A0um")));
    count = G_GetCommandButtons(dyn, buttons, sizeof(buttons) / sizeof(*buttons));
    T_EQ(pci_count_command(buttons, count, "A0um"), 1);
    T_EQ(pci_count_command(buttons, count, "Amim"), 0);
    btn = pci_find_command(buttons, count, "A0um");
    T_ASSERT(btn && btn->indicator && btn->disabled);
    T_ASSERT(G_ActorRemoveSkill(dyn, FS_SLKKey("A0um")));
    count = G_GetCommandButtons(dyn, buttons, sizeof(buttons) / sizeof(*buttons));
    T_EQ(pci_count_command(buttons, count, "A0um"), 0);

    /* Item passive abilities (item=1) do not emit unit command-card indicators. */
    dyn->data.UnitAbilities = &ab_items;
    count = G_GetCommandButtons(dyn, buttons, sizeof(buttons) / sizeof(*buttons));
    T_EQ(pci_count_command(buttons, count, "AIcs"), 0);
    T_EQ(pci_count_command(buttons, count, "AImx"), 0);
    T_EQ(pci_count_command(buttons, count, "AIdd"), 0);

    /* Research-gated custom passive (code=Asth, Requires=Rhhb) dims before research and brightens after. */
    edict_t *gryphon = alloc_test_unit(FS_SLKKey("hgry"), 256, 0);
    gryphon->s.player = 0;
    gryphon->data.UnitAbilities = &ab_a0st;
    G_SetPlayerTechResearched(&game.clients[0], FS_SLKKey("Rhhb"), 0);
    count = G_GetCommandButtons(gryphon, buttons, sizeof(buttons) / sizeof(*buttons));
    btn = pci_find_command(buttons, count, "A0st");
    T_ASSERT(btn && btn->indicator && btn->disabled && btn->indicator_dimmed && btn->unmet);
    if (btn) T_NOT_NULL(strstr(btn->ubertip, "Storm Hammers"));
    G_SetPlayerTechResearched(&game.clients[0], FS_SLKKey("Rhhb"), 1);
    count = G_GetCommandButtons(gryphon, buttons, sizeof(buttons) / sizeof(*buttons));
    btn = pci_find_command(buttons, count, "A0st");
    T_ASSERT(btn && btn->indicator && btn->disabled && !btn->indicator_dimmed && !btn->unmet);
    G_SetPlayerTechResearched(&game.clients[0], FS_SLKKey("Rhhb"), 0);

    G_TestPopAbilityConfig();
    reset_entities();
    free(G_SetSLKRows("AbilityData", old_ab));
    free(old_ab);
    free_slk_rows(ab_rows);
    free(G_SetSLKRows("UpgradeData", old_up));
    free(old_up);
    free_slk_rows(up_rows);
}
#endif
