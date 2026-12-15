#ifdef BZ_TESTS
#include "t_utils.h"

static int32_t volume_group_packet[3];
static unsigned volume_group_fields;
static int32_t volume_group_music[2];
static int32_t volume_group_ui[2];
static unsigned volume_group_raw_plays;
static float volume_group_raw_gain;
static bool volume_group_raw_has_policy;

static void capture_volume_group_write(pfWriteType_t type, void const *data) {
    if (volume_group_fields < sizeof(volume_group_packet) / sizeof(*volume_group_packet) &&
        (type == PF_BYTE || type == PF_LONG))
        volume_group_packet[volume_group_fields] = *(int32_t const *)data;
    volume_group_fields++;
}

static void capture_volume_group_recipient(edict_t *recipient) {
    ptrdiff_t const slot = recipient - g_edicts;
    if (slot >= 0 && slot < 2 && volume_group_fields == 3) {
        if (volume_group_packet[0] == svc_music && volume_group_packet[1] == MUSIC_CMD_SET_VOLUME)
            volume_group_music[slot] = volume_group_packet[2];
        if (volume_group_packet[0] == svc_sound_bus_gain && volume_group_packet[1] == S_BUS_INTERFACE)
            volume_group_ui[slot] = volume_group_packet[2];
    }
    volume_group_fields = 0;
    memset(volume_group_packet, 0, sizeof(volume_group_packet));
}

static int volume_group_sound_index(cstring_t path) { return !strcmp(path, "TestUI\\Sounds\\raw.wav") ? 1 : 0; }

static void volume_group_sound_play(vec3_t const *origin, edict_t *ent, int channel, int sound,
                                    float gain, float attenuation, float offset, soundPolicy_t const *policy) {
    if (sound != 1) return;
    volume_group_raw_plays++;
    volume_group_raw_gain = gain;
    volume_group_raw_has_policy = policy != NULL;
}

static void volume_group_raw_play(edict_t *ent, int channel, int sound, float gain, float attenuation, float offset) {
    volume_group_sound_play(NULL, ent, channel, sound, gain, attenuation, offset, NULL);
}

TEST(wc3_volume_groups, local_music_and_ui_gains_reset_and_survive_load_independently) {
    __typeof__(gi.Write) const write = gi.Write;
    __typeof__(gi.unicast) const unicast = gi.unicast;
    gameTestMedia_t const media = game_test_media;
    cstring_t const path = Test_TempPath("wc3-volume-groups.bin");

    reset_entities();
    setup_test_world();
    G_MusicResetState();
    game.clients[0].connected = game.clients[1].connected = true;
    volume_group_fields = volume_group_raw_plays = 0;
    volume_group_music[0] = volume_group_music[1] = -1;
    volume_group_ui[0] = volume_group_ui[1] = -1;
    game_test_media.SoundIndex = volume_group_sound_index;
    game_test_media.Sound = volume_group_raw_play;
    game_test_media.SoundPolicy = volume_group_sound_play;
    gi.Write = capture_volume_group_write;
    gi.unicast = capture_volume_group_recipient;

    T_ASSERT(run_test_jass(
        "function QuietMusic takes nothing returns nothing\n"
        "    if GetLocalPlayer() == Player(0) then\n"
        "        call SetMusicVolume(64)\n"
        "    endif\n"
        "endfunction\n"
        "function DuckMusicAtThreeQuarters takes nothing returns nothing\n"
        "    if GetLocalPlayer() == Player(0) then\n"
        "        call SetMusicVolume(127)\n"
        "        call VolumeGroupSetVolume(ConvertVolumeGroup(5), 0.75)\n"
        "    endif\n"
        "endfunction\n"
        "function ResetFirst takes nothing returns nothing\n"
        "    if GetLocalPlayer() == Player(0) then\n"
        "        call VolumeGroupReset()\n"
        "    endif\n"
        "endfunction\n"
        "function ResetSecond takes nothing returns nothing\n"
        "    if GetLocalPlayer() == Player(1) then\n"
        "        call VolumeGroupReset()\n"
        "    endif\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "    local sound raw = CreateSound(\"TestUI\\\\Sounds\\\\raw.wav\", false, false, false, 10, 10, \"\")\n"
        "    call VolumeGroupReset()\n"
        "    call SetMusicVolume(127)\n"
        "    if GetLocalPlayer() == Player(0) then\n"
        "        call VolumeGroupSetVolume(ConvertVolumeGroup(5), 0.5)\n"
        "    elseif GetLocalPlayer() == Player(1) then\n"
        "        call VolumeGroupSetVolume(ConvertVolumeGroup(4), 0.5)\n"
        "    endif\n"
        "    call StartSound(raw)\n"
        "endfunction\n"));
    T_EQ(volume_group_music[0], 52);
    T_EQ(volume_group_music[1], 127);
    T_EQ(volume_group_ui[0], 255);
    T_EQ(volume_group_ui[1], 60);
    T_EQ(game.clients[0].music.volume, 127);
    T_EQ(volume_group_raw_plays, 1u);
    T_FEQ(volume_group_raw_gain, 1.0f, .001f);
    T_ASSERT(!volume_group_raw_has_policy);

    jass_callbyname(level.vm, "QuietMusic", false);
    T_EQ(volume_group_music[0], 23);
    T_EQ(game.clients[0].music.volume, 64);
    T_ASSERT(WriteGame(path));
    jass_callbyname(level.vm, "ResetFirst", false);
    T_EQ(volume_group_music[0], 52);
    T_EQ(volume_group_music[1], 127);
    T_EQ(volume_group_ui[0], 255);
    T_EQ(volume_group_ui[1], 60);
    volume_group_music[0] = volume_group_music[1] = -1;
    volume_group_ui[0] = volume_group_ui[1] = -1;
    T_ASSERT(ReadGame(path));
    G_MusicSyncClient(game.clients);
    G_MusicSyncClient(game.clients + 1);
    T_EQ(volume_group_music[0], 23);
    T_EQ(volume_group_music[1], 127);
    T_EQ(volume_group_ui[0], 255);
    T_EQ(volume_group_ui[1], 60);
    jass_callbyname(level.vm, "ResetSecond", false);
    T_EQ(volume_group_music[0], 23);
    T_EQ(volume_group_ui[1], 255);
    jass_callbyname(level.vm, "DuckMusicAtThreeQuarters", false);
    T_EQ(volume_group_music[0], 87);

    remove(path);
    game_test_media = media;
    gi.Write = write;
    gi.unicast = unicast;
}
#endif
