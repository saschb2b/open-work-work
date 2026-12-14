/*
 * g_test_map.c - the switches the editor's Test Map starts the game with (games/warcraft-3/common/w3_testmap.h,
 * docs/editor/test-map-options.md), as World Editor's AI Editor Test Configuration sets a test game: each slot's
 * Control and Race, Disable Fog of War and Disable Victory/Defeat. A game without them plays as before.
 */
#include "g_local.h"
#include "jass/jass.h"
#include "games/warcraft-3/common/w3_testmap.h"

/* One word of W3_TEST_PLAYERS: its control and its race. */
typedef struct {
    w3TestControl_t control;
    playerRace_t race;
} testSlot_t;

static bool G_TestMapOn(cstring_t name) { return atoi(gi.CvarString(name, "0")) != 0; }

/* The words of text into out, by map player; how many, 0 when a word is not a control letter and a race digit or the
 * slots hold not exactly one user (logged). */
static uint32_t G_TestMapParse(cstring_t text, testSlot_t out[MAX_PLAYERS]) {
    uint32_t count = 0, users = 0;
    for (cstring_t p = text; *p && count < MAX_PLAYERS; count++) {
        cstring_t const letter = strchr(W3_TEST_CONTROLS, p[0]);
        if (!p[0] || !letter || p[1] < '0' + kPlayerRaceNone || p[1] > '0' + kPlayerRaceNightElf || (p[2] && p[2] != ',')) {
            fprintf(stderr, "WC3: %s \"%s\": word %u is no control (%s) and race (0..4); Test Map's own seating plays\n",
                    W3_TEST_PLAYERS, text, (unsigned)count + 1, W3_TEST_CONTROLS);
            return 0;
        }
        out[count] = (testSlot_t){ (w3TestControl_t)(letter - W3_TEST_CONTROLS), (playerRace_t)(p[1] - '0') };
        users += out[count].control == W3_TEST_USER;
        p += p[2] ? 3 : 2;
    }
    if (users != 1) {
        fprintf(stderr, "WC3: %s \"%s\" names %u users, not one; Test Map's own seating plays\n", W3_TEST_PLAYERS, text,
                (unsigned)users);
        return 0;
    }
    return count;
}

bool G_TestMapPlayers(mapInfo_t *info) {
    testSlot_t slots[MAX_PLAYERS];
    cstring_t const text = gi.CvarString(W3_TEST_PLAYERS, "");
    uint32_t const count = *text ? G_TestMapParse(text, slots) : 0;
    if (!count) return false;
    FOR_LOOP(i, MAX_PLAYERS) {
        mapPlayer_t *player = info->players + i;
        bool const seat = player->playerType == kPlayerTypeHuman || player->playerType == kPlayerTypeComputer;
        if (!player->used || !seat) continue;
        /* a slot past the words is left out, so no User slot of the map's stays to take the user's place */
        testSlot_t const s = i < count ? slots[i] : (testSlot_t){ W3_TEST_NONE, kPlayerRaceNone };
        static playerType_t const types[W3_TEST_CONTROL_COUNT] = { kPlayerTypeNone, kPlayerTypeComputer, kPlayerTypeHuman };
        player->playerType = types[s.control], player->playerRace = s.race;
        player->directOpponent = s.control == W3_TEST_COMPUTER; /* its JASS control and name are a computer's */
    }
    return true;
}

void G_TestMapStart(void) {
    bool const reveal = G_TestMapOn(W3_TEST_REVEAL), novicdef = G_TestMapOn(W3_TEST_NOVICDEF);
    FOR_LOOP(i, MAX_PLAYERS) {
        gameClient_t *client = game.clients + i;
        if (!client->mapplayer || client->mapplayer->playerType != kPlayerTypeHuman) continue;
        if (reveal) G_SeeAll(client, true);
        if (novicdef) client->chat_cheats |= CHAT_CHEAT_NO_VICTORY | CHAT_CHEAT_NO_DEFEAT;
    }
}

bool G_TestMapTextLine(char *out, size_t size, cstring_t text, cstring_t func) {
    if (!G_TestMapOn(W3_TEST_LOG)) return false;
    cstring_t const shown = G_LevelString(text) ? G_LevelString(text) : text;
    int const n = func ? snprintf(out, size, W3_TEST_TEXT "%s (in %s)", shown, func) : snprintf(out, size, W3_TEST_TEXT "%s", shown);
    for (char *c = out; *c; c++)
        if (*c == '\n' || *c == '\r') *c = ' '; /* one text, one line: the editor reads the log by lines */
    return n >= 0;
}

void G_TestMapText(jass_t *j, cstring_t text) {
    char line[512];
    if (text && G_TestMapTextLine(line, sizeof(line), text, jass_currentfunctionname(j))) fprintf(stderr, "%s\n", line);
}
