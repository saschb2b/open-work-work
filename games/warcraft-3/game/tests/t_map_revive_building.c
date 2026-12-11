#ifdef BZ_TESTS

/* Footmen Frenzy 9.0 AI removes the Tavern and marks its Barracks and the Barracks' upgrades as revive buildings:
 * war3map.w3u edits hbar, h00B, h00G and h00O with urev=1. UnitMetaData.slk types urev (Revive, slk Profile) as a
 * bool, which World Editor stores as an integer, while the unit profile keeps the field as the text the txt files
 * author ("Revive=1" on the Altar). The integer reached a text field and was dropped without a word, so the Barracks
 * never offered Revive Hero and a dead Hero stayed dead. */

#include "../g_local.h"
#include "shared/test.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
bool run_test_jass(cstring_t src);
slkTestData_t *parse_slk_string(char const *slk_text);
void free_slk_rows(slkTestData_t *rows);
void reset_entities(void);
void setup_test_world(void);

enum {
    MRB_BARRACKS = MAKEFOURCC('h','b','a','r'),
    MRB_UPGRADE = MAKEFOURCC('h','0','0','B'), // the map's custom Barracks upgrade, based on hbar
    MRB_BASE_HERO = MAKEFOURCC('U','c','r','l'),
    MRB_HERO = MAKEFOURCC('U','0','0','5'), // the map's custom Crypt Lord, 1900 gold
    MRB_HERO_GOLD = 1900, // gold; U005's ugol
    MRB_START = 3000, // gold and lumber the player starts each test with
    MRB_REVIVE_GOLD = 700, // gold; 1900 * 0.4 is 760, held at HeroMaxReviveCostGold
    MRB_REVIVE_MS = 60000, // ms; longer than U005's revival, 55 s * 1 * 0.65
};

/* Ucrl is the retail Crypt Lord (425 gold, 100 lumber, 55 seconds); hbar the retail Barracks. */
static const char mrb_balance_slk[] =
    "ID;PWXL;N;E\nB;X10;Y3;D0\n"
    "C;X1;Y1;K\"unitBalanceID\"\nC;X2;K\"goldcost\"\nC;X3;K\"lumbercost\"\nC;X4;K\"realHP\"\n"
    "C;X5;K\"bldtm\"\nC;X6;K\"isbldg\"\nC;X7;K\"fused\"\nC;X8;K\"STR\"\nC;X9;K\"AGI\"\nC;X10;K\"INT\"\n"
    "C;X1;Y2;K\"Ucrl\"\nC;X2;K425\nC;X3;K100\nC;X4;K650\nC;X5;K55\nC;X7;K5\nC;X8;K26\nC;X9;K14\nC;X10;K14\n"
    "C;X1;Y3;K\"hbar\"\nC;X2;K160\nC;X3;K60\nC;X4;K1500\nC;X5;K60\nC;X6;K1\nE\n";
static const char mrb_ui_slk[] =
    "ID;PWXL;N;E\nB;X3;Y3;D0\n"
    "C;X1;Y1;K\"unitUIID\"\nC;X2;K\"isbldg\"\nC;X3;K\"file\"\n"
    "C;X1;Y2;K\"Ucrl\"\nC;X3;K\"TestUI\\\\Models\\\\ui_panel.mdx\"\n"
    "C;X1;Y3;K\"hbar\"\nC;X2;K1\nC;X3;K\"TestUI\\\\Models\\\\ui_panel.mdx\"\nE\n";
/* UndeadUnitFunc.txt and HumanUnitFunc.txt's shape: the Crypt Lord's Art and Revivetip; the Barracks has no
 * Revive. */
static const char mrb_profile_slk[] =
    "ID;PWXL;N;E\nB;X4;Y3;D0\n"
    "C;X1;Y1;K\"id\"\nC;X2;K\"Art\"\nC;X3;K\"Revivetip\"\nC;X4;K\"Trains\"\n"
    "C;X1;Y2;K\"Ucrl\"\nC;X2;K\"ReplaceableTextures\\\\CommandButtons\\\\BTNHeroCryptLord.blp\"\n"
    "C;X3;K\"Revive Crypt Lord\"\n"
    "C;X1;Y3;K\"hbar\"\nC;X4;K\"\"\nE\n";
