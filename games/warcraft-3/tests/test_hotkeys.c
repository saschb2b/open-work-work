/* test_hotkeys.c — the Options' Hotkeys page's game knowledge (games/warcraft-3/common/hotkeys.c,
 * docs/games/warcraft-3/hotkey-editor.md): the Grid layout, edits of a CustomKeys.txt text and a unit's cards. The
 * data is a few profile sections in the shape of the retail files, so no archive is read. */
#include <stdlib.h>
#include <string.h>

#include "test.h"
#include "games/warcraft-3/common/hotkeys.h"

static cstring_t const th_data =
    "[Ahar]\nButtonpos=0,1\nUnButtonpos=3,2\n"
    "[Arep]\nButtonpos=0,1\n"
    "[Agyv]\nButtonpos=0,2\n"
    "[CmdCancel]\nButtonpos=3,2\n"
    "[CmdMove]\nButtonpos=0,0\n"
    "[CmdStop]\nButtonpos=1,0\n"
    "[CmdBuildHuman]\nButtonpos=0,2\n"
    "[hbar]\nButtonpos=1,0\n"
    "[AHhb]\nButtonpos=0,2\nResearchbuttonpos=0,0\n"
    "[Rhme]\nButtonpos=1,2\n"
    /* the Strings files, as a later file of the same sections */
    "[Ahar]\nName=Harvest\nTip=|cffffcc00G|rather\nHotkey=G\nUntip=|cffffcc00R|return Resources\nUnhotkey=R\n"
    "[Arep]\nName=Repair\nTip=|cffffcc00R|repair\nHotkey=R\n"
    "[Agyv]\nName=True Sight\n"
    "[CmdCancel]\nTip=Cancel (|cffffcc00ESC|r)\nHotkey=512\n"
    "[CmdMove]\nTip=|cffffcc00M|rove\nHotkey=M\n"
    "[CmdStop]\nTip=|cffffcc00S|rtop\nHotkey=S\n"
    "[CmdBuildHuman]\nTip=|cffffcc00B|ruild Structure\nHotkey=B\n"
    "[hbar]\nName=Barracks\nTip=Build |cffffcc00B|rarracks\nHotkey=B\n"
    "[AHhb]\nName=Holy Light\nResearchhotkey=T\nHotkey=T\n"
    "Researchtip=\"Learn Holy |cffffcc00L|right - [|cffffcc00Level %d|r]\"\n"
    "[Rhme]\nName=Iron Forged Swords\nHotkey=W,W,W\nTip=\"Upgrade to Iron Forged |cffffcc00S|rwords\",\"Upgrade to Steel\"\n";

static stbIniCache_t th_load(cstring_t text) {
    stbIniCache_t ini = { 0 };
    T_ASSERT(Stb_IniCacheLoadBuffer(&ini, text));
    return ini;
}

TEST(hotkeys, grid_key_is_qwer_asdf_zxcv_by_row) {
    T_EQ(Hotkeys_GridKey(0), 'Q');
    T_EQ(Hotkeys_GridKey(3), 'R');
    T_EQ(Hotkeys_GridKey(5), 'S');
    T_EQ(Hotkeys_GridKey(8), 'Z');
    T_EQ(Hotkeys_GridKey(11), 'V');
    T_EQ(Hotkeys_GridKey(12), 0);
    T_EQ(Hotkeys_GridKey(-1), 0);
}

