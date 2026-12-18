#ifdef BZ_TESTS
/*
 * t_chat_map_reset.c — fresh map loads must clear all per-player and global chat/message-log state (#2781):
 * client->message_log (F12 Message Log / Chat History), client->message (timed/permanent on-screen messages),
 * client->chat (selected chat target), live chat lines, and g_chat_text/g_chat_match (JASS event strings).
 */
#include "test.h"
#include "../g_local.h"
#include "../hud/chat_lines.h"
#include "../hud/hud_local.h"

void setup_test_world(void);
void G_SpawnEntities(cstring_t map_path, mapLoadYield_t yield);

static void cmr_yield(void) {}

TEST(wc3_chat_map_reset, fresh_map_clears_message_log_messages_chat_target_and_event_strings) {
    setup_test_world();
    edict_t *p0 = &g_edicts[0];
    gameClient_t *gc = p0->client;
    T_NOT_NULL(gc);

    /* Populate every chat / message-log channel as if from a completed previous match. */
    gc->connected = true;
    UI_MessageLogAppend(p0, "Old match log entry");
    UI_ShowText(p0, &MAKE(vec2_t, 0, 0), "Old permanent map notice", 0.0f);
    UI_ShowChatLine(p0, "Old live chat line", true);
    gc->chat.to = CHAT_TO_PLAYER;
    gc->chat.player = 2;
    strlcpy(g_chat_text, "old player chat", sizeof(g_chat_text));
    strlcpy(g_chat_match, "old match", sizeof(g_chat_match));

    T_ASSERT(gc->message_log.count > 0);
    T_ASSERT(gc->message.lines[0].inuse);
    T_STREQ(UI_TestChatLine(gc, 0), "Old live chat line");
    T_EQ(gc->chat.to, CHAT_TO_PLAYER);
    T_STREQ(g_chat_text, "old player chat");
    T_STREQ(g_chat_match, "old match");

    /* Spawn a fresh map in the same game module instance (without unloading game.dll). */
    G_SpawnEntities("", cmr_yield);

    T_EQ(gc->message_log.count, 0u);
    T_STREQ(UI_MessageLogText(gc), "");
    T_ASSERT(!gc->message.lines[0].inuse);
    T_STREQ(UI_TestChatLine(gc, 0), "");
    T_EQ(gc->chat.to, CHAT_TO_UNSET);
    T_EQ(gc->chat.player, 0u);
    T_STREQ(g_chat_text, "");
    T_STREQ(g_chat_match, "");
}
#endif
