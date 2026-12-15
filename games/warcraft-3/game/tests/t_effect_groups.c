#ifdef BZ_TESTS
#include "t_utils.h"

static int eg_packet[3], eg_fields, eg_gain[2][S_GAIN_GROUPS];

static void eg_write(pfWriteType_t type, void const *data) {
    if (eg_fields < 3 && type == PF_BYTE) eg_packet[eg_fields] = *(int32_t const *)data;
    eg_fields++;
}

static void eg_send(edict_t *recipient) {
    int const slot = recipient - g_edicts, group = eg_packet[1] - S_BUS_COUNT;
    if (slot >= 0 && slot < 2 && eg_fields == 3 && eg_packet[0] == svc_sound_bus_gain && group >= 0 && group < S_GAIN_GROUPS)
        eg_gain[slot][group] = eg_packet[2];
    eg_fields = 0;
}

TEST(wc3_effect_groups, independent_listener_gains_survive_reload) {
    __typeof__(gi.Write) const write = gi.Write;
    __typeof__(gi.unicast) const send = gi.unicast;
    cstring_t const save = Test_TempPath("effect-groups.bin");
    reset_entities();
    setup_test_world();
    G_MusicResetState();
    game.clients[0].connected = game.clients[1].connected = true;
    gi.Write = eg_write;
    gi.unicast = eg_send;
    memset(eg_gain, -1, sizeof(eg_gain));
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "    call VolumeGroupReset()\n"
        "    call VolumeGroupSetVolume(ConvertVolumeGroup(0), 0.5)\n"
        "    call VolumeGroupSetVolume(ConvertVolumeGroup(3), 0.75)\n"
        "    call VolumeGroupSetVolume(ConvertVolumeGroup(7), 0.25)\n"
        "    if GetLocalPlayer() == Player(0) then\n"
        "        call VolumeGroupSetVolume(ConvertVolumeGroup(1), 0.5)\n"
        "    endif\n"
        "    if GetLocalPlayer() == Player(1) then\n"
        "        call VolumeGroupSetVolume(ConvertVolumeGroup(2), 0.0)\n"
        "    endif\n"
        "endfunction\n"));
    for (int channel = 1; channel <= 4; channel++) T_EQ(eg_gain[0][channel], 60);
    T_EQ(eg_gain[0][9], 85);
    T_EQ(eg_gain[0][11], 112);
    T_EQ(eg_gain[0][13], -1);
    T_EQ(eg_gain[0][14], 33);
    T_EQ(eg_gain[1][4], 255);
    T_EQ(eg_gain[0][5], 255);
    T_EQ(eg_gain[1][5], 0);
    T_ASSERT(WriteGame(save));
    G_VolumeGroupReset();
    T_EQ(eg_gain[0][4], 255);
    T_EQ(eg_gain[1][5], 255);
    memset(eg_gain, -1, sizeof(eg_gain));
    T_ASSERT(ReadGame(save));
    T_EQ(eg_gain[1][9], 85);
    T_EQ(eg_gain[1][11], 112);
    T_EQ(eg_gain[1][14], 33);
    T_EQ(eg_gain[0][4], 60);
    T_EQ(eg_gain[1][4], 255);
    T_EQ(eg_gain[0][5], 255);
    T_EQ(eg_gain[1][5], 0);
    remove(save);
    gi.Write = write;
    gi.unicast = send;
}

static int eg_index(cstring_t path, cstring_t alias) { return 73; }

TEST(wc3_effect_groups, movement_damping_is_per_snapshot_and_clears_on_reset) {
    static char const data[] =
        "ID;PWXL;N;E\n"
        "C;Y1;X1;K\"SoundName\"\nC;Y1;X2;K\"FileNames\"\nC;Y1;X3;K\"Channel\"\nC;Y1;X4;K\"Volume\"\n"
        "C;Y2;X1;K\"TestRide\"\nC;Y2;X2;K\"ride.wav\"\nC;Y2;X3;K\"9\"\nC;Y2;X4;K55\nE\n";
    gameTestMedia_t const media = game_test_media;
    reset_entities();
    setup_test_world();
    G_MusicResetState();
    slkTestData_t *rows = parse_slk_string(data);
    slkTestData_t *old = G_SetSLKRows("AmbienceSounds", rows);
    game_test_media.SoundIndexAlias = eg_index;
    edict_t *unit = alloc_test_unit(FS_SLKKey("hfoo"), 0, 0);
    unit->s.sound = G_SoundLabelIndex("TestRide");
    T_EQ(unit->s.sound, 73);
    G_UpdateLoopVolumes();
    T_EQ(unit->s.sound_damp, 145);
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "    if GetLocalPlayer() == Player(0) then\n"
        "        call VolumeGroupSetVolume(ConvertVolumeGroup(0), 0.0)\n"
        "    endif\n"
        "endfunction\n"));
    entityState_t state = unit->s;
    globals.CustomizeEntity(0, unit, &state);
    T_EQ(state.sound_damp, 255);
    state = unit->s;
    globals.CustomizeEntity(1, unit, &state);
    T_EQ(state.sound_damp, 145);
    G_VolumeGroupReset();
    state = unit->s;
    globals.CustomizeEntity(0, unit, &state);
    T_EQ(state.sound_damp, 145);
    game_test_media = media;
    G_SetSLKRows("AmbienceSounds", old);
    free_slk_rows(rows);
}
#endif
