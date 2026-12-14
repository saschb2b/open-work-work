#ifdef BZ_TESTS
/* A text addressed to one player whose words differ per machine. Retail runs DisplayTextToPlayer(Player(0), ...) on
 * every machine and only Player 0's own machine shows it, with its own words: a probe map printing
 * GetCameraField(...) this way to Player(0) showed one line. The VM runs a native given a per-player value once per
 * player, in that player's context, and every one of those runs showed the text to Player 0: seven identical lines on
 * the probe, and Element TD 3.0's per-player setup messages repeated. See
 * docs/games/warcraft-3/jass-local-player.md. */
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "jass/jass.h"
#include <string.h>

bool run_test_jass(cstring_t src);

/* The messages one player's machine shows, oldest first, joined with '|' for one comparison. */
static cstring_t dtl_messages(uint32_t number) {
    static char text[1024];
    messageLog_t const *log = &game.clients[number].message_log;
    text[0] = '\0';
    FOR_LOOP(i, log->count) {
        if (i) strncat(text, "|", sizeof(text) - strlen(text) - 1);
        strncat(text, log->entries[(log->first + i) % WC3_MESSAGE_LOG_MAX_ENTRIES], sizeof(text) - strlen(text) - 1);
    }
    return text;
}

TEST(wc3_display_text_lanes, a_per_player_text_to_one_player_shows_once_with_its_words) {
    FOR_LOOP(i, MAX_PLAYERS) game.clients[i].message_log.count = 0;
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "    local string s = \"mine \" + I2S(GetPlayerId(GetLocalPlayer()))\n"
        "    call DisplayTextToPlayer(Player(0), 0, 0, s)\n"
        "    call DisplayTimedTextToPlayer(Player(1), 0, 0, 10, \"timed \" + s)\n"
        "    if GetLocalPlayer() == Player(2) then\n"
        "        call DisplayTextToPlayer(Player(0), 0, 0, \"not on 0's machine\")\n"
        "    endif\n"
        "    call DisplayTextToPlayer(Player(3), 0, 0, \"shared\")\n"
        "endfunction\n"));
    T_STREQ(dtl_messages(0), "mine 0");
    T_STREQ(dtl_messages(1), "timed mine 1");
    T_STREQ(dtl_messages(2), "");
    T_STREQ(dtl_messages(3), "shared");
    T_NULL(currentplayer);
}
#endif