/* The same Art as the stock unit txt section; a map's custom Hero has none of its own. */
static const char mrb_config[] = "[Ucrl]\nArt=ReplaceableTextures\\CommandButtons\\BTNHeroCryptLord.blp\n";
/* Units\MiscGame.txt's values in 1.29.2. */
static const char mrb_misc[] =
    "[Misc]\nReviveBaseFactor=.40\nReviveLevelFactor=.10\nReviveBaseLumberFactor=0\nReviveLumberLevelFactor=0\n"
    "ReviveMaxFactor=4.0\nReviveTimeFactor=0.65\nReviveMaxTimeFactor=2.0\n"
    "HeroMaxReviveCostGold=700\nHeroMaxReviveCostLumber=0\nHeroMaxReviveTime=150\n"
    "HeroReviveManaStart=1\nHeroReviveManaFactor=0.0\nHeroReviveLifeFactor=1.0\n";

static int32_t mrb_revive = 1; // urev, as World Editor stores a bool
static int32_t mrb_hero_gold = MRB_HERO_GOLD;
static unitModification_t mrb_barracks_mods[] = {
    { .modID = MAKEFOURCC('u','r','e','v'), .type = mod_int, .data = &mrb_revive },
};
static unitModification_t mrb_upgrade_mods[] = {
    { .modID = MAKEFOURCC('u','n','a','m'), .type = mod_string, .data = "Barracks Level 2" },
    { .modID = MAKEFOURCC('u','r','e','v'), .type = mod_int, .data = &mrb_revive },
};
static unitModification_t mrb_hero_mods[] = {
    { .modID = MAKEFOURCC('u','g','o','l'), .type = mod_int, .data = &mrb_hero_gold },
};
static unitData_t mrb_original[] = {
    { .originalUnitID = MRB_BARRACKS, .numbeOfModifications = 1, .modifications = mrb_barracks_mods },
};
static unitData_t mrb_custom[] = {
    { .originalUnitID = MRB_BARRACKS, .newUnitID = MRB_UPGRADE, .numbeOfModifications = 2,
      .modifications = mrb_upgrade_mods },
    { .originalUnitID = MRB_BASE_HERO, .newUnitID = MRB_HERO, .numbeOfModifications = 1,
      .modifications = mrb_hero_mods },
};
static mapInfo_t mrb_mapinfo = {
    .num_originalUnits = 1, .originalUnits = mrb_original, .num_userCreatedUnits = 2, .userCreatedUnits = mrb_custom,
};

/* The swapped-in tables of one test and what they replaced. */
typedef struct {
    slkTestData_t *balance, *ui, *profile, *old_balance, *old_ui, *old_profile;
    stbIniCache_t old_misc;
    mapInfo_t const *old_mapinfo;
    edict_t *clent;
    gameClient_t *client;
} mrbFix_t;

/* The map's object data over the stock tables, with player 0 at the controls. */
static mrbFix_t mrb_install(void) {
    mrbFix_t f = { parse_slk_string(mrb_balance_slk), parse_slk_string(mrb_ui_slk), parse_slk_string(mrb_profile_slk) };
    reset_entities();
    setup_test_world();
    f.old_balance = G_SetSLKRows("UnitBalance", f.balance);
    f.old_ui = G_SetSLKRows("UnitUI", f.ui);
    f.old_profile = G_SetProfileRows(f.profile);
    f.old_misc = game.config.misc;
    game.config.misc = (stbIniCache_t){0};
    Stb_IniCacheLoadBuffer(&game.config.misc, mrb_misc);
    G_TestPushAbilityConfig(mrb_config);
    f.old_mapinfo = level.mapinfo;
    level.mapinfo = &mrb_mapinfo;
    G_SetMapUnitOverrides(&mrb_mapinfo);
    T_ASSERT(run_test_jass("function main takes nothing returns nothing\nendfunction\n")); /* the frames' VM */
    f.clent = &g_edicts[0];
    f.client = f.clent->client = &game.clients[0];
    f.client->ps.number = 0;
    f.client->jass.handicap_revive = 1.0f; /* G_InitMapPlayer's default; the test world skips it */
    f.client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = MRB_START;
    f.client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = MRB_START;
    f.client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = 100;
    f.client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_USED] = 0;
    return f;
}

