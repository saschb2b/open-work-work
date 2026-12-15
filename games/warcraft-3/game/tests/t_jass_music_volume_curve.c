#ifdef BZ_TESTS
#include "t_utils.h"

static int32_t music_volume_message[3];
static unsigned music_volume_fields;
static int32_t music_volume_received[16];
static unsigned music_volume_messages;

static void capture_music_volume(pfWriteType_t type, void const *data) {
    if (music_volume_fields < sizeof(music_volume_message) / sizeof(*music_volume_message) &&
        (type == PF_BYTE || type == PF_LONG))
        music_volume_message[music_volume_fields] = *(int32_t const *)data;
    music_volume_fields++;
}

static void record_music_volume(edict_t *recipient) {
    if (recipient == g_edicts && music_volume_fields == 3 &&
        music_volume_message[0] == svc_music && music_volume_message[1] == MUSIC_CMD_SET_VOLUME &&
        music_volume_messages < sizeof(music_volume_received) / sizeof(*music_volume_received))
        music_volume_received[music_volume_messages++] = music_volume_message[2];
    music_volume_fields = 0;
}

TEST(wc3_music, script_volume_uses_retail_gain_on_set_and_sync) {
    __typeof__(gi.Write) const write = gi.Write;
    __typeof__(gi.unicast) const unicast = gi.unicast;
    gameClient_t *client = game.clients;

    client->connected = true;
    client->ps.number = 0;
    g_edicts[0].client = client;
    G_MusicResetState();
    music_volume_fields = music_volume_messages = 0;
    gi.Write = capture_music_volume;
    gi.unicast = record_music_volume;

    G_MusicSyncClient(client);
    bool const ran = run_test_jass(
        "function main takes nothing returns nothing\n"
        "    call SetMusicVolume(127)\n"
        "    call SetMusicVolume(100)\n"
        "    call SetMusicVolume(64)\n"
        "    call SetMusicVolume(32)\n"
        "    call SetMusicVolume(8)\n"
        "    call SetMusicVolume(4)\n"
        "    call SetMusicVolume(0)\n"
        "    call SetMusicVolume(64)\n"
        "endfunction\n");
    G_MusicSyncClient(client);

    gi.Write = write;
    gi.unicast = unicast;
    T_ASSERT(ran);
    T_EQ(client->music.volume, 64);
    int32_t const expected[] = {127, 127, 92, 52, 23, 6, 0, 0, 52, 52};
    unsigned const count = sizeof(expected) / sizeof(*expected);
    T_EQ(music_volume_messages, count);
    FOR_LOOP(i, count) T_EQ(music_volume_received[i], expected[i]);
}
#endif
