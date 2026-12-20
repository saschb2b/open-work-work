#ifdef BZ_TESTS
/* Which buttons of a full command card 1.29.2 shows, and in which cells (#3239). Every card below was read from
 * 1.29.2's pictures of tools/parity/probes/input-revive-card.j. h000 has the lists of a custom map's barracks: three
 * researches, four upgrades, four abilities and Revive, so it runs out of cells as soon as two Heroes are dead. Our
 * card placed the abilities and the rally point first and the dead Heroes last, so the revive buttons got no cell.
 * See docs/games/warcraft-3/command-card-layout.md#card-order. */
#include "t_utils.h"
#include "../hud/card_order.h"
#include "../hud/hud_subgroup_commands.h"

#define CDO_START 9000         // gold and lumber; pays for every research and revival of a test
#define CDO_DEATH_MS 120000    // ms; longer than any Hero's death animation and dissipation together
#define CDO_REVIVE_MS 120000   // ms; longer than the revival of a level 1 Hero in the rows below
#define CDO_TABLE 8192         // bytes; the largest table below as SLK text
#define CDO_PIC "TestUI\\Models\\ui_panel.mdx"

slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

/* The tables, a line a row and | between columns; cdo_slk makes SLK text of them. */
static char const cdo_balance[] =
    "unitBalanceID|isbldg|goldcost|lumbercost|realHP|bldtm|fused|STR|AGI|INT\n"
    "h000|1|100|0|1500|10\nh007|1|100|0|1500|10\nh008|1|100|0|1500|10\nh00A|1|100|0|1500|10\n"
    "h00E|1|100|0|1500|10\nh00F|1|100|0|1500|10\nh00G|1|100|0|1500|10\n"
    "htow|1|100|0|1500|10\nhbla|1|100|0|1500|10\nhkee|1|100|0|1500|10\nhcas|1|100|0|1500|10\n"
    "o000|0|10|0|100|5\no001|0|10|0|100|5\no002|1|10|0|100|5\no003|1|10|0|100|5\n"
    "Hpal|0|425|100|650|55|5|22|13|17\nHmkg|0|425|100|650|55|5|24|11|15\n"
    "Hamg|0|425|100|650|55|5|14|17|19\nObla|0|425|100|650|55|5|23|22|16\n";
static char const cdo_ui[] =
    "unitUIID|isbldg|file\n"
    "h000|1|" CDO_PIC "\nh007|1|" CDO_PIC "\nh008|1|" CDO_PIC "\nh00A|1|" CDO_PIC "\nh00E|1|" CDO_PIC "\nh00F|1|" CDO_PIC "\n"
    "h00G|1|" CDO_PIC "\n"
    "htow|1|" CDO_PIC "\nhbla|1|" CDO_PIC "\nhkee|1|" CDO_PIC "\nhcas|1|" CDO_PIC "\n"
    "o000|0|" CDO_PIC "\no001|0|" CDO_PIC "\no002|1|" CDO_PIC "\no003|1|" CDO_PIC "\n"
    "Hpal|0|" CDO_PIC "\nHmkg|0|" CDO_PIC "\nHamg|0|" CDO_PIC "\nObla|0|" CDO_PIC "\n";
/* h008 and h00A hold the same entries in opposite order, every one of them on cell 0,0. */
static char const cdo_profile[] =
    "id|Art|Buttonpos|Researches|Trains|Upgrade|Revive\n"
    "h000|a.blp|0,0|Rhan,Rhme,Rhar||htow,hbla,hkee,hcas|1\n"
    "h007|a.blp|0,0||||1\n"
    "h008|a.blp|0,0|R000,R001|o000,o001|o002,o003|1\n"
    "h00A|a.blp|0,0|R001,R000|o001,o000|o003,o002|1\n"
    "h00E|a.blp|0,0|R000,R001|o000,o001|o002,o003|1\n"
    "h00F|a.blp|0,0|R000,R001|o000,o001|o002,o003|1\nh00G|a.blp|0,0\n"
    "htow|a.blp|0,0\nhbla|a.blp|3,0\nhkee|a.blp|0,2\nhcas|a.blp|0,2\n"
    "o000|a.blp|0,0\no001|a.blp|0,0\no002|a.blp|0,0\no003|a.blp|0,0\n"
    "Hpal|a.blp|2,2\nHmkg|a.blp|1,2\nHamg|a.blp|0,2\nObla|a.blp|3,2\n";
