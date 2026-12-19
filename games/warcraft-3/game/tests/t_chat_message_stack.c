#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"
#include "../hud/chat_lines.h"
#include "../hud/hud_parts.h"

bool run_test_jass(cstring_t src);

static char cms_profile[] = "CustomProfile";
static struct {
    char text[20][128];
    uint8_t alpha[20];
    uiFramePoint_t bottom[20];
    uint32_t number[20];
    int32_t chat_left;
    uint32_t count;
} cms_written;

static edict_t *cms_seat(void) {
    reset_entities();
    setup_test_world();
    edict_t *ent = G_GetPlayerEntityByNumber(0);
    ent->client->ps.name = cms_profile;
    ent->client->ps.client_ui_state = CLIENT_UI_GAME;
    ent->client->connected = true;
    ent->client->chat.to = CHAT_TO_ALL;
    level.mapinfo = NULL;
    level.time = 100;
    UI_LoadHudMessage();
    return ent;
}

static void cms_say(edict_t *ent, cstring_t text) {
    G_ClientCommand(ent, 2, (cstring_t[]){ "say_all", text });
}

static void cms_write(pfWriteType_t type, void const *value) {
    uiFrame_t const *frame = value;

    if (type != PF_UIFRAME || !frame) return;
    if (frame->flags.type == FT_FRAME && frame->points.x[FPP_MIN].used)
        cms_written.chat_left = frame->points.x[FPP_MIN].offset;
    if (frame->flags.type != FT_TEXT ||
        !frame->text || cms_written.count >= sizeof(cms_written.text) / sizeof(*cms_written.text)) return;
    uint32_t const i = cms_written.count++;
    snprintf(cms_written.text[i], sizeof(cms_written.text[i]), "%s", frame->text);
    cms_written.alpha[i] = frame->color.a;
    cms_written.bottom[i] = frame->points.y[FPP_MAX];
    cms_written.number[i] = frame->number;
}

static void cms_unicast(edict_t *ent) { (void)ent; }

static void cms_capture(edict_t *ent, void (*write_layout)(edict_t *)) {
    __typeof__(gi.Write) old_write = gi.Write;
    __typeof__(gi.unicast) old_unicast = gi.unicast;
    memset(&cms_written, 0, sizeof(cms_written));
    gi.Write = cms_write;
    gi.unicast = cms_unicast;
    write_layout(ent);
    gi.Write = old_write;
    gi.unicast = old_unicast;
}

static void cms_clear_text_from_script(void) {
    T_ASSERT(run_test_jass("function main takes nothing returns nothing\n"
                           "  call ClearTextMessages()\n"
                           "endfunction\n"));
}

TEST(wc3_chat_message_stack, game_text_and_chat_use_independent_layouts_and_clear) {
    edict_t *ent = cms_seat();

    cms_say(ent, "First");
    UI_ShowText(ent, &MAKE(vec2_t, 0.3f, 0.1f), "Map text", 4);
    cms_say(ent, "Second");
    cms_capture(ent, WriteStoredMessageLayer);
    T_EQ(cms_written.count, 3);
    T_STREQ(cms_written.text[0], "Map text");
    T_ASSERT(strstr(cms_written.text[1], "CustomProfile|r: Second"));
    T_ASSERT(strstr(cms_written.text[2], "CustomProfile|r: First"));
    T_STREQ(UI_MessageLogText(ent->client), "Map text");
    T_FEQ(ent->client->message.position.x, 0.3f, 0.001f);
    cms_clear_text_from_script();
    cms_capture(ent, WriteStoredMessageLayer);
    T_EQ(cms_written.count, 2);
    T_ASSERT(strstr(cms_written.text[0], "CustomProfile|r: Second"));
    T_ASSERT(strstr(cms_written.text[1], "CustomProfile|r: First"));
    T_EQ(cms_written.chat_left, (int16_t)(0.00625f * UI_FRAMEPOINT_SCALE));
    T_EQ(cms_written.bottom[0].targetPos, FPP_MAX);
    T_EQ(cms_written.bottom[1].relativeTo, cms_written.number[0]);
    T_EQ(cms_written.bottom[1].targetPos, FPP_MIN);
    T_STREQ(UI_MessageLogText(ent->client), "Map text");
}

