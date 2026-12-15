#ifdef BZ_TESTS
#include "t_utils.h"

static struct {
    int32_t packet[3];
    unsigned fields;
    int32_t ambient[2];
    int32_t interface[2];
    int32_t music[2];
    unsigned raw_starts;
} ambient_group_capture;

static void ambient_group_write(pfWriteType_t type, void const *data) {
    if (ambient_group_capture.fields < 3 && (type == PF_BYTE || type == PF_LONG))
        ambient_group_capture.packet[ambient_group_capture.fields] = *(int32_t const *)data;
    ambient_group_capture.fields++;
}

static void ambient_group_unicast(edict_t *recipient) {
    ptrdiff_t const slot = recipient - g_edicts;
    int32_t const *packet = ambient_group_capture.packet;
    if (slot >= 0 && slot < 2 && ambient_group_capture.fields == 3) {
        if (packet[0] == svc_sound_bus_gain && packet[1] == S_BUS_AMBIENT)
            ambient_group_capture.ambient[slot] = packet[2];
        if (packet[0] == svc_sound_bus_gain && packet[1] == S_BUS_INTERFACE)
            ambient_group_capture.interface[slot] = packet[2];
        if (packet[0] == svc_music && packet[1] == MUSIC_CMD_SET_VOLUME)
            ambient_group_capture.music[slot] = packet[2];
    }
    ambient_group_capture.fields = 0;
}

static int ambient_group_index(cstring_t path) { return !strcmp(path, "TestUI\\Sounds\\raw.wav") ? 68 : 0; }

static int ambient_group_alias_index(cstring_t path, cstring_t alias) {
    return !strcmp(path, "TestUI\\Sounds\\snore.wav") ? 69 : ambient_group_index(path);
}

static bool ambient_group_has_sleep(edict_t *target) {
    if (!unit_findstatus(target, FS_SLKKey("BUsl"))) return false;
    FILTER_EDICTS(loop, loop->goalentity == target && loop->s.sound == 69)
        if (loop->s.flags & EF_SOUND_AMBIENT) return true;
    return false;
}

static void ambient_group_raw(vec3_t const *origin, edict_t *ent, int channel, int index, float gain,
                              float attenuation, float offset, soundPolicy_t const *policy,
                              soundPlayback_t *playback) {
    if (index != 68) return;
    T_FEQ(gain, 1, 0.0001);
    T_NULL(policy);
    ambient_group_capture.raw_starts++;
}