static char const cdo_lists[] =
    "unitAbilID|auto|abilList|heroAbilList\n"
    "h000|_|Adts,ACnr,ACav,ARal\nh007|_\nh008|_|A000,A001,ARal\nh00A|_|ARal,A001,A000\n"
    "h00E|_|ARal,A000,A001\nh00F|_|A000,A001\nh00G|_|ACav,ACba,ACah,ACat,ACua,ACvp,ACac,Aakb,AOae\n"
    "Hpal|_|AInv|AHhb\nHmkg|_|AInv|AHhb\nHamg|_|AInv|AHhb\nObla|_|AInv|AHhb\n";
static char const cdo_abilities[] =
    "alias|code|levels\n"
    "Adts|Adts|1\nACnr|Aoar|1\nACav|AHad|1\nARal|ARal|1\nAInv|AInv|1\nAHhb|AHhb|3\nA000|AHbh|1\nA001|ANca|1\n"
    "ACba|AHab|1\nACah|AEah|1\nACat|AEar|1\nACua|AUau|1\nACvp|AUav|1\nACac|AOac|1\nAakb|Aakb|1\nAOae|AOae|1\n";
static char const cdo_upgrades[] =
    "upgradeid|maxlevel|goldbase|lumberbase|timebase\n"
    "Rhan|1|10|0|60\nRhme|3|10|0|60\nRhar|3|10|0|60\nR000|3|10|0|60\nR001|3|10|0|60\n";
static char const cdo_config[] =
    "[Rhan]\nArt=a.blp\nButtonpos=2,2\n[Rhme]\nArt=a.blp\nButtonpos=0,0\n[Rhar]\nArt=a.blp\nButtonpos=0,1\n"
    "[R000]\nArt=a.blp\nButtonpos=0,0\n[R001]\nArt=a.blp\nButtonpos=0,0\n"
    "[Adts]\nArt=a.blp\nButtonpos=2,1\n[ACav]\nArt=a.blp\nButtonpos=2,2\n[ARal]\nArt=a.blp\nButtonpos=3,1\n"
    "[A000]\nArt=a.blp\nButtonpos=0,0\n[A001]\nArt=a.blp\nButtonpos=0,0\n"
    "[ACba]\nArt=a.blp\n[ACah]\nArt=a.blp\n[ACat]\nArt=a.blp\n[ACua]\nArt=a.blp\n[ACvp]\nArt=a.blp\n[ACac]\nArt=a.blp\n"
    "[Aakb]\nArt=a.blp\n[AOae]\nArt=a.blp\n"
    "[CmdRally]\nArt=a.blp\nButtonpos=3,1\n[CmdCancel]\nArt=a.blp\nButtonpos=3,2\n"
    "[Hpal]\nArt=a.blp\n[Hmkg]\nArt=a.blp\n[Hamg]\nArt=a.blp\n[Obla]\nArt=a.blp\n";
/* Units\MiscGame.txt's values in 1.29.2. */
static char const cdo_misc[] =
    "[Misc]\nReviveBaseFactor=.40\nReviveLevelFactor=.10\nReviveBaseLumberFactor=0\nReviveLumberLevelFactor=0\n"
    "ReviveMaxFactor=4.0\nReviveTimeFactor=0.65\nReviveMaxTimeFactor=2.0\nHeroMaxReviveCostGold=700\n"
    "HeroMaxReviveCostLumber=0\nHeroMaxReviveTime=150\n";