static void mrb_restore(mrbFix_t f) {
    reset_entities();
    G_SetMapUnitOverrides(NULL);
    level.mapinfo = f.old_mapinfo;
    G_TestPopAbilityConfig();
    Stb_IniCacheFree(&game.config.misc);
    game.config.misc = f.old_misc;
    G_SetProfileRows(f.old_profile);
    G_SetSLKRows("UnitUI", f.old_ui);
    G_SetSLKRows("UnitBalance", f.old_balance);
    free_slk_rows(f.profile);
    free_slk_rows(f.ui);
    free_slk_rows(f.balance);
}

static edict_t *mrb_unit(uint32_t class_id, float x) {
    edict_t *unit = alloc_test_unit(class_id, x, 0);
    G_BindEntityRuntime(unit); /* SP_SpawnUnit's callbacks, so frames run its death and its production */
    unit->s.player = 0;
    unit->svflags |= SVF_MONSTER;
    unit->collision = 16.0f;
    gi.LinkEntity(unit);
    return unit;
}

/* Advance the server the way the host does, one FRAMETIME tick per frame, until done holds or ms have passed. */
static bool mrb_run_until(bool (*done)(edict_t const *), edict_t const *ent, uint32_t ms) {
    uint32_t const end = level.time + ms;
    level.started = level.scriptsStarted = true;
    while (!done(ent) && level.time < end) {
        level.time += FRAMETIME;
        globals.RunFrame();
    }
    return done(ent);
}

static bool mrb_alive(edict_t const *hero) { return !M_IsDead(hero) && !(hero->svflags & SVF_DEADMONSTER); }

/* A level 1 U005 of player 0 that died and dissipated through the game's own frames. The test unit has no model, so
 * its Death clip cannot end by itself: the test ends it, as the clip's end callback would. */
static edict_t *mrb_dead_hero(float x) {
    edict_t *hero = mrb_unit(MRB_HERO, x);
    hero->health.value = hero->health.max_value = 650.0f;
    hero->unit_state->hero.level = 1;
    unit_die(hero, NULL);
    T_ASSERT(!G_HeroAwaitsRevival(hero));
    unit_begin_decay(hero);
    T_ASSERT(mrb_run_until(G_HeroAwaitsRevival, hero, 120000));
    return hero;
}

/* The building's card button that revives this Hero. */
static gameCommandButton_t const *mrb_button(edict_t *building, edict_t const *hero) {
    static gameCommandButton_t buttons[12];
    char command[32];
    uint8_t const count = G_GetCommandButtons(building, buttons, 12);
    snprintf(command, sizeof(command), "revive:%u", (unsigned)hero->s.number);
    FOR_LOOP(i, count) {
        if (!strcmp(buttons[i].command, command)) return &buttons[i];
    }
    return NULL;
}

/* The click on that button: the client's "button revive:<entity>" command with the building selected. */
static void mrb_click(mrbFix_t const *f, edict_t *building, edict_t const *hero) {
    char command[32];
    snprintf(command, sizeof(command), "revive:%u", (unsigned)hero->s.number);
    G_SelectEntity(f->client, building);
    G_ClientCommand(f->clent, 2, (cstring_t[]){ "button", command });
}

/* The int and bool w3u edits of every text field that UnitMetaData.slk or DestructableMetaData.slk types as int or
 * bool reach it as the text the txt and SLK files hold; an edit that fits nowhere keeps the base value. */
