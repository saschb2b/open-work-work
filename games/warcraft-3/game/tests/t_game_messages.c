#ifdef BZ_TESTS
/*
 * t_game_messages.c — the game message area (DisplayText*) stacks and fades its lines as retail 1.29.2 does.
 *
 * Retail shows the lines bottom-left aligned: the newest at the bottom, older ones pushed up, each opaque for its own
 * duration and then fading out over 3 s; a faded line leaves an empty slot until newer lines push it out. One slot
 * used to hold only the newest line, so UltiFootsSE's "Guest1 has been defeated!" vanished as "Game Victory in 60
 * seconds!" arrived in the same instant.
 *
 * Covered:
 *   Stack     — two messages in one trigger both stay; the newest is lines[0]
 *   Fade      — through G_RunClients a line is opaque for its duration, half faded 1.5 s later, gone after 3 s
 *   Spacer    — a faded newer line keeps its place under an older one that is still shown
 *   Duration  — 0 never fades; a negative one starts fading at once; 0 used to clear every message
 *   Limit     — a message past WC3_MESSAGE_LINES (16) pushes the oldest out
 *   Clear     — ClearTextMessages empties the box
 *   Position  — the newest message's x,y apply to the whole box
 *   Layer     — the layer writes the messages newest first with their alphas, line advance and shadow
 */
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "../hud/hud_local.h"

bool run_test_jass(cstring_t src);

static void game_messages_reset(gameClient_t *gc) {
    memset(&gc->message, 0, sizeof(gc->message));
    memset(&gc->message_log, 0, sizeof(gc->message_log));
    level.time = 100;
}

TEST(wc3_game_messages, defeat_line_stays_under_the_victory_line_and_fades) {
    gameClient_t *gc = &game.clients[0];

    game_messages_reset(gc);
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  call DisplayTimedTextToPlayer(Player(0), 0.0, 0.0, 5.0, \"Guest1 has been defeated!\")\n"
        "  call DisplayTimedTextToPlayer(Player(0), 0.0, 0.0, 10.0, \"Game Victory in 60 seconds!\")\n"
        "endfunction\n"));
    T_STREQ(gc->message.lines[0].text, "Game Victory in 60 seconds!");
    T_STREQ(gc->message.lines[1].text, "Guest1 has been defeated!");
    T_EQ(gc->message.lines[0].alpha, 255);
    T_EQ(gc->message.lines[1].alpha, 255);

    level.time = 5100;
    G_RunClients();
    T_EQ(gc->message.lines[1].alpha, 255);
    level.time = 6600;
    G_RunClients();
    T_EQ(gc->message.lines[1].alpha, 127);
    T_EQ(gc->message.lines[0].alpha, 255);
    level.time = 8100;
    G_RunClients();
    T_EQ(gc->message.lines[1].alpha, 0);
    T_ASSERT(gc->message.lines[1].inuse);
    T_STREQ(gc->message.lines[0].text, "Game Victory in 60 seconds!");
}

TEST(wc3_game_messages, faded_newer_line_stays_as_a_spacer) {
    gameClient_t *gc = &game.clients[0];
    edict_t ent = { .client = gc };

    game_messages_reset(gc);
    UI_ShowText(&ent, NULL, "Long objective", 10.0f);
    UI_ShowText(&ent, NULL, "Short hint", 2.0f);
    level.time = 5100;
    G_RunClients();
    /* The older line does not drop into the empty slot: retail moves lines only when a new one arrives. */
    T_STREQ(gc->message.lines[0].text, "Short hint");
    T_EQ(gc->message.lines[0].alpha, 0);
    T_STREQ(gc->message.lines[1].text, "Long objective");
    T_EQ(gc->message.lines[1].alpha, 255);
}

TEST(wc3_game_messages, zero_duration_stays_and_negative_fades_at_once) {
    gameClient_t *gc = &game.clients[0];
    edict_t ent = { .client = gc };

    game_messages_reset(gc);
    UI_ShowText(&ent, NULL, "Forever", 0.0f);
    UI_ShowText(&ent, NULL, "Gone soon", -5.0f);
    T_ASSERT(gc->message.lines[1].inuse);
    T_EQ(gc->message.lines[1].end_time, WC3_MESSAGE_PERMANENT);
    level.time = 1600;
    G_RunClients();
    T_EQ(gc->message.lines[0].alpha, 127);
    level.time = 1000000;
    G_RunClients();
    T_EQ(gc->message.lines[0].alpha, 0);
    T_EQ(gc->message.lines[1].alpha, 255);
}

TEST(wc3_game_messages, automatic_duration_follows_the_text_length) {
    /* StringLength * 0.1 + 3.0 s: "Twelve chars" is 4.2 s. */
    T_FEQ(UI_MessageDuration("Twelve chars"), 4.2f, 0.001f);
}