enum { CDO_BALANCE, CDO_UI, CDO_LISTS, CDO_ABILITIES, CDO_UPGRADES, CDO_SLKS };
static struct { cstring_t name, text; } const cdo_tables[CDO_SLKS] = {
    { "UnitBalance", cdo_balance },
    { "UnitUI", cdo_ui },
    { "UnitAbilities", cdo_lists },
    { "AbilityData", cdo_abilities },
    { "UpgradeData", cdo_upgrades },
};

/* The swapped-in tables of one test and what they replaced. */
typedef struct {
    slkTestData_t *rows[CDO_SLKS], *old[CDO_SLKS], *profile, *old_profile;
    stbIniCache_t old_misc;
    edict_t *clent;
    gameClient_t *client;
} cdoFix_t;

static slkTestData_t *cdo_slk(cstring_t table) {
    static char text[CDO_TABLE];
    uint32_t at = (uint32_t)snprintf(text, sizeof(text), "ID;PWXL;N;E\n"), x = 1, y = 1;
    for (cstring_t p = table; *p; p++) {
        size_t const n = strcspn(p, "|\n");
        bool const number = n && strspn(p, "0123456789") == n;
        if (n) at += (uint32_t)snprintf(text + at, sizeof(text) - at, number ? "C;X%u;Y%u;K%.*s\n" : "C;X%u;Y%u;K\"%.*s\"\n", x, y, (int)n, p);
        p += n;
        if (*p == '\n') x = 1, y++;
        else x++;
    }
    T_ASSERT(at + 3 < sizeof(text));
    snprintf(text + at, sizeof(text) - at, "E\n");
    return parse_slk_string(text);
}

static cdoFix_t cdo_install(void) {
    cdoFix_t f = { .profile = cdo_slk(cdo_profile) };
    reset_entities();
    setup_test_world();
    f.old_profile = G_SetProfileRows(f.profile);
    FOR_LOOP(i, CDO_SLKS) f.rows[i] = cdo_slk(cdo_tables[i].text), f.old[i] = G_SetSLKRows(cdo_tables[i].name, f.rows[i]);
    f.old_misc = game.config.misc;
    game.config.misc = (stbIniCache_t){0};
    Stb_IniCacheLoadBuffer(&game.config.misc, cdo_misc);
    T_ASSERT(G_TestPushAbilityConfig(cdo_config));
    f.clent = &g_edicts[0];
    f.client = f.clent->client = &game.clients[0];
    f.client->ps.number = 0;
    f.client->jass.handicap_revive = 1.0f; /* G_InitMapPlayer's default; the test world skips it */
    f.client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = f.client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = CDO_START;
    f.client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = 100;
    T_ASSERT(run_test_jass("function main takes nothing returns nothing\nendfunction\n")); /* the frames' VM */
    return f;
}

static void cdo_restore(cdoFix_t f) {
    reset_entities();
    G_TestPopAbilityConfig();
    Stb_IniCacheFree(&game.config.misc);
    game.config.misc = f.old_misc;
    FOR_LOOP(i, CDO_SLKS) G_SetSLKRows(cdo_tables[i].name, f.old[i]), free_slk_rows(f.rows[i]);
    G_SetProfileRows(f.old_profile);
    free_slk_rows(f.profile);
}

/* A unit of player 0 made as CreateUnit makes it. */
static edict_t *cdo_make(cstring_t id, float x) {
    edict_t *unit = G_Spawn();
    unit->class_id = FS_SLKKey(id);
    unit->s.origin2 = (vec2_t){ x, 0 };
    unit->s.player = 0;
    SP_CallSpawn(unit);
    return unit;
}

static void cdo_frames(bool (*done)(edict_t const *), edict_t const *ent, uint32_t ms) {
    uint32_t const end = level.time + ms;
    level.started = level.scriptsStarted = true;
    while (!done(ent) && level.time < end) level.time += FRAMETIME, globals.RunFrame();
    T_ASSERT(done(ent));
}

static bool cdo_alive(edict_t const *hero) { return !M_IsDead(hero) && !(hero->svflags & SVF_DEADMONSTER); }