/* Every button with a key gets its cell's letter, in its tooltip too; Esc and buttons without a key keep theirs. */
TEST(hotkeys, grid_gives_every_button_its_cells_letter) {
    stbIniCache_t data = th_load(th_data), grid = { 0 };
    char *text = Hotkeys_Grid(&data);
    T_NOT_NULL(text);
    T_ASSERT(text && !strncmp(text, HOTKEYS_MARK "Grid\n", strlen(HOTKEYS_MARK "Grid\n")));
    T_ASSERT(Stb_IniCacheLoadBuffer(&grid, text));
    T_STREQ(Stb_IniCacheFind(&grid, "Ahar", "Hotkey"), "A");
    T_STREQ(Stb_IniCacheFind(&grid, "Ahar", "Unhotkey"), "V");
    T_STREQ(Stb_IniCacheFind(&grid, "Ahar", "Tip"), "Gather (|cffffcc00A|r)");
    T_STREQ(Stb_IniCacheFind(&grid, "Ahar", "Untip"), "Return Resources (|cffffcc00V|r)");
    T_STREQ(Stb_IniCacheFind(&grid, "CmdMove", "Hotkey"), "Q");
    T_STREQ(Stb_IniCacheFind(&grid, "AHhb", "Researchhotkey"), "Q");
    T_STREQ(Stb_IniCacheFind(&grid, "AHhb", "Hotkey"), "Z");
    T_STREQ(Stb_IniCacheFind(&grid, "AHhb", "Researchtip"),
            "\"Learn Holy Light - [|cffffcc00Level %d|r] (|cffffcc00Q|r)\"");
    T_STREQ(Stb_IniCacheFind(&grid, "Rhme", "Hotkey"), "X,X,X");
    T_STREQ(Stb_IniCacheFind(&grid, "Rhme", "Tip"),
            "\"Upgrade to Iron Forged Swords (|cffffcc00X|r)\",\"Upgrade to Steel (|cffffcc00X|r)\"");
    T_NULL(Stb_IniCacheFind(&grid, "CmdCancel", "Hotkey"));
    T_NULL(Stb_IniCacheFind(&grid, "Agyv", "Hotkey"));
    free(text);
    Stb_IniCacheFree(&grid);
    Stb_IniCacheFree(&data);
}

/* One key of a CustomKeys.txt text: replaced where the section has it, else added to the section, else a new section;
 * the rest of the text is kept as the player wrote it. */
TEST(hotkeys, set_replaces_adds_or_appends_one_key) {
    cstring_t text = "// mine\n[hpea]\nhotkey=P\nTip=Peasant\n\n[Amil]\nTip=Call\n";
    char *a = Hotkeys_Set(text, "hpea", "Hotkey", "K"), *b = Hotkeys_Set(a, "Amil", "Hotkey", "C"),
         *c = Hotkeys_Set(b, "Rhme", "Hotkey", "W"), *d = Hotkeys_Set("", "hfoo", "Hotkey", "F");
    T_STREQ(a, "// mine\n[hpea]\nhotkey=K\nTip=Peasant\n\n[Amil]\nTip=Call\n");
    T_STREQ(b, "// mine\n[hpea]\nhotkey=K\nTip=Peasant\n\n[Amil]\nHotkey=C\nTip=Call\n");
    T_STREQ(c, "// mine\n[hpea]\nhotkey=K\nTip=Peasant\n\n[Amil]\nHotkey=C\nTip=Call\n\n[Rhme]\nHotkey=W\n");
    T_STREQ(d, "[hfoo]\nHotkey=F\n");
    free(a), free(b), free(c), free(d);
}

TEST(hotkeys, tip_marks_the_new_key) {
    char *a = Hotkeys_Tip("Train |cffffcc00F|rootman", 'Q'), *b = Hotkeys_Tip("\"One |cffffcc00O|r\",\"Two\"", 'W');
    T_STREQ(a, "Train Footman (|cffffcc00Q|r)");
    T_STREQ(b, "\"One O (|cffffcc00W|r)\",\"Two (|cffffcc00W|r)\"");
    free(a), free(b);
}

/* Most level lists of the data have no quotes (99 of 1.29.2's tooltips: every hero ability, the upgrades): each level
 * ends in the new key, not only the last; a comma inside quotes is text. */
TEST(hotkeys, tip_marks_the_new_key_on_every_level_of_a_list_without_quotes) {
    char *a = Hotkeys_Tip("|cffffcc00B|rlink - [|cffffcc00Level 1|r],|cffffcc00B|rlink - [|cffffcc00Level 2|r]", 'Q');
    char *b = Hotkeys_Tip("\"Root, now\",Two", 'W');
    T_STREQ(a, "Blink - [|cffffcc00Level 1|r] (|cffffcc00Q|r),Blink - [|cffffcc00Level 2|r] (|cffffcc00Q|r)");
    T_STREQ(b, "\"Root, now (|cffffcc00W|r)\",Two (|cffffcc00W|r)");
    free(a), free(b);
}

