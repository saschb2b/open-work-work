/*
 * test_client_text_frames.c - each snapshot a client keeps has the player's texts (a transmission's speaker and line)
 * for itself. Over UDP the host deltas against the newest snapshot it knows arrived, so the client keeps its last ones.
 * They shared the texts of the current state, of which the parser frees each one that it replaces: a guest whose
 * acknowledgement came late freed a text twice, and a snapshot it went back to had the newer text or a freed one.
 */
#include "test.h"
#include "../../client/client.h"

/* As long as each other: the heap gives one's place to the other. */
static char const ttf_one[] = "one", ttf_two[] = "two";

/* The host's snapshot `frame` with the player's line `now`, told against the snapshot `base`, whose line was `was`. */
static void ttf_frame(int frame, int base, cstring_t was, cstring_t now) {
    uint8_t data[512];
    sizeBuf_t msg = { .data = data, .maxsize = sizeof(data) };
    player_t const from = { .number = 1, .texts[PLAYERTEXT_DIALOGUE] = was };
    player_t const to = { .number = 1, .texts[PLAYERTEXT_DIALOGUE] = now };
    MSG_WriteByte(&msg, svc_frame);
    MSG_WriteLong(&msg, frame); MSG_WriteLong(&msg, frame * FRAMETIME); MSG_WriteLong(&msg, base);
    MSG_WriteShort(&msg, 0); /* an empty game datagram */
    MSG_WriteByte(&msg, svc_playerinfo);
    MSG_WriteDeltaPlayerState(&msg, &from, &to);
    MSG_WriteByte(&msg, svc_packetentities);
    MSG_WriteEntityBits(&msg, 0, 0);
    CL_ParseServerMessage(&msg);
}

static cstring_t ttf_line(void) {
    cstring_t const line = cl.playerstate.texts[PLAYERTEXT_DIALOGUE];
    return line ? line : "";
}

/* Snapshot 1, the first, of a game over UDP says "one". */
static void ttf_begin(void) {
    cls.netchan.remote_address = (netadr_t){ .type = NA_IP, .ip = { 192, 168, 1, 10 }, .port = 6112 };
    cls.state = ca_active;
    CL_ResetFrameHistory();
    ttf_frame(1, -1, NULL, ttf_one);
    T_STREQ(ttf_line(), "one");
}

static void ttf_end(struct client_static const *old_cls) {
    ttf_frame(20, -1, NULL, NULL); /* a full snapshot leaves an empty text out */
    T_STREQ(ttf_line(), "");
    CL_ResetFrameHistory();
    cls = *old_cls;
}

TEST(client_text_frames, a_snapshot_gone_back_to_has_its_own_text) {
    struct client_static const old_cls = cls;
    ttf_begin();
    ttf_frame(2, 1, ttf_one, ttf_two);
    T_STREQ(ttf_line(), "two");
    ttf_frame(3, 1, ttf_one, ttf_two); /* the host has not heard yet that 2 arrived, so it tells the text again */
    T_STREQ(ttf_line(), "two");
    ttf_frame(4, 1, ttf_one, ttf_one); /* nothing new since 1 */
    T_STREQ(ttf_line(), "one");
    ttf_frame(5, 3, ttf_two, ttf_two);
    T_STREQ(ttf_line(), "two");
    ttf_end(&old_cls);
}

TEST(client_text_frames, a_snapshot_read_past_leaves_the_text) {
    struct client_static const old_cls = cls;
    ttf_begin();
    ttf_frame(9, 7, ttf_one, ttf_two); /* told against a snapshot that never came */
    T_STREQ(ttf_line(), "one");
    ttf_end(&old_cls);
}
