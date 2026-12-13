#ifdef BZ_TESTS
/*
 * t_message_log_spacing.c — the Message Log puts its entries on consecutive lines, no blank line between them (#814).
 * Measured 2026-12-13 in 1.29.2 (probe ml2: four DisplayTextToPlayer lines, one wrapping, one with a |n inside, then
 * F12 at 800x600): each entry starts on the line after the last one's end (docs/games/warcraft-3/chat.md).
 */
#include "test.h"
#include "../g_local.h"
#include "../hud/hud_local.h"

void setup_test_world(void);

TEST(wc3_message_log_spacing, entries_follow_on_the_next_line) {
    gameClient_t *client = game.clients;
    setup_test_world();
    memset(&client->message_log, 0, sizeof(client->message_log));
    UI_MessageLogAppend(G_GetPlayerEntityByNumber(0), "Entry one: short.");
    UI_MessageLogAppend(G_GetPlayerEntityByNumber(0), "Entry three: first line|nEntry three: second line");
    UI_MessageLogAppend(G_GetPlayerEntityByNumber(0), "Entry four: short.");
    T_STREQ(UI_MessageLogText(client),
            "Entry one: short.|nEntry three: first line|nEntry three: second line|nEntry four: short.");
    memset(&client->message_log, 0, sizeof(client->message_log));
}

#endif
