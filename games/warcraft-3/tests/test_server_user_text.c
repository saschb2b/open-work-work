/* test_server_user_text.c — clc_user_text (protocol 53, issue #724): a text of the player's own that its client sends
 * before begin, which the server hands to the game for that player (Warcraft III: the player's CustomKeys.txt, which
 * 1.29.2 read on each machine and the host's game now needs for a guest's card). */
#include <string.h>

#include "test.h"
#include "common/shared.h"
#include "server/server.h"

static struct game_export sut_ge;
static edict_t sut_edict;
static char sut_text[64];
static edict_t *sut_ent;
static uint32_t sut_calls, sut_inputs;

static void sut_user_text(edict_t *ent, cstring_t text) { sut_calls++, sut_ent = ent, strlcpy(sut_text, text, sizeof(sut_text)); }
static void sut_input(edict_t *ent, inputCmd_t const *cmd) { (void)ent, (void)cmd, sut_inputs++; }

/* Client 0 has its player and has not begun: the moment CL_SendBegin sends the text. */
static client_t *sut_client(void) {
    memset(&svs, 0, sizeof(svs)), memset(&sv, 0, sizeof(sv));
    sut_ge = (struct game_export){ .ClientUserText = sut_user_text, .ClientInput = sut_input };
    ge = &sut_ge;
    sut_calls = sut_inputs = 0, sut_ent = NULL, sut_text[0] = '\0';
    svs.clients[0].state = cs_connected, svs.clients[0].edict = &sut_edict;
    return &svs.clients[0];
}

/* The text, then a camera preference behind it as CL_SendBegin writes them. */
static void sut_write(sizeBuf_t *msg, int32_t size, cstring_t text) {
    MSG_WriteByte(msg, clc_user_text);
    MSG_WriteLong(msg, size);
    MSG_Write(msg, text, (uint32_t)strlen(text));
    MSG_WriteByte(msg, clc_input);
    MSG_WriteInput(msg, &(inputCmd_t){ .action = BZ_INPUT_CAMERA_PREFERENCE, .camera_preference = { 1650.0f, 1650.0f } });
}

TEST(server_user_text, the_text_reaches_the_game_for_its_player) {
    static char const keys[] = "[hpea]\r\nHotkey=Z\r\n";
    uint8_t data[128];
    sizeBuf_t msg;
    client_t *cl = sut_client();
    SZ_Init(&msg, data, sizeof(data));
    sut_write(&msg, (int32_t)strlen(keys), keys);
    SV_ParseClientMessage(&msg, cl);
    T_EQ(sut_calls, 1u);
    T_ASSERT(sut_ent == &sut_edict);
    T_STREQ(sut_text, keys);
    T_EQ(sut_inputs, 1u); /* the message goes on after the text */
}

/* A size past the packet's end or BZ_USER_TEXT_MAX ends the message, as a truncated input does: nothing reaches the
 * game, not even what follows. */
TEST(server_user_text, a_size_the_message_cannot_hold_is_refused) {
    uint8_t data[128];
    sizeBuf_t msg;
    client_t *cl = sut_client();
    SZ_Init(&msg, data, sizeof(data));
    sut_write(&msg, 4096, "[hpea]");
    SV_ParseClientMessage(&msg, cl);
    T_EQ(sut_calls, 0u); T_EQ(sut_inputs, 0u);
    SZ_Init(&msg, data, sizeof(data));
    sut_write(&msg, -1, "[hpea]");
    SV_ParseClientMessage(&msg, cl);
    T_EQ(sut_calls, 0u); T_EQ(sut_inputs, 0u);
}

/* A client without a player yet has its text skipped whole; what follows is still read. */
TEST(server_user_text, a_client_without_a_player_skips_the_text) {
    uint8_t data[128];
    sizeBuf_t msg;
    client_t *cl = sut_client();
    cl->edict = NULL;
    SZ_Init(&msg, data, sizeof(data));
    sut_write(&msg, 6, "[hpea]");
    SV_ParseClientMessage(&msg, cl);
    T_EQ(sut_calls, 0u);
    T_EQ(sut_inputs, 0u); /* the camera preference needs a player too, but it was read: the message did not stop */
    T_EQ(msg.readcount, msg.cursize);
}