/* Kills the Hero and waits until it can be revived. The fixture has no Death clip to end, so the test ends it. */
static void cdo_kill(edict_t *hero) {
    unit_die(hero, NULL);
    unit_begin_decay(hero);
    cdo_frames(G_HeroAwaitsRevival, hero, CDO_DEATH_MS);
}

/* The card as text, a word a cell row by row: the button's command, a dead Hero's type, or - for an empty cell. */
static cstring_t cdo_text(gameCommandButton_t const *buttons, uint8_t count) {
    static char text[256];
    uint32_t at = 0;
    text[0] = '\0';
    FOR_LOOP(cell, COMMAND_CARD_CELLS) {
        char word[sizeof(buttons->command)] = "-";
        FOR_LOOP(i, count) {
            uint32_t hero;
            if (buttons[i].y * COMMAND_CARD_COLUMNS + buttons[i].x != cell) continue;
            strlcpy(word, buttons[i].command, sizeof(word));
            if (sscanf(word, "revive:%u", &hero) == 1) strlcpy(word, GetClassName(g_edicts[hero].class_id), sizeof(word));
        }
        at += (uint32_t)snprintf(text + at, sizeof(text) - at, "%s%s", !cell ? "" : cell % COMMAND_CARD_COLUMNS ? " " : " / ", word);
    }
    return text;
}

static cstring_t cdo_card(edict_t *ent) {
    gameCommandButton_t buttons[COMMAND_CARD_CELLS];
    return cdo_text(buttons, G_GetCommandButtons(ent, buttons, COMMAND_CARD_CELLS));
}

/* The click on a button of the building's card: the client's "button <command>", or "research <upgrade>". */
static void cdo_click(cdoFix_t const *f, edict_t *building, cstring_t verb, cstring_t command) {
    G_SelectEntity(f->client, building);
    G_ClientCommand(f->clent, 2, (cstring_t[]){ verb, command });
}

static void cdo_revive(cdoFix_t const *f, edict_t *building, edict_t const *hero) {
    char command[32];
    snprintf(command, sizeof(command), "revive:%u", (unsigned)hero->s.number);
    cdo_click(f, building, "button", command);
    T_ASSERT(G_HeroIsReviving(hero));
}

/* 1.29.2's cards of h000 with none, one, three and four dead Heroes, in the order they died: an ability or the rally
 * point leaves the full card, never a dead Hero. */
TEST(wc3_card_order, dead_heroes_take_their_cells_before_a_producers_abilities) {
    cdoFix_t f = cdo_install();
    edict_t *barracks = cdo_make("h000", 0), *pal = cdo_make("Hpal", 300), *arch = cdo_make("Hamg", 400);
    edict_t *king = cdo_make("Hmkg", 500), *blade = cdo_make("Obla", 600);

    T_STREQ(cdo_card(barracks), "Rhme htow - hbla / Rhar - Adts CmdRally / hkee hcas Rhan ACav");
    cdo_kill(king);
    T_STREQ(cdo_card(barracks), "Rhme Hmkg htow hbla / Rhar - Adts CmdRally / hkee hcas Rhan ACav");
    cdo_kill(blade), cdo_kill(pal);
    T_STREQ(cdo_card(barracks), "Rhme Hmkg Obla Hpal / Rhar htow hbla Adts / hkee hcas Rhan ACav");
    cdo_kill(arch);
    T_STREQ(cdo_card(barracks), "Rhme Hmkg Obla Hpal / Rhar Hamg htow hbla / hkee hcas Rhan Adts");

    /* A research takes its own button off and Cancel holds 3,2. Cancel had no cell left on our full card. */
    cdo_click(&f, barracks, "research", "Rhme");
    T_STREQ(cdo_card(barracks), "Hmkg Obla Hpal Hamg / Rhar htow hbla Adts / hkee hcas Rhan CmdCancel");
    cdo_restore(f);
}

