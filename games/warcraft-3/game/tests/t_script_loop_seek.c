#ifdef BZ_TESTS
#include "t_utils.h"

static soundPlayback_t sls_start;
static int32_t sls_packet[5];
static unsigned sls_fields;

static int sls_index(cstring_t path) { return !strcmp(path, "tones.wav") ? 39 : 0; }

static void sls_play(vec3_t const *origin, edict_t *ent, int channel, int index, float gain, float attenuation,
                     float offset, soundPolicy_t const *policy, soundPlayback_t *playback) {
    playback->group = 42;
    sls_start = *playback;
}

static void sls_write(pfWriteType_t type, void const *data) {
    if (sls_fields < 5) memcpy(&sls_packet[sls_fields], data, sizeof(int32_t));
    sls_fields++;
}

static void sls_send(vec3_t const *origin, multicast_t delivery) { T_EQ(delivery, MULTICAST_ALL_R); }

TEST(wc3_script_loop_seek, seek_after_wrap_keeps_the_same_loop_alive) {
    gameTestMedia_t const media = game_test_media;
    __typeof__(gi.Write) const write = gi.Write;
    __typeof__(gi.multicast) const multicast = gi.multicast;
    reset_entities();
    setup_test_world();
    sls_fields = 0;
    sls_start = (soundPlayback_t){0};
    game_test_media.SoundIndex = sls_index;
    game_test_media.SoundPlayback = sls_play;
    gi.Write = sls_write;
    gi.multicast = sls_send;
    T_ASSERT(run_test_jass(
        "globals\n"
        "  sound voice = null\n"
        "endglobals\n"
        "function Forward takes nothing returns nothing\n"
        "  call SetSoundPlayPosition(voice, 2500)\n"
        "endfunction\n"
        "function Backward takes nothing returns nothing\n"
        "  call SetSoundPlayPosition(voice, 500)\n"
        "  call BJassAssert(GetSoundIsPlaying(voice), \"loop survives both seeks\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  set voice = CreateSound(\"tones.wav\", true, false, false, 10, 10, \"\")\n"
        "  call SetSoundDuration(voice, 4000)\n"
        "  call StartSound(voice)\n"
        "endfunction\n"));
    T_ASSERT(sls_start.flags & SOUND_PLAYBACK_LOOP);
    FOR_LOOP(i, 2) {
        level.time += i ? 3000 : 5000;
        sls_fields = 0;
        jass_callbyname(level.vm, i ? "Backward" : "Forward", false);
        T_ASSERT(!jass_rterror_pending(level.vm));
        T_EQ(sls_fields, 5u);
        T_EQ(sls_packet[0], svc_sound_control);
        T_EQ(sls_packet[1], SOUND_CONTROL_SEEK);
        T_EQ((uint32_t)sls_packet[2], sls_start.group);
        T_EQ((uint32_t)sls_packet[3], sls_start.sequence);
        T_EQ(sls_packet[4], i ? 500 : 2500);
    }
    game_test_media = media;
    gi.Write = write;
    gi.multicast = multicast;
}
#endif
