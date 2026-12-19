#ifdef BZ_TESTS
#include "t_utils.h"
#include "hud/hud_local.h"
#include "jass/jass.h"

static char const txp_script[] =
    "globals\n"
    "  dialog choice = null\n"
    "endglobals\n"
    "function main takes nothing returns nothing\n"
    "  set choice = DialogCreate()\n"
    "  call DialogSetMessage(choice, \"Choose\")\n"
    "  call DialogAddButton(choice, \"OK\", 0)\n"
    "endfunction\n"
    "function txp_open takes nothing returns nothing\n"
    "  call DialogDisplay(Player(0), choice, true)\n"
    "endfunction\n"
    "function txp_speak takes nothing returns nothing\n"
    "  if GetLocalPlayer() == Player(0) then\n"
    "    call SetCinematicScene('Hpal', PLAYER_COLOR_RED, \"Paladin\", \"A short scene\", 2.5, 1.0)\n"
    "  endif\n"
    "endfunction\n"
    "function txp_clear takes nothing returns nothing\n"
    "  call ClearTextMessages()\n"
    "endfunction\n"
    "function txp_pause takes nothing returns nothing\n"
    "  call PauseGame(true)\n"
    "endfunction\n";

static struct {
    __typeof__(gi.Write) old_write;
    __typeof__(gi.unicast) old_unicast;
    char text[20][128];
    uint32_t count;
    char portrait[24];
} txp_capture;

static void txp_write(pfWriteType_t type, void const *value) {
    uiFrame_t const *frame = value;

    if (type != PF_UIFRAME || !frame || !frame->text) return;
    if (frame->flags.type == FT_PORTRAIT)
        snprintf(txp_capture.portrait, sizeof(txp_capture.portrait), "%s", frame->text);
    if (frame->flags.type == FT_TEXT && txp_capture.count < sizeof(txp_capture.text) / sizeof(*txp_capture.text))
        snprintf(txp_capture.text[txp_capture.count++], sizeof(*txp_capture.text), "%s", frame->text);
}

static void txp_unicast(edict_t *ent) { (void)ent; }

static void txp_reset_capture(void) {
    memset(txp_capture.text, 0, sizeof(txp_capture.text));
    txp_capture.count = 0;
    txp_capture.portrait[0] = '\0';
}

static edict_t *txp_begin(void) {
    setup_test_world();
    level.time = 20;
    edict_t *ent = G_GetPlayerEntityByNumber(0);
    ent->client->ps.client_ui_state = CLIENT_UI_GAME;
    G_SetClientConnected(ent, true);
    txp_capture.old_write = gi.Write;
    txp_capture.old_unicast = gi.unicast;
    gi.Write = txp_write;
    gi.unicast = txp_unicast;
    T_ASSERT(run_test_jass(txp_script));
    return ent;
}

static void txp_end(void) {
    gi.Write = txp_capture.old_write;
    gi.unicast = txp_capture.old_unicast;
}

static void txp_dismiss(edict_t *ent) {
    G_JassDialogClick(ent, level.dialogs[0].id, level.dialog_buttons[0].id);
    T_ASSERT(!level.modal_paused);
}

TEST(wc3_transmission_pause, starting_under_a_dialog_keeps_text_chat_and_voice_visible) {
    edict_t *ent = txp_begin();
    gameClient_t *client = ent->client;
    UI_ShowText(ent, &MAKE(vec2_t, 0.1f, 0.02f), "Map text", 5.0f);
    G_ClientCommand(ent, 2, (cstring_t[]){ "say_all", "Chat" });
    jass_callbyname(level.vm, "txp_open", false);
    jass_callbyname(level.vm, "txp_speak", false);
    T_ASSERT(level.modal_paused);
    txp_reset_capture();
    globals.PausedFrame(500);
    T_EQ(txp_capture.count, 3);
    T_ASSERT(strstr(txp_capture.text[0], "Paladin:|r A short scene"));
    T_STREQ(txp_capture.text[1], "Map text");
    T_ASSERT(strstr(txp_capture.text[2], "|r: Chat"));
    T_STREQ(txp_capture.portrait, "Portrait Talk");
    /* The subtitle is the newest game text: the box goes to its place and both age under the dialog. */
    T_FEQ(client->message.position.x, 0.0f, 0.001f);
    T_EQ(client->message.lines[0].end_time, 2020);
    T_EQ(client->message.lines[1].end_time, 4520);
    T_EQ(client->message_log.count, 2);

    /* A pause delta that reaches voice expiry still leaves the portrait in its hang time. */
    txp_reset_capture();
    globals.PausedFrame(501);
    T_EQ(level.time, 20);
    T_EQ(client->cinematic_voice_end_time, 0);
    T_EQ(client->cinematic_end_time, 1519);
    T_STREQ(txp_capture.portrait, "Portrait");

    txp_dismiss(ent);
    level.time += 100;
    G_RunClients();
    T_EQ(client->cinematic_end_time, 1519);
    T_STREQ(client->ps.texts[PLAYERTEXT_DIALOGUE], "A short scene");
    level.time = 1519;
    G_RunClients();
    T_EQ(client->cinematic_end_time, 0);
    T_ASSERT(strstr(client->message.lines[0].text, "A short scene")); /* from here it fades in place */
    T_EQ(client->message.lines[0].end_time, 1519);
    T_STREQ(client->message.lines[1].text, "Map text");
    T_EQ(client->message_log.count, 2);
    txp_end();
}