TEST(wc3_card_order, a_hero_being_revived_leaves_its_building_the_cell_for_cancel) {
    cdoFix_t f = cdo_install();
    edict_t *barracks = cdo_make("h000", 0), *pal = cdo_make("Hpal", 300), *arch = cdo_make("Hamg", 400);
    edict_t *king = cdo_make("Hmkg", 500), *blade = cdo_make("Obla", 600);

    cdo_kill(king), cdo_kill(blade), cdo_kill(pal), cdo_kill(arch);
    cdo_revive(&f, barracks, king);
    T_STREQ(cdo_card(barracks), "Rhme Obla Hpal Hamg / Rhar htow hbla Adts / hkee hcas Rhan CmdCancel");
    cdo_restore(f);
}

/* The first building of a type adds its lists to one order for the whole game, which a later type with the same
 * entries follows. h00A lists them the other way round and looks like h008 in 1.29.2 when h008 stood first. */
TEST(wc3_card_order, the_first_type_made_sets_the_order_for_the_next) {
    cdoFix_t f = cdo_install();
    edict_t *first = cdo_make("h008", 0), *second = cdo_make("h00A", 600);
    edict_t *king = cdo_make("Hmkg", 900), *blade = cdo_make("Obla", 1000), *pal = cdo_make("Hpal", 1100);

    cdo_kill(king), cdo_kill(blade), cdo_kill(pal);
    T_STREQ(cdo_card(first), "R000 R001 o000 o001 / Hmkg Obla Hpal o002 / o003 A000 A001 CmdRally");
    T_STREQ(cdo_card(second), "R000 R001 o000 o001 / Hmkg Obla Hpal o002 / o003 A000 A001 CmdRally");
    cdo_restore(f);
}

TEST(wc3_card_order, a_type_made_earlier_and_gone_still_sets_the_order) {
    cdoFix_t f = cdo_install();
    edict_t *first = cdo_make("h00A", 0), *second;

    G_FreeEdict(first);
    second = cdo_make("h008", 600);
    /* h00A lists Rally before its abilities: it keeps 3,1, and the second upgrade and the abilities go around it. */
    T_STREQ(cdo_card(second), "R001 R000 o001 o000 / o003 o002 A001 CmdRally / A000 - - -");
    cdo_restore(f);
}

/* ARal among a type's abilities is Set Rally Point at its place in the list, and one button, not two. */
TEST(wc3_card_order, rally_holds_the_place_its_type_lists_it_at) {
    cdoFix_t f = cdo_install();
    edict_t *listed = cdo_make("h00E", 0);
    T_STREQ(cdo_card(listed), "R000 R001 o000 o001 / o002 o003 A000 CmdRally / A001 - - -");
    cdo_restore(f);
}

TEST(wc3_card_order, rally_no_type_lists_comes_after_the_abilities) {
    cdoFix_t f = cdo_install();
    edict_t *given = cdo_make("h00F", 0);
    T_STREQ(cdo_card(given), "R000 R001 o000 o001 / o002 o003 A000 A001 / CmdRally - - -");
    cdo_restore(f);
}

/* Each dead Hero holds the cell of the slot it took as it became revivable: the cells after it do not close up while
 * it is revived or after it lives, and the next Hero to die takes the gap. Ours stood in entity order and closed up. */
TEST(wc3_card_order, a_dead_hero_keeps_its_slot_until_it_lives_again) {
    cdoFix_t f = cdo_install();
    edict_t *altar = cdo_make("h007", 0), *pal = cdo_make("Hpal", 300), *arch = cdo_make("Hamg", 400);
    edict_t *king = cdo_make("Hmkg", 500), *blade = cdo_make("Obla", 600);

    cdo_kill(king), cdo_kill(blade), cdo_kill(pal);
    T_STREQ(cdo_card(altar), "Hmkg Obla Hpal - / - - - CmdRally / - - - -");
    cdo_revive(&f, altar, king);
    T_STREQ(cdo_card(altar), "- Obla Hpal - / - - - CmdRally / - - - CmdCancel");
    cdo_frames(cdo_alive, king, CDO_REVIVE_MS);
    T_STREQ(cdo_card(altar), "- Obla Hpal - / - - - CmdRally / - - - -");
    cdo_kill(arch);
    T_STREQ(cdo_card(altar), "Hamg Obla Hpal - / - - - CmdRally / - - - -");
    G_FreeEdict(blade);
    T_STREQ(cdo_card(altar), "Hamg - Hpal - / - - - CmdRally / - - - -");
    cdo_restore(f);
}

