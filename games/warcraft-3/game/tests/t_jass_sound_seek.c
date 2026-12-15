#ifdef BZ_TESTS
#include "t_utils.h"

static struct {
    soundPlayback_t starts[3];
    unsigned started;
    int32_t packet[5];
    unsigned fields;
    unsigned broadcasts;
    edict_t *recipient;
} seek_capture;

static int seek_test_sound_index(cstring_t path) { return !strcmp(path, "TestUI\\Sounds\\seek.wav") ? 39 : 0; }

static void seek_test_started(vec3_t const *origin, edict_t *ent, int channel, int index, float gain,
                              float attenuation, float offset, soundPolicy_t const *policy,
                              soundPlayback_t *playback) {
    if (index != 39) return;
    if (!playback->group) playback->group = seek_capture.started + 1;
    if (seek_capture.started < sizeof(seek_capture.starts) / sizeof(*seek_capture.starts))
        seek_capture.starts[seek_capture.started++] = *playback;
}

static void seek_test_write(pfWriteType_t type, void const *data) {
    if (seek_capture.fields < sizeof(seek_capture.packet) / sizeof(*seek_capture.packet))
        memcpy(&seek_capture.packet[seek_capture.fields], data, sizeof(int32_t));
    seek_capture.fields++;
}

static void seek_test_multicast(vec3_t const *origin, multicast_t delivery) {
    T_EQ(delivery, MULTICAST_ALL_R);
    seek_capture.broadcasts++;
}

static void seek_test_unicast(edict_t *recipient) { seek_capture.recipient = recipient; }

TEST(wc3_jass_sound_seek, a_live_seek_uses_source_time_and_restart_has_a_new_sequence) {
    gameTestMedia_t const media = game_test_media;
    __typeof__(gi.Write) const write = gi.Write;
    __typeof__(gi.multicast) const multicast = gi.multicast;
    __typeof__(gi.unicast) const unicast = gi.unicast;
    reset_entities();
    setup_test_world();
    game.clients[0].connected = game.clients[1].connected = true;
    memset(&seek_capture, 0, sizeof(seek_capture));
    game_test_media.SoundIndex = seek_test_sound_index;
    game_test_media.SoundPlayback = seek_test_started;
    gi.Write = seek_test_write;
    gi.multicast = seek_test_multicast;
    gi.unicast = seek_test_unicast;

    T_ASSERT(run_test_jass(
        "globals\n"
        "   sound sought = null\n"
        "   sound control = null\n"
        "endglobals\n"
        "function SeekLocal takes nothing returns nothing\n"
        "   if GetLocalPlayer() == Player(1) then\n"
        "       call SetSoundPlayPosition(sought, 3900)\n"
        "   endif\n"
        "endfunction\n"
        "function StartControl takes nothing returns nothing\n"
        "   call StartSound(control)\n"
        "endfunction\n"
        "function SeekAndRead takes nothing returns nothing\n"
        "   call SetSoundPlayPosition(sought, -1)\n"
        "   call SetSoundPlayPosition(sought, 4000)\n"
        "   call SetSoundPlayPosition(sought, 2800)\n"
        "   call BJassAssert(GetSoundDuration(sought) == 4000, \"source duration unchanged\")\n"
        "   call BJassAssert(GetSoundIsPlaying(sought), \"seek stays live this frame\")\n"
        "endfunction\n"
        "function CheckPlaying takes nothing returns nothing\n"
        "   call BJassAssert(GetSoundIsPlaying(sought), \"source time is before end\")\n"
        "endfunction\n"
        "function CheckFinished takes nothing returns nothing\n"
        "   call BJassAssert(not GetSoundIsPlaying(sought), \"source end reached at the retained rate\")\n"
        "   call BJassAssert(GetSoundIsPlaying(control), \"other handle of the same file is independent\")\n"
        "   call SetSoundPlayPosition(sought, 100)\n"
        "   call BJassAssert(not GetSoundIsPlaying(sought), \"seek cannot revive a finished voice\")\n"
        "   call StartSound(sought)\n"
        "   call BJassAssert(GetSoundIsPlaying(sought), \"restart is live from the beginning\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "   set sought = CreateSound(\"TestUI\\\\Sounds\\\\seek.wav\", false, false, false, 10, 10, \"\")\n"
        "   set control = CreateSound(\"TestUI\\\\Sounds\\\\seek.wav\", false, false, false, 10, 10, \"\")\n"
        "   call SetSoundDuration(sought, 4000)\n"
        "   call SetSoundDuration(control, 4000)\n"
        "   call SetSoundPitch(sought, 2.0)\n"
        "   call SetSoundPlayPosition(sought, 2800)\n"
        "   call StartSound(sought)\n"
        "endfunction\n"));
    T_EQ(seek_capture.started, 1u);
    T_EQ(seek_capture.fields, 0u);

    level.time += 200;
    level.framenum++;
    jass_callbyname(level.vm, "StartControl", false);
    jass_callbyname(level.vm, "SeekLocal", false);
    T_EQ(seek_capture.recipient, &g_edicts[1]);
    T_EQ(seek_capture.fields, 5u);
    T_EQ(seek_capture.packet[4], 3900);
    T_EQ(seek_capture.broadcasts, 0u);
    seek_capture.fields = 0;
    level.time += 100;
    jass_callbyname(level.vm, "CheckPlaying", false);
    jass_callbyname(level.vm, "SeekAndRead", false);
    T_EQ(seek_capture.fields, 5u);
    T_EQ(seek_capture.broadcasts, 1u);
    T_EQ(seek_capture.packet[0], svc_sound_control);
    T_EQ(seek_capture.packet[1], SOUND_CONTROL_SEEK);
    T_EQ((uint32_t)seek_capture.packet[2], seek_capture.starts[0].group);
    T_EQ((uint32_t)seek_capture.packet[3], seek_capture.starts[0].sequence);
    T_EQ(seek_capture.packet[4], 2800);
    T_NE(seek_capture.starts[0].group, seek_capture.starts[1].group);

    level.time += 599;
    jass_callbyname(level.vm, "CheckPlaying", false);
    level.time++;
    jass_callbyname(level.vm, "CheckFinished", false);
    T_ASSERT(!jass_rterror_pending(level.vm));
    T_EQ(seek_capture.fields, 5u);
    T_EQ(seek_capture.started, 3u);
    T_EQ(seek_capture.starts[2].group, seek_capture.starts[0].group);
    T_EQ(seek_capture.starts[2].sequence, seek_capture.starts[0].sequence + 1);
    level.time += 600;
    jass_callbyname(level.vm, "CheckPlaying", false);
    T_ASSERT(!jass_rterror_pending(level.vm));

    game_test_media = media;
    gi.Write = write;
    gi.multicast = multicast;
    gi.unicast = unicast;
}
#endif