TEST(wc3_transmission_pause, a_long_dialog_expires_an_existing_scene_before_dismissal) {
    edict_t *ent = txp_begin();
    gameClient_t *client = ent->client;
    UI_ShowText(ent, NULL, "Map text", 8.0f);
    jass_callbyname(level.vm, "txp_speak", false);
    jass_callbyname(level.vm, "txp_open", false);
    txp_reset_capture();
    globals.PausedFrame(2600);
    T_EQ(level.time, 20);
    T_EQ(client->cinematic_end_time, 0);
    T_EQ(client->cinematic_voice_end_time, 0);
    T_EQ(client->ps.cinematic_portrait, 0);
    T_STREQ(client->ps.texts[PLAYERTEXT_DIALOGUE], "");
    T_EQ(txp_capture.count, 2); /* the portrait is gone, the subtitle has begun its fade */
    T_ASSERT(strstr(txp_capture.text[0], "Paladin:|r A short scene"));
    T_ASSERT(client->message.lines[0].alpha && client->message.lines[0].alpha < 255);
    T_STREQ(txp_capture.text[1], "Map text");
    T_ASSERT(level.modal_paused);
    txp_dismiss(ent);
    level.time += 100;
    G_RunClients();
    T_STREQ(client->ps.texts[PLAYERTEXT_DIALOGUE], "");
    txp_end();
}

TEST(wc3_transmission_pause, explicit_pause_ages_gameplay_scenes_but_keeps_cinematic_mode) {
    edict_t *ent = txp_begin();
    gameClient_t *client = ent->client;
    jass_callbyname(level.vm, "txp_speak", false);
    jass_callbyname(level.vm, "txp_pause", false);
    T_ASSERT(level.script_paused);
    globals.PausedFrame(3500);
    T_EQ(client->cinematic_end_time, 0);
    T_EQ(client->ps.cinematic_portrait, 0);
    client->ps.client_ui_state = CLIENT_UI_CINEMATIC;
    jass_callbyname(level.vm, "txp_speak", false);
    globals.PausedFrame(3500);
    T_EQ(client->ps.client_ui_state, CLIENT_UI_CINEMATIC);
    T_EQ(client->cinematic_end_time, 2520);
    T_EQ(client->cinematic_voice_end_time, 1020);
    T_STREQ(client->ps.texts[PLAYERTEXT_DIALOGUE], "A short scene");
    txp_end();
}

TEST(wc3_transmission_pause, clearing_and_replacing_a_full_game_text_stack_preserves_the_scene) {
    edict_t *ent = txp_begin();
    gameClient_t *client = ent->client;
    G_ClientCommand(ent, 2, (cstring_t[]){ "say_all", "Chat" });
    FOR_LOOP(i, WC3_MESSAGE_LINES) {
        char text[32];
        snprintf(text, sizeof(text), "Map text %u", (unsigned)i);
        UI_ShowText(ent, NULL, text, 10.0f);
    }
    jass_callbyname(level.vm, "txp_speak", false);
    txp_reset_capture();
    UI_WriteDialoguePresentation(ent);
    T_EQ(txp_capture.count, WC3_MESSAGE_LINES + 1); /* the subtitle takes a place: the oldest text is gone */
    T_ASSERT(strstr(txp_capture.text[0], "Paladin:|r A short scene"));
    T_STREQ(txp_capture.text[1], "Map text 15");
    T_STREQ(txp_capture.text[15], "Map text 1");
    T_ASSERT(strstr(txp_capture.text[16], "|r: Chat"));
    T_STREQ(client->message.lines[WC3_MESSAGE_LINES - 1].text, "Map text 1");

    client->presentation_dirty = false;
    jass_callbyname(level.vm, "txp_clear", false);
    T_ASSERT(client->presentation_dirty);
    txp_reset_capture();
    G_RunClients();
    T_EQ(txp_capture.count, 1); /* the subtitle goes with the game texts, the scene and its portrait stay */
    T_ASSERT(strstr(txp_capture.text[0], "|r: Chat"));
    T_STREQ(client->ps.texts[PLAYERTEXT_DIALOGUE], "A short scene");
    T_STREQ(txp_capture.portrait, "Portrait Talk");
    T_EQ(client->message_log.count, WC3_MESSAGE_LINES + 1);

    UI_ShowText(ent, NULL, "New map text", 10.0f);
    txp_reset_capture();
    G_RunClients();
    T_EQ(txp_capture.count, 2);
    T_STREQ(txp_capture.text[0], "New map text");
    T_STREQ(client->ps.texts[PLAYERTEXT_DIALOGUE], "A short scene");
    T_EQ(client->message_log.count, WC3_MESSAGE_LINES + 2);
    txp_end();
}
#endif