TEST(wc3_map_revive_building, w3u_int_and_bool_edits_reach_text_fields) {
    int32_t count = 3, fade_in = 120, fade_out = -1, texture = 31;
    uint8_t special = 1;
    float nonsense = 2.5f;
    unitModification_t unit_mods[] = {
        { .modID = MAKEFOURCC('u','r','e','v'), .type = mod_int, .data = &mrb_revive },
        { .modID = MAKEFOURCC('u','r','q','c'), .type = mod_int, .data = &count },
        { .modID = MAKEFOURCC('u','l','f','i'), .type = mod_int, .data = &fade_in },
        { .modID = MAKEFOURCC('u','l','f','o'), .type = mod_int, .data = &fade_out },
        { .modID = MAKEFOURCC('u','s','p','e'), .type = mod_bool, .data = &special },
        { .modID = MAKEFOURCC('u','n','a','m'), .type = mod_real, .data = &nonsense },
    };
    unitModification_t dest_mods[] = {
        { .modID = MAKEFOURCC('b','t','x','i'), .type = mod_int, .data = &texture },
    };
    unitData_t units[] = { { .originalUnitID = MRB_BARRACKS, .newUnitID = MRB_UPGRADE, .numbeOfModifications = 6,
                             .modifications = unit_mods } };
    unitData_t dests[] = { { .originalUnitID = MAKEFOURCC('L','T','l','t'), .newUnitID = MAKEFOURCC('B','0','0','1'),
                             .numbeOfModifications = 1, .modifications = dest_mods } };
    mapInfo_t mapinfo = { .num_userCreatedUnits = 1, .userCreatedUnits = units,
                          .num_userCreatedDestructables = 1, .userCreatedDestructables = dests };
    mrbFix_t f = mrb_install();
    UnitProfile_t const *profile;

    G_SetMapUnitOverrides(&mapinfo);
    profile = G_UnitProfile(MRB_UPGRADE);
    T_STREQ(profile->revive, "1");
    T_STREQ(profile->requiresCount, "3");
    T_STREQ(profile->loopingSoundFadeIn, "120");
    T_STREQ(profile->loopingSoundFadeOut, "-1");
    T_STREQ(G_UnitUI(MRB_UPGRADE)->special, "1");
    T_STREQ(G_DestructableData(MAKEFOURCC('B','0','0','1'))->texID, "31");
    T_NULL(profile->name); /* the base row has no Name, and a real number is no name */
    mrb_restore(f);
}

/* Footmen Frenzy's case: the map marks the stock Barracks and its custom upgrade as revive buildings. A dead U005
 * (a Crypt Lord at 1900 gold) is offered on both cards, and the click revives it for the capped 700 gold. */
TEST(wc3_map_revive_building, barracks_marked_revive_offers_and_revives_a_dead_hero) {
    mrbFix_t f = mrb_install();
    edict_t *barracks = mrb_unit(MRB_BARRACKS, 0), *upgrade = mrb_unit(MRB_UPGRADE, -400);
    edict_t *hero = mrb_dead_hero(400);
    gameCommandButton_t const *button;

    T_ASSERT(G_UnitCanReviveHeroes(barracks));
    T_ASSERT(G_UnitCanReviveHeroes(upgrade));
    T_NOT_NULL(mrb_button(upgrade, hero));
    button = mrb_button(barracks, hero);
    T_NOT_NULL(button);
    if (button) {
        T_ASSERT(!button->disabled);
        T_STREQ(button->tooltip, "Revive Crypt Lord");
    }
    T_EQ(G_HeroReviveGoldCost(hero), MRB_REVIVE_GOLD);
    mrb_click(&f, barracks, hero);
    T_ASSERT(G_HeroIsReviving(hero) && barracks->build == hero);
    T_EQ(f.client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], MRB_START - MRB_REVIVE_GOLD);
    T_EQ(f.client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER], MRB_START);
    T_NULL(mrb_button(upgrade, hero)); /* one revival at a time */
    T_ASSERT(mrb_run_until(mrb_alive, hero, MRB_REVIVE_MS));
    T_ASSERT(!G_HeroAwaitsRevival(hero) && !G_HeroIsReviving(hero));
    T_ASSERT(!(hero->s.renderfx & RF_HIDDEN));
    T_EQ(f.client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], MRB_START - MRB_REVIVE_GOLD);
    mrb_restore(f);
}

#endif
