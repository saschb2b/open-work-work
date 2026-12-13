#ifdef BZ_TESTS
/* #988. Entering a cheat shows the player's confirmation without adding an F12 entry. */
#include "test.h"
#include "../g_local.h"
#include "../hud/hud_local.h"

void setup_test_world(void);

TEST(wc3_message_log_cheats, both_toggle_confirmations_leave_game_text_alone) {
    setup_test_world();
    mapInfo_t const *saved = level.mapinfo;
    level.mapinfo = NULL;
    edict_t *ent = G_GetPlayerEntityByNumber(0);
    gameClient_t *client = ent->client;
    client->connected = true;
    client->ps.name = "Host";
    client->chat.to = CHAT_TO_UNSET;
    client->chat_cheats = 0;
    memset(&client->message_log, 0, sizeof(client->message_log));
    T_ASSERT(G_IsSinglePlayer());

    G_ClientCommand(ent, 2, (cstring_t[]){ "say", "warpten" });
    T_NOT_NULL(strstr(client->message.lines[0].text, "Fixture Cheat enabled!"));
    T_STREQ(UI_MessageLogText(client), "");

    UI_ShowText(ent, &MAKE(vec2_t, 0, 0), "Quest updated", 5.0f);
    G_ClientCommand(ent, 2, (cstring_t[]){ "say", "warpten" });
    T_NOT_NULL(strstr(client->message.lines[0].text, "Fixture Cheat disabled!"));
    T_STREQ(UI_MessageLogText(client), "Quest updated");
    level.mapinfo = saved;
}
#endif