TEST(wc3_ambient_group, the_two_listeners_keep_independent_ambient_gains_across_reset_and_reload) {
    static cstring_t const tables[] = { "AbilityBuffData", "AmbienceSounds" };
    static cstring_t const data[] = {
        "ID;PWXL;N;E\n"
        "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"Effectsoundlooped\"\nC;Y1;X3;K\"TargetArt\"\n"
        "C;Y2;X1;K\"BUsl\"\nC;Y2;X2;K\"TestSleepSnore\"\nC;Y2;X3;K\"TestUI\\Models\\anim_pulse.mdx\"\nE\n",
        "ID;PWXL;N;E\n"
        "C;Y1;X1;K\"SoundLabel\"\nC;Y1;X2;K\"FileNames\"\nC;Y1;X3;K\"DirectoryBase\"\nC;Y1;X4;K\"Volume\"\n"
        "C;Y2;X1;K\"TestSleepSnore\"\nC;Y2;X2;K\"snore.wav\"\nC;Y2;X3;K\"TestUI\\Sounds\\\"\nC;Y2;X4;K120\nE\n",
    };
    slkTestData_t *rows[2], *previous[2];
    __typeof__(gi.Write) const write = gi.Write;
    __typeof__(gi.unicast) const unicast = gi.unicast;
    gameTestMedia_t const media = game_test_media;
    cstring_t const save = Test_TempPath("wc3-ambient-volume-group.bin");

    reset_entities();
    setup_test_world();
    FOR_LOOP(i, 2) {
        rows[i] = parse_slk_string(data[i]);
        previous[i] = G_SetSLKRows(tables[i], rows[i]);
    }
    G_MusicResetState();
    game.clients[0].connected = game.clients[1].connected = true;
    memset(&ambient_group_capture, 0, sizeof(ambient_group_capture));
    ambient_group_capture.ambient[0] = ambient_group_capture.ambient[1] = -1;
    game_test_media.SoundIndex = ambient_group_index;
    game_test_media.SoundIndexAlias = ambient_group_alias_index;
    game_test_media.SoundPlayback = ambient_group_raw;
    gi.Write = ambient_group_write;
    gi.unicast = ambient_group_unicast;
    edict_t *target = alloc_test_unit(FS_SLKKey("hfoo"), 100, 0);
    target->health.value = target->health.max_value = 240;
    T_ASSERT(unit_addtimedstatus(target, "BUsl", 1, 5));
    T_ASSERT(ambient_group_has_sleep(target));

    T_ASSERT(run_test_jass(
        "function DuckFirst takes nothing returns nothing\n"
        "    if GetLocalPlayer() == Player(0) then\n"
        "        call VolumeGroupSetVolume(ConvertVolumeGroup(6), 0.5)\n"
        "    endif\n"
        "endfunction\n"
        "function MuteSecond takes nothing returns nothing\n"
        "    if GetLocalPlayer() == Player(1) then\n"
        "        call VolumeGroupSetVolume(ConvertVolumeGroup(6), 0.0)\n"
        "    endif\n"
        "endfunction\n"
        "function DuckAllToQuarter takes nothing returns nothing\n"
        "    call VolumeGroupSetVolume(ConvertVolumeGroup(6), 0.25)\n"
        "endfunction\n"
        "function DuckAllToThreeQuarters takes nothing returns nothing\n"
        "    call VolumeGroupSetVolume(ConvertVolumeGroup(6), 0.75)\n"
        "endfunction\n"
        "function ResetFirst takes nothing returns nothing\n"
        "    if GetLocalPlayer() == Player(0) then\n"
        "        call VolumeGroupReset()\n"
        "    endif\n"
        "endfunction\n"
        "function ResetAll takes nothing returns nothing\n"
        "    call VolumeGroupReset()\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "    local sound raw = CreateSound(\"TestUI\\\\Sounds\\\\raw.wav\", false, false, false, 10, 10, \"\")\n"
        "    call VolumeGroupReset()\n"
        "    call SetMusicVolume(64)\n"
        "    call VolumeGroupSetVolume(ConvertVolumeGroup(4), 0.5)\n"
        "    call VolumeGroupSetVolume(ConvertVolumeGroup(5), 0.5)\n"
        "    call DuckFirst()\n"
        "    call StartSound(raw)\n"
        "endfunction\n"));
    T_EQ(ambient_group_capture.ambient[0], 64);
    T_EQ(ambient_group_capture.ambient[1], 255);
    T_EQ(ambient_group_capture.interface[0], 60);
    T_EQ(ambient_group_capture.interface[1], 60);
    T_EQ(ambient_group_capture.music[0], 23);
    T_EQ(ambient_group_capture.music[1], 23);
    T_EQ(ambient_group_capture.raw_starts, 1u);

    jass_callbyname(level.vm, "MuteSecond", false);
    T_EQ(ambient_group_capture.ambient[0], 64);
    T_EQ(ambient_group_capture.ambient[1], 0);
    T_ASSERT(WriteGame(save));
    jass_callbyname(level.vm, "ResetFirst", false);
    T_EQ(ambient_group_capture.ambient[0], 255);
    T_EQ(ambient_group_capture.ambient[1], 0);
    T_EQ(ambient_group_capture.interface[0], 255);
    T_EQ(ambient_group_capture.interface[1], 60);
    T_EQ(game.clients[0].music.volume, 64);
    T_EQ(game.clients[1].music.volume, 64);
    jass_callbyname(level.vm, "ResetAll", false);
    T_EQ(ambient_group_capture.ambient[1], 255);

    ambient_group_capture.ambient[0] = ambient_group_capture.ambient[1] = -1;
    T_ASSERT(ReadGame(save));
    T_ASSERT(ambient_group_has_sleep(target));
    T_EQ(ambient_group_capture.ambient[0], 64);
    T_EQ(ambient_group_capture.ambient[1], 0);
    T_EQ(ambient_group_capture.interface[0], 60);
    T_EQ(ambient_group_capture.interface[1], 60);
    T_EQ(ambient_group_capture.music[0], 23);
    T_EQ(ambient_group_capture.music[1], 23);
    T_EQ(game.clients[0].music.volume, 64);
    T_EQ(game.clients[1].music.volume, 64);

    jass_callbyname(level.vm, "DuckAllToQuarter", false);
    T_EQ(ambient_group_capture.ambient[0], 21);
    T_EQ(ambient_group_capture.ambient[1], 21);
    jass_callbyname(level.vm, "DuckAllToThreeQuarters", false);
    T_EQ(ambient_group_capture.ambient[0], 128);
    T_EQ(ambient_group_capture.ambient[1], 128);
    T_EQ(ambient_group_capture.interface[0], 60);
    T_EQ(ambient_group_capture.music[0], 23);

    remove(save);
    FOR_LOOP(i, 2) {
        G_SetSLKRows(tables[i], previous[i]);
        free_slk_rows(rows[i]);
    }
    game_test_media = media;
    gi.Write = write;
    gi.unicast = unicast;
}
#endif
