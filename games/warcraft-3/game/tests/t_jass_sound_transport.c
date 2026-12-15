#ifdef BZ_TESTS
#include "t_utils.h"
#include "audio/script_playback.h"

static unsigned script_sound_starts;
static unsigned script_sound_control_writes;
static unsigned script_sound_control_broadcasts;
static multicast_t script_sound_control_delivery;
static soundPlayback_t script_sound_playbacks[8];
static int32_t script_sound_control[16];

static int script_sound_index(cstring_t path) {
    if (!strcmp(path, "TestUI\\Sounds\\stop-a.wav")) return 21;
    if (!strcmp(path, "TestUI\\Sounds\\stop-b.wav")) return 22;
    return 0;
}

static void script_sound_started(vec3_t const *origin, edict_t *ent, int channel, int index, float gain,
                                 float attenuation, float offset, soundPolicy_t const *policy,
                                 soundPlayback_t *playback) {
    static uint32_t next_group;
    if (index != 21 && index != 22) return;
    if (!playback->group) playback->group = ++next_group;
    if (script_sound_starts < sizeof(script_sound_playbacks) / sizeof(*script_sound_playbacks))
        script_sound_playbacks[script_sound_starts++] = *playback;
}

static void script_sound_control_write(pfWriteType_t type, void const *value) {
    if (script_sound_control_writes >= sizeof(script_sound_control) / sizeof(*script_sound_control)) return;
    if (type == PF_FLOAT) script_sound_control[script_sound_control_writes++] = lroundf(*(float const *)value * 100);
    else memcpy(&script_sound_control[script_sound_control_writes++], value, sizeof(int32_t));
}

static void script_sound_control_multicast(vec3_t const *origin, multicast_t delivery) {
    script_sound_control_broadcasts++;
    script_sound_control_delivery = delivery;
}

