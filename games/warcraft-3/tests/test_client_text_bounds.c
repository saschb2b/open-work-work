/*
 * test_client_text_bounds.c - a text from the host, or from a replay file, that is longer than the client's buffer for
 * it or has no end is cut there. The client copied it until the sender's text ended, over what lies behind the buffer:
 * the next configstring, or the stack.
 */
#include "test.h"
#include "../../client/client.h"

int Test_ParseServerMessage(sizeBuf_t *msg); /* test_client_drop.c */

static cstring_t ttb_letters(uint32_t count) {
    static char text[512];
    memset(text, 'x', count);
    text[count] = '\0';
    return text;
}

TEST(client_text_bounds, a_long_configstring_leaves_the_next_one_alone) {
    uint8_t data[512];
    sizeBuf_t msg = { .data = data, .maxsize = sizeof(data) };
    strlcpy(cl.configstrings[CS_ITEMS + 2], "next", sizeof(PATHSTR));
    MSG_WriteConfigString(&msg, CS_ITEMS + 1, ttb_letters(sizeof(PATHSTR) + 40));
    MSG_WriteConfigString(&msg, CS_ITEMS + 3, "after");
    T_EQ(Test_ParseServerMessage(&msg), 0);
    T_STREQ(cl.configstrings[CS_ITEMS + 2], "next");
    T_EQ(strlen(cl.configstrings[CS_ITEMS + 1]), sizeof(PATHSTR) - 1);
    T_STREQ(cl.configstrings[CS_ITEMS + 3], "after"); /* the cut text was still read to its end */
}

/* One letter more than the buffer holds: a longer command ended an unfixed client's process instead of failing here. */
TEST(client_text_bounds, a_long_mirrored_command_is_cut) {
    uint8_t data[512];
    sizeBuf_t msg = { .data = data, .maxsize = sizeof(data) }, *sent = &cls.netchan.message;
    SZ_Init(sent, cls.netchan.message_buf, sizeof(cls.netchan.message_buf));
    MSG_WriteByte(&msg, svc_mirror); MSG_WriteString(&msg, ttb_letters(256));
    MSG_WriteConfigString(&msg, CS_ITEMS + 1, "after");
    T_EQ(Test_ParseServerMessage(&msg), 0);
    T_EQ(MSG_ReadByte(sent), clc_stringcmd);
    T_EQ(strlen(MSG_ReadString2(sent)), 255u);
    T_STREQ(cl.configstrings[CS_ITEMS + 1], "after");
}

/* A frame's text and a player's name are read where they lie in the message, which can end before they do. */
TEST(client_text_bounds, a_delta_text_without_an_end_stops_at_the_message) {
    uint8_t data[64];
    sizeBuf_t msg = { .data = data, .maxsize = sizeof(data) };
    uiFrame_t const no_frame = { 0 }, frame = { .number = 1, .text = "Frame" };
    player_t const no_player = { 0 }, player = { .number = 1, .name = "Player" };
    uiFrame_t got_frame = { 0 };
    player_t got_player = { 0 };
    uint32_t bits;

    MSG_WriteDeltaUIFrame(&msg, &no_frame, &frame, true);
    msg.cursize -= 2; /* the message ends inside the text; the rest lies behind it */
    T_EQ(MSG_ReadEntityBits(&msg, &bits), 1);
    MSG_ReadDeltaUIFrame(&msg, &got_frame, 1, (int)bits);
    T_STREQ(got_frame.text, "");
    T_EQ(msg.readcount, msg.cursize);

    SZ_Init(&msg, data, sizeof(data));
    MSG_WriteDeltaPlayerState(&msg, &no_player, &player);
    msg.cursize -= sizeof(uint32_t) + 2; /* the stat mask, and the name's end */
    T_EQ(MSG_ReadPlayerBits(&msg, &bits), 1);
    MSG_ReadDeltaPlayerState(&msg, &got_player, 1, (int)bits);
    T_STREQ(got_player.name, "");
    T_EQ(msg.readcount, msg.cursize);
    MemFree(got_player.name);
}