/* 1.29.2 prints the Hero's level in the number box of its revive button. */
TEST(wc3_card_order, a_revive_button_shows_the_heros_level) {
    cdoFix_t f = cdo_install();
    edict_t *altar = cdo_make("h007", 0), *king = cdo_make("Hmkg", 500);
    gameCommandButton_t buttons[COMMAND_CARD_CELLS];
    uint8_t count;
    int32_t number = -1;

    king->unit_state->hero.level = 3;
    cdo_kill(king);
    count = G_GetCommandButtons(altar, buttons, COMMAND_CARD_CELLS);
    FOR_LOOP(i, count) if (!strncmp(buttons[i].command, "revive:", 7)) number = buttons[i].number;
    T_EQ(number, 3);
    cdo_restore(f);
}

/* Two barracks selected, one of them reviving: the idle one's card with the other's Cancel, which found no cell when it
 * was added to the full card last. */
TEST(wc3_card_order, a_busy_peers_cancel_has_its_cell_on_a_full_card) {
    cdoFix_t f = cdo_install();
    edict_t *idle = cdo_make("h000", 0), *busy = cdo_make("h000", 600), *pal = cdo_make("Hpal", 1000);
    edict_t *arch = cdo_make("Hamg", 1100), *king = cdo_make("Hmkg", 1200), *blade = cdo_make("Obla", 1300);
    gameCommandButton_t buttons[COMMAND_CARD_CELLS];
    uint8_t count;

    cdo_kill(king), cdo_kill(blade), cdo_kill(pal), cdo_kill(arch);
    cdo_revive(&f, busy, king);
    G_SelectEntity(f.client, idle);
    count = G_GetSelectedCommandButtons(f.client, idle, buttons, COMMAND_CARD_CELLS);
    T_STREQ(cdo_text(buttons, count), "Rhme Obla Hpal Hamg / Rhar htow hbla Adts / hkee hcas Rhan CmdCancel");
    cdo_restore(f);
}

/* Neither the order nor the slots are saved: a loaded game makes them anew from its units, in entity order. */
TEST(wc3_card_order, a_loaded_game_makes_the_order_and_the_slots_from_its_units) {
    cdoFix_t f = cdo_install();
    edict_t *building = cdo_make("h008", 0), *altar = cdo_make("h007", 600);
    edict_t *pal = cdo_make("Hpal", 1000), *king = cdo_make("Hmkg", 1100);

    cdo_kill(king), cdo_kill(pal);
    T_STREQ(cdo_card(altar), "Hmkg Hpal - - / - - - CmdRally / - - - -");
    G_ResetCardOrder();
    G_ResetReviveSlots();
    T_STREQ(cdo_card(altar), "Hpal Hmkg - - / - - - CmdRally / - - - -");
    T_STREQ(cdo_card(building), "R000 R001 o000 o001 / Hpal Hmkg o002 o003 / A000 A001 CmdRally -");
    cdo_restore(f);
}

/* Every aura a building lists has its icon on 1.29.2's card. Ours had none of them. */
TEST(wc3_card_order, a_building_shows_the_icon_of_each_aura_it_lists) {
    static cstring_t const auras[] = { "ACav", "ACba", "ACah", "ACat", "ACua", "ACvp", "ACac", "Aakb", "AOae" };
    cdoFix_t f = cdo_install();
    edict_t *building = cdo_make("h00G", 0);
    gameCommandButton_t buttons[COMMAND_CARD_CELLS];
    uint8_t const count = G_GetCommandButtons(building, buttons, COMMAND_CARD_CELLS);
    FOR_LOOP(i, sizeof(auras) / sizeof(*auras)) {
        bool shown = false;
        FOR_LOOP(j, count) shown |= !strcmp(buttons[j].command, auras[i]);
        T_ASSERT(shown);
    }
    cdo_restore(f);
}

#endif