TEST(wc3_game_messages, message_past_the_limit_pushes_the_oldest_out) {
    gameClient_t *gc = &game.clients[0];
    edict_t ent = { .client = gc };
    char line[32];

    game_messages_reset(gc);
    T_EQ(WC3_MESSAGE_LINES, 16);
    FOR_LOOP(i, WC3_MESSAGE_LINES + 1) {
        snprintf(line, sizeof(line), "Message %u", (unsigned)i);
        UI_ShowText(&ent, NULL, line, 30.0f);
    }
    T_STREQ(gc->message.lines[0].text, "Message 16");
    T_STREQ(gc->message.lines[WC3_MESSAGE_LINES - 1].text, "Message 1");
    T_EQ(gc->message_log.count, WC3_MESSAGE_LINES + 1);
}

TEST(wc3_game_messages, clear_empties_the_box) {
    gameClient_t *gc = &game.clients[0];
    edict_t ent = { .client = gc };

    game_messages_reset(gc);
    UI_ShowText(&ent, NULL, "One", 0.0f);
    UI_ShowText(&ent, NULL, "Two", 30.0f);
    UI_ClearTextMessages(&ent);
    T_ASSERT(!gc->message.lines[0].inuse);
    T_ASSERT(!gc->message.lines[1].inuse);
}

TEST(wc3_game_messages, newest_position_moves_the_whole_box) {
    gameClient_t *gc = &game.clients[0];
    edict_t ent = { .client = gc };

    game_messages_reset(gc);
    UI_ShowText(&ent, &MAKE(vec2_t, 0.10f, 0.20f), "First", 30.0f);
    UI_ShowText(&ent, &MAKE(vec2_t, 0.30f, 0.05f), "Second", 30.0f);
    T_FEQ(gc->message.position.x, 0.30f, 0.001f);
    T_FEQ(gc->message.position.y, 0.05f, 0.001f);
    T_STREQ(gc->message.lines[1].text, "First");
}

/* The message frames the layer writes, in wire order. */
static struct {
    uint32_t count;
    char text[4][32];
    uint8_t alpha[4];
    uiLabel_t label[4];
} msg_written;

static void msg_test_write(pfWriteType_t type, void const *value) {
    uiFrame_t const *frame = value;

    if (type != PF_UIFRAME || !value || frame->flags.type != FT_TEXT || msg_written.count >= 4) return;
    snprintf(msg_written.text[msg_written.count], sizeof(msg_written.text[0]), "%s", frame->text ? frame->text : "");
    msg_written.alpha[msg_written.count] = frame->color.a;
    if (frame->buffer.size == sizeof(uiLabel_t)) msg_written.label[msg_written.count] = *(uiLabel_t const *)frame->buffer.data;
    msg_written.count++;
}

static void msg_test_unicast(edict_t *ent) { (void)ent; }

TEST(wc3_game_messages, layer_writes_newest_first_with_alpha_and_shadow) {
    void (*old_write)(pfWriteType_t, void const *) = gi.Write;
    void (*old_unicast)(edict_t *) = gi.unicast;
    gameClient_t *gc = &game.clients[0];
    edict_t ent = { .client = gc };

    game_messages_reset(gc);
    UI_LoadHudMessage();
    UI_ShowText(&ent, NULL, "Older", 2.0f);
    UI_ShowText(&ent, NULL, "Newer", 30.0f);
    level.time = 3600;
    UI_FadeTextMessages(gc);
    memset(&msg_written, 0, sizeof(msg_written));
    gi.Write = msg_test_write;
    gi.unicast = msg_test_unicast;
    WriteStoredMessageLayer(&ent);
    gi.Write = old_write;
    gi.unicast = old_unicast;
    T_EQ(msg_written.count, 2);
    T_STREQ(msg_written.text[0], "Newer");
    T_EQ(msg_written.alpha[0], 255);
    T_STREQ(msg_written.text[1], "Older");
    T_EQ(msg_written.alpha[1], 127);
    /* One line advance per font height and retail's black shadow at (0.001, -0.001), in wire units. */
    T_EQ(msg_written.label[0].lineheight, (uint16_t)(hud.msg_text.Font.LineHeight * UI_FRAMEPOINT_SCALE));
    T_EQ(msg_written.label[0].shadowx, (int16_t)(0.001f * UI_FRAMEPOINT_SCALE));
    T_EQ(msg_written.label[0].shadowy, (int16_t)(-0.001f * UI_FRAMEPOINT_SCALE));
    T_EQ(msg_written.label[0].shadow.a, 255);
}

#endif /* BZ_TESTS */
