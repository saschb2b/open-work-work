#ifdef BZ_TESTS
/* A script writes a text of its map as the text's code in war3map.wts. World Editor puts StringIdentity("TRIGSTR_1854")
 * where a text is joined with something else, and GetLocalizedString knew the game's own texts only, so the joined text
 * kept the code and six stock scenario maps showed it (issue #3472). Which natives take a code for its text, how the
 * number is read and what an unknown one gives are 1.29.2's (docs/games/warcraft-3/trigger-strings.md). */
#include "t_utils.h"

/* The map's texts for one test, in front of whatever the loaded map has. */
static mapTrigStr_t mtc_texts[4];
static mapTrigStr_t *mtc_before;

static void mtc_begin(void) {
    static cstring_t const texts[] = { "Wave ", "-start", "Creeps", "Kill the |cffff0000spiders|r!" };
    mapInfo_t *info = (mapInfo_t *)level.mapinfo;

    memset(mtc_texts, 0, sizeof(mtc_texts));
    FOR_LOOP(i, sizeof(texts) / sizeof(*texts)) {
        mtc_texts[i].id = i + 1;
        strlcpy(mtc_texts[i].text, texts[i], sizeof(mtc_texts[i].text));
        mtc_texts[i].next = i + 1 < sizeof(texts) / sizeof(*texts) ? &mtc_texts[i + 1] : NULL;
    }
    mtc_before = info->strings;
    info->strings = mtc_texts;
}

static void mtc_end(void) { ((mapInfo_t *)level.mapinfo)->strings = mtc_before; }

/* One expression a script, so that the first wrong one does not hide the rest. */
static bool mtc_holds(cstring_t expression) {
    char script[512];

    snprintf(script, sizeof(script),
             "function main takes nothing returns nothing\n"
             "  call BJassAssert(%s, \"a map's text\")\n"
             "endfunction\n", expression);
    return run_test_jass(script) && !jass_rterror_pending(level.vm);
}

TEST(wc3_map_text_codes, a_script_reads_the_maps_text_for_its_code) {
    static cstring_t const expressions[] = {
        "GetLocalizedString(\"TRIGSTR_001\") == \"Wave \"",
        "GetLocalizedString(\"TRIGSTR_1\") == \"Wave \"",
        "GetLocalizedString(\"TRIGSTR_001\") + \"7\" == \"Wave 7\"",
        /* Bomber Command joins its codes before it hands them on: the number ends at the first other letter. */
        "GetLocalizedString(\"TRIGSTR_001\" + \" x\") == \"Wave \"",
        "GetLocalizedString(\"TRIGSTR_001TRIGSTR_002\") == \"Wave \"",
        "GetLocalizedString(\"TRIGSTR_99999\") == \"\"",
        "StringLength(\"TRIGSTR_001\") == 5",
        "StringLength(\"TRIGSTR_99999\") == 0",
        "StringCase(\"TRIGSTR_003\", true) == \"CREEPS\"",
        "StringCase(\"TRIGSTR_99999\", true) == null",
        /* These two take what the script wrote. */
        "SubString(\"TRIGSTR_001\", 0, 7) == \"TRIGSTR\"",
        "StringHash(\"TRIGSTR_001\") != StringHash(\"Wave \")",
        /* No code, though it begins like one. */
        "GetLocalizedString(\"TRIGSTR\") == \"TRIGSTR\"",
        "GetLocalizedString(\"trigstr_001\") == \"trigstr_001\"",
    };

    mtc_begin();
    FOR_LOOP(i, sizeof(expressions) / sizeof(*expressions)) T_ASSERT(mtc_holds(expressions[i]));
    mtc_end();
}

/* A Player named by the map's text, as tower defenses name their computer: a line that joins the name showed the code. */
TEST(wc3_map_text_codes, a_name_from_the_maps_texts_joins_as_that_text) {
    mtc_begin();
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  call SetPlayerName(Player(11), \"TRIGSTR_003\")\n"
        "  call BJassAssert(GetPlayerName(Player(11)) + \" win\" == \"Creeps win\", \"the name\")\n"
        "  call SetMapName(\"TRIGSTR_001\")\n"
        "  call SetMapDescription(\"TRIGSTR_004\")\n"
        "endfunction\n"));
    T_ASSERT(!jass_rterror_pending(level.vm));
    T_STREQ(level.setup.name, "Wave ");
    T_STREQ(level.setup.description, "Kill the |cffff0000spiders|r!");
    mtc_end();
}

TEST(wc3_map_text_codes, a_chat_command_from_the_maps_texts_is_heard) {
    game.clients[0].connected = true;
    mtc_begin();
    T_ASSERT(run_test_jass(
        "function heard takes nothing returns nothing\n"
        "  call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, StringLength(GetEventPlayerChatStringMatched()))\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local trigger t = CreateTrigger()\n"
        "  call TriggerRegisterPlayerChatEvent(t, Player(0), \"TRIGSTR_002\", true)\n"
        "  call TriggerAddAction(t, function heard)\n"
        "endfunction\n"));
    G_PlayerChat(G_GetPlayerEntityByNumber(0), "-start", false);
    jass_runevents(level.vm);
    T_EQ(game.clients[0].ps.stats[PLAYERSTATE_RESOURCE_GOLD], 6);
    mtc_end();
}

/* What a message shows of a code that something follows is the map's text alone, as in 1.29.2. */
TEST(wc3_map_text_codes, a_message_never_shows_a_code) {
    mtc_begin();
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  call DisplayTimedTextToPlayer(Player(0), 0, 0, 10, \"TRIGSTR_003\" + \" 7\")\n"
        "  call DisplayTimedTextToPlayer(Player(0), 0, 0, 10, GetLocalizedString(\"TRIGSTR_001\") + \"7\")\n"
        "endfunction\n"));
    T_STREQ(game.clients[0].message.lines[1].text, "Creeps");
    T_STREQ(game.clients[0].message.lines[0].text, "Wave 7");
    mtc_end();
}
#endif