TEST(wc3_chat_message_stack, chat_stays_visible_when_game_text_fades_and_ages_during_pause) {
    edict_t *ent = cms_seat();
    gameClient_t *client = ent->client;

    UI_ShowText(ent, NULL, "Map text", 4);
    cms_say(ent, "One");
    level.time = 5600;
    UI_FadeTextMessages(client);
    cms_capture(ent, WriteStoredMessageLayer);
    T_EQ(cms_written.count, 2);
    T_STREQ(cms_written.text[0], "Map text");
    T_EQ(cms_written.alpha[0], 127);
    T_EQ(cms_written.alpha[1], 255);
    T_ASSERT(UI_AgeTextMessages(client, 6000));
    cms_capture(ent, WriteStoredMessageLayer);
    T_EQ(cms_written.alpha[0], 0);
    T_EQ(cms_written.alpha[1], 127);
    T_ASSERT(UI_AgeTextMessages(client, 3000));
    cms_capture(ent, WriteStoredMessageLayer);
    T_EQ(cms_written.count, 1);
    T_STREQ(cms_written.text[0], "Map text");
}

TEST(wc3_chat_message_stack, active_transmission_keeps_its_message_and_chat) {
    edict_t *ent = cms_seat();

    UI_ShowText(ent, NULL, "Map text", 4);
    ent->client->ps.texts[PLAYERTEXT_DIALOGUE] = "Transmission";
    UI_ShowTransmissionText(ent, 3);
    cms_say(ent, "Here");
    cms_capture(ent, UI_WriteDialoguePresentation);
    T_EQ(cms_written.count, 3);
    T_STREQ(cms_written.text[0], "\nTransmission");
    T_STREQ(cms_written.text[1], "Map text");
    T_ASSERT(strstr(cms_written.text[2], "CustomProfile|r: Here"));
    ent->client->ps.texts[PLAYERTEXT_DIALOGUE] = NULL; /* the scene's end leaves its line to fade (#2108) */
    cms_capture(ent, UI_WriteDialoguePresentation);
    T_EQ(cms_written.count, 3);
    T_STREQ(cms_written.text[0], "\nTransmission");
}

TEST(wc3_chat_message_stack, load_restores_game_text_and_history_without_transient_chat) {
    cstring_t const filename = Test_TempPath("wc3-chat-message-stack.bin");
    edict_t *ent = cms_seat();

    UI_ShowText(ent, NULL, "Saved map text", 4);
    cms_say(ent, "Before write");
    T_ASSERT(WriteGame(filename));
    cms_say(ent, "Before read");
    T_ASSERT(ReadGame(filename));
    cms_capture(ent, WriteStoredMessageLayer);
    T_EQ(cms_written.count, 1);
    T_STREQ(cms_written.text[0], "Saved map text");
    T_STREQ(UI_MessageLogText(ent->client), "Saved map text");
    remove(filename);
}

TEST(wc3_chat_message_stack, removing_a_viewer_clears_its_chat_without_affecting_other_recipients) {
    edict_t *ent = cms_seat();
    edict_t *recipient = G_GetPlayerEntityByNumber(1);
    recipient->client->connected = true;
    cms_say(ent, "Both see this");
    T_ASSERT(strstr(UI_TestChatLine(ent->client, 0), "Both see this"));
    T_ASSERT(strstr(UI_TestChatLine(recipient->client, 0), "Both see this"));
    G_SetClientConnected(ent, false);
    G_SetClientConnected(ent, true);
    cms_capture(ent, WriteStoredMessageLayer);
    T_EQ(cms_written.count, 0);
    T_ASSERT(strstr(UI_TestChatLine(recipient->client, 0), "Both see this"));

    /* A map load resets the HUD for all viewers, even if a player keeps its slot. */
    UI_ResetChatLines();
    cms_capture(recipient, WriteStoredMessageLayer);
    T_EQ(cms_written.count, 0);
}
#endif