/* An upgrade's Name is a list too, one for each level: the page's notes name the first, not the whole list. */
TEST(hotkeys, an_upgrade_is_named_after_its_first_level) {
    stbIniCache_t data = th_load("[Rhme]\nName=Iron Forged Swords,Steel Forged Swords,Mithril Forged Swords\n"
                                 "[Rhra]\nTip=Upgrade to Black |cffffcc00G|runpowder,Upgrade to Refined Gunpowder\n"
                                 "[Rhan]\nName=\"Swords, of a kind\",\"Other\"\n");
    hotkeysUnit_t const in = { .data = &data };
    char name[64];
    Hotkeys_Name(&in, "Rhme", name, sizeof(name));
    T_STREQ(name, "Iron Forged Swords");
    Hotkeys_Name(&in, "Rhra", name, sizeof(name));
    T_STREQ(name, "Upgrade to Black Gunpowder");
    Hotkeys_Name(&in, "Rhan", name, sizeof(name));
    T_STREQ(name, "Swords, of a kind");
    Stb_IniCacheFree(&data);
}

/* A worker's command card: the commands, then its abilities; Repair names Gather's cell and takes the next free one,
 * as on the game's card. Its build menu holds what it builds, beside the menu's Cancel. */
TEST(hotkeys, a_units_cards_as_the_data_lays_them_out) {
    stbIniCache_t data = th_load(th_data);
    hotkeysUnit_t const in = { .data = &data, .unit = "hpea", .abilities = "Ahar,Arep,Agyv", .build = "hbar",
                               .cmdbuild = "CmdBuildHuman" };
    hotkeysButton_t card[HOTKEYS_MAX_BUTTONS];
    uint32_t n = Hotkeys_Card(&in, HOTKEYS_CARD_COMMANDS, card);
    T_EQ(n, 5u); /* CmdMove, CmdStop, CmdBuildHuman, Ahar, Arep; True Sight is passive, with no key to bind */
    T_STREQ(card[0].section, "CmdMove");
    T_EQ(card[0].cell, 0);
    T_STREQ(card[2].section, "CmdBuildHuman");
    T_EQ(card[2].cell, 8);
    T_STREQ(card[3].section, "Ahar");
    T_EQ(card[3].cell, 4);
    T_STREQ(card[4].section, "Arep");
    T_EQ(card[4].cell, 5);
    T_EQ(Hotkeys_Card(&in, HOTKEYS_CARD_LEARN, card), 0u);
    n = Hotkeys_Card(&in, HOTKEYS_CARD_BUILD, card);
    T_EQ(n, 1u);
    T_STREQ(card[0].section, "hbar");
    T_EQ(card[0].cell, 1);
    Stb_IniCacheFree(&data);
}

/* A producer's buttons on one cell: its research keeps it, then what it trains, its upgrade and last its ability, as on
 * the game's card (#3239). The ability used to come first. */
TEST(hotkeys, a_producers_lists_take_their_cells_before_its_abilities) {
    static cstring_t const want[] = { "R000", "h001", "h002", "A000" };
    stbIniCache_t data = th_load("[h000]\nTrains=h001\nResearches=R000\nUpgrade=h002\n"
                                 "[R000]\nButtonpos=0,0\nHotkey=A\n[h001]\nButtonpos=0,0\nHotkey=B\n"
                                 "[h002]\nButtonpos=0,0\nHotkey=C\n[A000]\nButtonpos=0,0\nHotkey=D\n");
    hotkeysUnit_t const in = { .data = &data, .unit = "h000", .abilities = "A000", .building = true };
    hotkeysButton_t card[HOTKEYS_MAX_BUTTONS];
    uint32_t const n = Hotkeys_Card(&in, HOTKEYS_CARD_COMMANDS, card);
    T_EQ(n, 4u);
    FOR_LOOP(i, MIN(n, 4u)) {
        T_STREQ(card[i].section, want[i]);
        T_EQ(card[i].cell, (int32_t)i);
    }
    Stb_IniCacheFree(&data);
}

/* An Ancient of War's clash in short: its research and Eat Tree name 0,2, and Uproot 3,2. The rooted card, which has no
 * Eat Tree, shows research and Uproot in their own cells, so Eat Tree takes one that is left. */