TEST(wc3_jass_sound_transport, an_abrupt_stop_reaches_playback_and_leaves_an_unrelated_handle_started) {
    gameTestMedia_t const media = game_test_media;
    __typeof__(gi.Write) const write = gi.Write;
    __typeof__(gi.multicast) const multicast = gi.multicast;
    reset_entities();
    setup_test_world();
    script_sound_starts = script_sound_control_writes = script_sound_control_broadcasts = 0;
    game_test_media.SoundIndex = script_sound_index;
    game_test_media.SoundPlayback = script_sound_started;
    gi.Write = script_sound_control_write;
    gi.multicast = script_sound_control_multicast;

    T_ASSERT(run_test_jass(
        "globals\n"
        "    sound primary = null\n"
        "    sound independent = null\n"
        "endglobals\n"
        "function StopPrimary takes nothing returns nothing\n"
        "    call StopSound(primary, false, false)\n"
        "    call BJassAssert(not GetSoundIsPlaying(primary), \"abrupt readback is false\")\n"
        "    call BJassAssert(GetSoundIsPlaying(independent), \"the independent handle still plays\")\n"
        "    call StartSound(primary)\n"
        "    call BJassAssert(GetSoundIsPlaying(primary), \"immediate restart reads playing\")\n"
        "endfunction\n"
        "function StartPrimary takes nothing returns nothing\n"
        "    call StartSound(primary)\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "    set primary = CreateSound(\"TestUI\\\\Sounds\\\\stop-a.wav\", false, false, false, 10, 1000, \"\")\n"
        "    set independent = CreateSound(\"TestUI\\\\Sounds\\\\stop-b.wav\", false, false, false, 10, 1000, \"\")\n"
        "    call SetSoundDuration(primary, 3000)\n"
        "    call SetSoundDuration(independent, 5000)\n"
        "    call StartSound(primary)\n"
        "    call StartSound(independent)\n"
        "endfunction\n"));
    T_EQ(script_sound_starts, 2u);
    script_sound_control_writes = script_sound_control_broadcasts = 0;
    level.time += 500;
    level.framenum++;
    jass_callbyname(level.vm, "StartPrimary", false);
    T_EQ(script_sound_starts, 2u);
    /* Let the primary finish to obtain a genuine second sequence while the independent voice is live. */
    level.time += 2600;
    level.framenum++;
    jass_callbyname(level.vm, "StartPrimary", false);
    T_EQ(script_sound_starts, 3u);
    jass_callbyname(level.vm, "StopPrimary", false);
    T_ASSERT(!jass_rterror_pending(level.vm));
    T_EQ(script_sound_starts, 4u);
    T_NE(script_sound_playbacks[0].group, script_sound_playbacks[1].group);
    T_EQ(script_sound_playbacks[0].group, script_sound_playbacks[2].group);
    T_EQ(script_sound_playbacks[0].group, script_sound_playbacks[3].group);
    T_EQ(script_sound_playbacks[0].sequence, 1u);
    T_EQ(script_sound_playbacks[2].sequence, 2u);
    T_EQ(script_sound_playbacks[3].sequence, 3u);
    T_EQ(script_sound_control_writes, 6u);
    T_EQ(script_sound_control[0], svc_sound_control);
    T_EQ(script_sound_control[1], SOUND_CONTROL_STOP);
    T_EQ((uint32_t)script_sound_control[2], script_sound_playbacks[0].group);
    T_EQ(script_sound_control[3], 2);
    T_EQ(script_sound_control[4], 0);
    T_EQ(script_sound_control[5], 0);
    T_EQ(script_sound_control_broadcasts, 1u);
    if (script_sound_control_broadcasts) T_EQ(script_sound_control_delivery, MULTICAST_ALL_R);

    gi.Write = write;
    gi.multicast = multicast;
    game_test_media = media;
}

TEST(wc3_jass_sound_transport, script_fade_pitch_and_file_admission_have_separate_readbacks) {
    gameTestMedia_t const media = game_test_media;
    __typeof__(gi.Write) const write = gi.Write;
    __typeof__(gi.multicast) const multicast = gi.multicast;
    reset_entities();
    setup_test_world();
    script_sound_starts = script_sound_control_writes = script_sound_control_broadcasts = 0;
    game_test_media.SoundIndex = script_sound_index;
    game_test_media.SoundPlayback = script_sound_started;
    gi.Write = script_sound_control_write;
    gi.multicast = script_sound_control_multicast;

    T_ASSERT(run_test_jass(
        "globals\n"
        "    sound paced = null\n"
        "    sound repeated = null\n"
        "endglobals\n"
        "function Later takes nothing returns nothing\n"
        "    call BJassAssert(not GetSoundIsPlaying(paced), \"pitched elapsed time reached source duration\")\n"
        "    call StopSound(repeated, false, true)\n"
        "    call BJassAssert(GetSoundIsPlaying(repeated), \"fade reads playing at the call\")\n"
        "endfunction\n"
        "function AfterFade takes nothing returns nothing\n"
        "    call BJassAssert(not GetSoundIsPlaying(repeated), \"fade finished\")\n"
        "    call StartSound(repeated)\n"
        "    call StopSound(repeated, true, true)\n"
        "    call BJassAssert(not GetSoundIsPlaying(repeated), \"dispose invalidates while the voice fades\")\n"
        "    call StartSound(repeated)\n"
        "    call BJassAssert(not GetSoundIsPlaying(repeated), \"disposed handle cannot restart\")\n"
        "    call StartSound(paced)\n"
        "    call StopSound(paced, true, true)\n"
        "    call BJassAssert(not GetSoundIsPlaying(paced), \"zero-rate fade still disposes the handle\")\n"
        "    call StartSound(paced)\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "    local sound sameFile = CreateSound(\"TestUI\\\\Sounds\\\\stop-a.wav\", false, false, false, 10, 0, \"\")\n"
        "    set paced = CreateSound(\"TestUI\\\\Sounds\\\\stop-a.wav\", false, false, false, 10, 0, \"\")\n"
        "    set repeated = CreateSound(\"TestUI\\\\Sounds\\\\stop-b.wav\", true, false, false, 10, 100, \"\")\n"
        "    call SetSoundDuration(paced, 3000)\n"
        "    call SetSoundDuration(sameFile, 3000)\n"
        "    call SetSoundDuration(repeated, 3000)\n"
        "    call SetSoundPitch(paced, 0.5)\n"
        "    call SetSoundPitch(paced, 1.0)\n"
        "    call StartSound(paced)\n"
        "    call StartSound(sameFile)\n"
        "    call BJassAssert(GetSoundIsPlaying(paced), \"the first start of the file plays\")\n"
        "    call BJassAssert(not GetSoundIsPlaying(sameFile), \"the same-frame duplicate was refused\")\n"
        "    call BJassAssert(GetSoundDuration(paced) == 3000, \"pitch preserves source duration\")\n"
        "    call StopSound(paced, false, true)\n"
        "    call BJassAssert(GetSoundIsPlaying(paced), \"a zero-rate fade leaves playback running\")\n"
        "    call SetSoundPitch(paced, 2.0)\n"
        "    call StartSound(repeated)\n"
        "endfunction\n"));
    T_EQ(script_sound_starts, 2u);
    T_FEQ(script_sound_playbacks[0].rate, 0.5f, 0.0001f);
    T_EQ(script_sound_playbacks[1].flags, SOUND_PLAYBACK_LOOP);
    T_EQ(script_sound_control_writes, 5u);
    T_EQ(script_sound_control[1], SOUND_CONTROL_RATE);
    T_EQ(script_sound_control[4], 200);
    script_sound_control_writes = 0;
    level.time += 1500;
    jass_callbyname(level.vm, "Later", false);
    T_EQ(script_sound_control_writes, 7u);
    T_EQ(script_sound_control[1], SOUND_CONTROL_STOP);
    T_EQ(script_sound_control[4], 100);
    T_EQ(script_sound_control[5], 1);
    T_EQ(script_sound_control[6], 20);
    script_sound_control_writes = 0;
    level.time += 200;
    level.framenum++;
    jass_callbyname(level.vm, "AfterFade", false);
    T_ASSERT(!jass_rterror_pending(level.vm));
    T_EQ(script_sound_starts, 4u);
    T_EQ(script_sound_control_writes, 7u);
    T_EQ(script_sound_control[3], 2);
    T_EQ(script_sound_control[6], 20);

    gi.Write = write;
    gi.multicast = multicast;
    game_test_media = media;
}

TEST(wc3_jass_sound_transport, a_restored_handle_starts_at_neutral_pitch_with_a_new_group) {
    gameTestMedia_t const media = game_test_media;
    PATHSTR save;
    strlcpy(save, Test_TempPath("script-sound-pitch.bin"), sizeof(save));
    reset_entities();
    setup_test_world();
    script_sound_starts = 0;
    game_test_media.SoundIndex = script_sound_index;
    game_test_media.SoundPlayback = script_sound_started;

    T_ASSERT(run_test_jass(
        "globals\n"
        "    sound preserved = null\n"
        "endglobals\n"
        "function StartPreserved takes nothing returns nothing\n"
        "    call StartSound(preserved)\n"
        "    call BJassAssert(GetSoundIsPlaying(preserved), \"the saved handle remains usable\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "    set preserved = CreateSound(\"TestUI\\\\Sounds\\\\stop-a.wav\", false, false, false, 10, 100, \"\")\n"
        "    call SetSoundDuration(preserved, 3000)\n"
        "    call SetSoundPitch(preserved, 0.5)\n"
        "endfunction\n"));
    T_ASSERT(WriteGame(save));
    jass_callbyname(level.vm, "StartPreserved", false);
    T_EQ(script_sound_starts, 1u);
    T_FEQ(script_sound_playbacks[0].rate, 0.5f, 0.0001f);
    /* A server load spawns a fresh map before reading its saved VM. */
    G_ResetScriptPlayback();
    T_ASSERT(ReadGame(save));
    jass_callbyname(level.vm, "StartPreserved", false);
    T_ASSERT(!jass_rterror_pending(level.vm));
    T_EQ(script_sound_starts, 2u);
    T_NE(script_sound_playbacks[0].group, script_sound_playbacks[1].group);
    T_EQ(script_sound_playbacks[1].sequence, 1u);
    T_FEQ(script_sound_playbacks[1].rate, 1.0f, 0.0001f);

    remove(save);
    game_test_media = media;
}
#endif
