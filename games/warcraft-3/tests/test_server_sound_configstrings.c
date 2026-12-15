#include "test.h"
#include "server/server.h"

static cstring_t ssc_theme(cstring_t text) { return text; }

/* A sound registered after a quiet frame must survive a failed queue and publish exactly once on retry. */
TEST(server_sound_order, late_name_retries_after_a_quiet_frame) {
    static struct game_export game = { .GetThemeValue = ssc_theme };
    struct game_export *saved = ge;
    memset(&sv, 0, sizeof(sv));
    memset(&svs, 0, sizeof(svs));
    ge = &game;
    sv.state = ss_game;
    svs.num_clients = 1;
    client_t *client = &svs.clients[0];
    client->state = cs_spawned;
    client->netchan.remote_address.type = NA_LOOPBACK;
    SZ_Init(&client->netchan.message, client->netchan.message_buf, sizeof(client->netchan.message_buf));
    sizeBuf_t *stream = Netchan_Reliable(&client->netchan);
    uint32_t const limit = stream->maxsize;
    SV_QueuePendingConfigStrings();
    uint32_t const slot = CS_SOUNDS + SV_SoundIndex("Sound/Test.wav");
    stream->maxsize = 32;
    SV_QueuePendingConfigStrings();
    T_ASSERT(!sv.syncstrings[slot]);
    stream->maxsize = limit;
    SV_QueuePendingConfigStrings();
    T_ASSERT(sv.syncstrings[slot]);
    uint32_t const bytes = stream->cursize;
    T_ASSERT(bytes > 0);
    SV_QueuePendingConfigStrings();
    T_EQ(stream->cursize, bytes);
    ge = saved;
}