TEST(hotkeys, eat_tree_leaves_an_ancients_rooted_buttons_their_cells) {
    static struct { cstring_t code; int32_t cell; } const want[] = {
        { "R000", 8 }, { "R001", 9 }, { "R002", 10 }, { "Aro1", 11 }, { "Aeat", 7 },
    };
    stbIniCache_t data = th_load("[e000]\nResearches=R000,R001,R002\n"
                                 "[R000]\nButtonpos=0,2\nHotkey=M\n[R001]\nButtonpos=1,2\nHotkey=G\n"
                                 "[R002]\nButtonpos=2,2\nHotkey=P\n[Aeat]\nButtonpos=0,2\nHotkey=E\n"
                                 "[Aro1]\nButtonpos=3,2\nHotkey=R\n");
    hotkeysUnit_t const in = { .data = &data, .unit = "e000", .abilities = "Aeat,Aro1", .building = true };
    hotkeysButton_t card[HOTKEYS_MAX_BUTTONS];
    uint32_t const n = Hotkeys_Card(&in, HOTKEYS_CARD_COMMANDS, card);
    T_EQ(n, 5u);
    FOR_LOOP(i, MIN(n, 5u)) {
        T_STREQ(card[i].section, want[i].code);
        T_EQ(card[i].cell, want[i].cell);
    }
    Stb_IniCacheFree(&data);
}

/* A hero's learn card uses each hero ability's research keys. */
TEST(hotkeys, a_heros_learn_card_uses_the_research_keys) {
    stbIniCache_t data = th_load(th_data);
    hotkeysUnit_t const in = { .data = &data, .unit = "Hpal", .heroabil = "AHhb" };
    hotkeysButton_t card[HOTKEYS_MAX_BUTTONS];
    T_EQ(Hotkeys_Card(&in, HOTKEYS_CARD_LEARN, card), 1u);
    T_STREQ(card[0].keys->hotkey, "Researchhotkey");
    T_EQ(card[0].cell, 0);
    Stb_IniCacheFree(&data);
}

/* A key two buttons of one card share is a conflict, the player's file before the data; the other button is named. */
TEST(hotkeys, a_key_two_buttons_share_is_a_conflict) {
    stbIniCache_t data = th_load(th_data), custom = th_load("[Arep]\nHotkey=M\n");
    hotkeysUnit_t in = { .data = &data, .unit = "hpea", .abilities = "Ahar,Arep" };
    hotkeysButton_t card[HOTKEYS_MAX_BUTTONS];
    char name[64];
    uint32_t n = Hotkeys_Card(&in, HOTKEYS_CARD_COMMANDS, card);
    T_EQ(n, 4u);
    T_STREQ(card[3].section, "Arep");
    T_EQ(Hotkeys_Conflict(&in, card, n, 3), -1);
    in.custom = &custom;
    T_EQ(Hotkeys_Conflict(&in, card, n, 3), 0);
    Hotkeys_Name(&in, card[0].section, name, sizeof(name));
    T_STREQ(name, "Move");
    Hotkeys_Name(&in, "Arep", name, sizeof(name));
    T_STREQ(name, "Repair");
    Stb_IniCacheFree(&custom);
    Stb_IniCacheFree(&data);
}

/* Rebinding one button sets every level of its key and rewrites its tooltip from the data's, not from the file's. */
TEST(hotkeys, bind_sets_every_level_and_the_tip) {
    stbIniCache_t data = th_load(th_data);
    char *a = Hotkeys_Bind("", &data, "Rhme", &hotkeys_keys[0], 'K');
    char *b = Hotkeys_Bind(a, &data, "Rhme", &hotkeys_keys[0], 'J');
    /* a key the section lacks goes below its header, so the tooltip set second stands first */
    T_STREQ(b, "[Rhme]\nTip=\"Upgrade to Iron Forged Swords (|cffffcc00J|r)\",\"Upgrade to Steel (|cffffcc00J|r)\"\n"
               "Hotkey=J,J,J\n");
    free(a), free(b);
    Stb_IniCacheFree(&data);
}

TEST(hotkeys, the_layout_a_file_holds) {
    T_EQ(Hotkeys_LayoutOf(HOTKEYS_MARK "Grid\n[CmdMove]\nHotkey=Q\n", true), HOTKEYS_GRID);
    T_EQ(Hotkeys_LayoutOf(HOTKEYS_MARK "Grid\n[CmdMove]\nHotkey=Q\n", false), HOTKEYS_CLASSIC);
    T_EQ(Hotkeys_LayoutOf(HOTKEYS_MARK "Custom\n", true), HOTKEYS_CUSTOM);
    T_EQ(Hotkeys_LayoutOf("[hpea]\nHotkey=P\n", true), HOTKEYS_CUSTOM);
    T_EQ(Hotkeys_LayoutOf(NULL, true), HOTKEYS_CUSTOM);
}
