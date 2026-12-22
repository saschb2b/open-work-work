/*
 * test_startup.c - what the engine sets up at start, in the test-commands binary after test_commands.c (whose
 * test_commands_setup() it shares): the video modes, cvar aliases and registered cvars, and the maps of a Reign of
 * Chaos install's Setup.mpq. They run after the map list tests, as the Setup.mpq maps stay registered.
 */
#include <stdio.h>
#include <string.h>
#include "common.h"
#include "test.h"
#include "common/video_modes.h"

void test_commands_setup(void);

TEST(video_modes, invalid_index_uses_safe_default) {
    T_EQ(video_mode_get(-1)->width, (uint32_t)640); T_EQ(video_mode_get(99)->height, (uint32_t)480);
    T_EQ(video_mode_get(2)->width, (uint32_t)1024); T_EQ(video_mode_get(2)->height, (uint32_t)768);
}

TEST(video_modes, steam_deck_mode_is_appended_without_renumbering_existing_modes) {
    uint32_t steam_deck_mode = video_mode_count() - 1;

    T_EQ(video_mode_count(), (uint32_t)14);
    T_EQ(video_mode_get(5)->width, (uint32_t)1280);
    T_EQ(video_mode_get(5)->height, (uint32_t)960);
    T_EQ(video_mode_get((int)steam_deck_mode)->width, (uint32_t)1280);
    T_EQ(video_mode_get((int)steam_deck_mode)->height, (uint32_t)800);
}

/* Runs the shipped config.cfg as a start does (test_gameplay_options_cvars.c too). The shipped game overrides the
 * engine's cursor. Leave the engine default intact for the commands tests. */
void test_commands_shipped_config(void);
void test_commands_shipped_config(void) {
    PATHSTR cursor;
    snprintf(cursor, sizeof(cursor), "%s", Cvar_String("r_cursor", ""));
    T_ASSERT(Cvar_LoadConfig("games/warcraft-3/share/config.cfg"));
    Cbuf_Execute();
    Cvar_Set("r_cursor", cursor);
}

TEST(video_modes, wc3_defaults_to_native_fullscreen_with_vid_mode_fallback) {
    test_commands_setup();
    Cvar_Set("vid_native", "0");
    Cvar_Set("vid_fullscreen", "0");
    Cvar_Set("vid_mode", "0");

    test_commands_shipped_config();

    T_STREQ(Cvar_String("vid_native", NULL), "1");
    T_STREQ(Cvar_String("vid_fullscreen", NULL), "1");
    T_STREQ(Cvar_String("vid_mode", NULL), "4");
    T_STREQ(Cvar_String("cl_gamepad_start_dpad_up_action", NULL), "cmd menu_save_quick");
    T_STREQ(Cvar_String("cl_gamepad_start_tap_action", NULL), "cmd menu");
}

TEST(video_modes, shipped_defaults_allow_explicit_override) {
    cstring_t args[] = { "test_commands", "+set", "vid_mode", "0" };

    test_commands_setup();
    Cvar_Set("vid_mode", "0");
    test_commands_shipped_config();
    T_STREQ(Cvar_String("vid_mode", NULL), "4");
    COM_InitArgv(4, args);
    Cbuf_AddEarlyCommands(true);
    T_STREQ(Cvar_String("vid_mode", NULL), "0");
}

TEST(commands, game_defaults_preserve_saved_and_command_line_overrides) {
    cstring_t args[] = { "openwarcraft3", "+set", "com_maxfps", "120" };
    test_commands_setup();
    Cvar_Set("map", ""); /* as Com_Init leaves it; another test's map, or none yet, depended on the order */
    Cvar_Init();
    T_STREQ(Cvar_String("map", NULL), ""); /* the defaults select no map */
    T_STREQ(Cvar_String("wc3_load_units_from_map_data", NULL), "0");
    T_STREQ(Cvar_String("wc3_cheat_starting_resources", NULL), "0");
    T_STREQ(Cvar_String("com_maxfps", NULL), "64");
    T_EQ(Cvar_Flags("com_maxfps") & (CVAR_UI | CVAR_ARCHIVE), CVAR_UI | CVAR_ARCHIVE);
    Cmd_ExecuteString("seta com_maxfps 90");
    T_STREQ(Cvar_String("com_maxfps", NULL), "90");
    COM_InitArgv(4, args);
    Cbuf_AddEarlyCommands(true);
    T_STREQ(Cvar_String("com_maxfps", NULL), "120");
    Cvar_EndConfig();
}

TEST(commands, cvar_alias_preserves_override_order_and_one_archived_value) {
    test_commands_setup();
    Cvar_Init();
    Cvar_Set("test_camera_speed", "1400");
    Cmd_ExecuteString("cvar_alias test_old_camera_speed test_camera_speed");
    Cmd_ExecuteString("seta test_old_camera_speed 900");
    T_STREQ(Cvar_String("test_camera_speed", ""), "900");
    T_ASSERT(Cvar_Get("test_camera_speed", "", 0)->flags & CVAR_ARCHIVE);
    Cmd_ExecuteString("set test_camera_speed 700");
    T_STREQ(Cvar_String("test_old_camera_speed", ""), "700");
    T_EQ(Cvar_Get("test_old_camera_speed", "", 0), Cvar_Get("test_camera_speed", "", 0));
    Cvar_EndConfig();
    Cmd_ExecuteString("cvar_alias test_late_camera_alias test_camera_speed");
    T_NULL(Cvar_String("test_late_camera_alias", NULL));
    Cmd_ExecuteString("set test_old_camera_speed 600");
    T_STREQ(Cvar_String("test_camera_speed", ""), "600");
}

TEST(commands, cvar_alias_migrates_early_settings_and_rejects_retargeting) {
    test_commands_setup();
    Cvar_Init();
    Cvar_Get("test_early_speed", "123", CVAR_ARCHIVE);
    Cvar_Set("test_new_speed", "456");
    Cmd_ExecuteString("cvar_alias test_early_speed test_new_speed");
    T_STREQ(Cvar_String("test_new_speed", ""), "123");
    T_ASSERT(Cvar_Get("test_new_speed", "", 0)->flags & CVAR_ARCHIVE);
    Cvar_Set("test_other_speed", "789");
    Cmd_ExecuteString("cvar_alias test_early_speed test_other_speed");
    T_STREQ(Cvar_String("test_early_speed", ""), "123");
    Cmd_ExecuteString("cvar_alias test_new_speed test_early_speed");
    T_STREQ(Cvar_String("test_new_speed", ""), "123");
    Cvar_EndConfig();
}

/* The server reads sv_rate every snapshot; like the other sv_ cvars it is registered with a default and a description
 * so `set`, cvarlist and the config file know it. */
TEST(commands, sv_rate_is_registered_unlimited_by_default) {
    test_commands_setup();
    Cvar_Init();
    T_STREQ(Cvar_String("sv_rate", NULL), "0");
    T_NOT_NULL(Cvar_Get("sv_rate", "", 0)->description);
    Cvar_EndConfig();
}

/* Profiling is an explicit console control, with an inverse and no persistence into ordinary play. */
TEST(commands, renderer_profile_is_registered_and_not_archived) {
    test_commands_setup();
    Cvar_Init();
    T_STREQ(Cvar_String("r_profile", NULL), "0");
    Cmd_ExecuteString("r_profile 2");
    T_STREQ(Cvar_String("r_profile", NULL), "2");
    T_NOT_NULL(Cvar_Get("r_profile", "", 0)->description);
    T_ASSERT(!(Cvar_Flags("r_profile") & CVAR_ARCHIVE));
    Cmd_ExecuteString("r_profile 0");
    T_STREQ(Cvar_String("r_profile", NULL), "0");
    Cvar_EndConfig();
}

/* The in-game Options dialog's Video and Image Quality rows are game-authored controls: the client edits only cvars their
 * owner offered to such UI (CVAR_UI), so each of them carries the flag (docs/video-and-graphics-options.md). */
TEST(commands, video_and_graphics_options_cvars_are_offered_to_ui) {
    static cstring_t const names[] = {
        "r_gamma", "com_maxfps", "r_vsync", "r_render_scale", "r_upscale", "scr_showfps",
        "r_particles", "r_unit_shadows", "r_lighting", "r_water", "r_fxaa", "r_anisotropy", "r_sharpen",
    };
    test_commands_setup();
    Cvar_Init();
    FOR_LOOP(i, sizeof(names) / sizeof(*names)) T_ASSERT((Cvar_Flags(names[i]) & (CVAR_UI | CVAR_ARCHIVE)) == (CVAR_UI | CVAR_ARCHIVE));
    T_ASSERT(!(Cvar_Flags("r_profile") & CVAR_UI));
    T_STREQ(Cvar_String("scr_showfps", NULL), "0");
    Cvar_EndConfig();
}

#if BZ_COMPAT_WORKAROUNDS
typedef struct {
    bool lost_temple;
    bool scenario;
    bool campaign;
} setup_map_list_state_t;

static void check_setup_map_list(cstring_t path, void *userData) {
    setup_map_list_state_t *state = userData;
    if (!strcasecmp(path, "Maps\\(4)LostTemple.w3m")) state->lost_temple = true;
    if (!strcasecmp(path, "Maps\\Scenario\\(1)TheDeathSheep.w3m")) state->scenario = true;
    if (strstr(path, "NotForCustomGames")) state->campaign = true;
}

TEST(commands, roc_setup_mpq_maps_are_discovered_and_loaded_without_campaigns) {
    static uint8_t const map_info[] = "W3I fixture from embedded map";
    static char const installer_manifest[] = "String Build = \"Files100\";\r\n";
    static char const melee_manifest[] = "\"(4)LostTemple.w3m\"\r\n";
    static char const scenario_manifest[] = "\"(1)TheDeathSheep.w3m\"\r\n";
    static char const absent_campaign[] = "campaign payload";
    cstring_t const nested_path = Test_TempPath("setup-map-fixture.w3m");
    cstring_t const setup_path = Test_TempPath("Setup.mpq");
    uint8_t *nested_data = NULL;
    long nested_size;
    FILE *file;
    handle_t archive = NULL;
    handle_t setup_archive = NULL;
    setup_map_list_state_t listed = { 0 };
    uint32_t read_size = 0;
    uint8_t *read_data;

    test_commands_setup();
    T_ASSERT(SFileCreateArchive(nested_path, 0, 8, &archive));
    if (!archive) return;
    T_ASSERT(SFileAddFileFromBuffer(archive, "war3map.w3i", map_info, sizeof(map_info)));
    T_ASSERT(SFileCloseArchive(archive));
    archive = NULL;
    file = fopen(nested_path, "rb");
    T_NOT_NULL(file);
    if (!file) return;
    T_ASSERT(fseek(file, 0, SEEK_END) == 0);
    nested_size = ftell(file);
    T_ASSERT(nested_size > 0);
    T_ASSERT(fseek(file, 0, SEEK_SET) == 0);
    if (nested_size > 0) {
        nested_data = malloc((size_t)nested_size);
        T_NOT_NULL(nested_data);
        if (nested_data) T_EQ(fread(nested_data, 1, (size_t)nested_size, file), (size_t)nested_size);
    }
    fclose(file);
    if (!nested_data || nested_size <= 0) { free(nested_data); return; }

    T_ASSERT(SFileCreateArchive(setup_path, 0, 16, &setup_archive));
    if (!setup_archive) { free(nested_data); return; }
    T_ASSERT(SFileAddFileFromBuffer(setup_archive, "SetupDat\\inst_files.ins",
                                    installer_manifest, sizeof(installer_manifest) - 1));
    T_ASSERT(SFileAddFileFromBuffer(setup_archive, "SetupDat\\maps.lst",
                                    melee_manifest, sizeof(melee_manifest) - 1));
    T_ASSERT(SFileAddFileFromBuffer(setup_archive, "SetupDat\\Scenario.lst",
                                    scenario_manifest, sizeof(scenario_manifest) - 1));
    T_ASSERT(SFileAddFileFromBuffer(setup_archive, "Files100\\Maps\\(4)LostTemple.w3m",
                                    nested_data, (uint32_t)nested_size));
    T_ASSERT(SFileAddFileFromBuffer(setup_archive,
                                    "Files100\\Maps\\Scenario\\(1)TheDeathSheep.w3m",
                                    absent_campaign, sizeof(absent_campaign) - 1));
    T_ASSERT(SFileAddFileFromBuffer(setup_archive,
                                    "Files100\\Maps\\Campaign\\NotForCustomGames.w3m",
                                    absent_campaign, sizeof(absent_campaign) - 1));
    free(nested_data);
    T_ASSERT(SFileCloseArchive(setup_archive));
    handle_t mounted = FS_AddArchive(setup_path);
    T_NOT_NULL(mounted);

    FS_RegisterArchiveMapSource("Setup.mpq", "SetupDat\\maps.lst", "Maps\\", "Files100\\Maps\\");
    FS_RegisterArchiveMapSource("Setup.mpq", "SetupDat\\Scenario.lst", "Maps\\Scenario\\",
                                "Files100\\Maps\\Scenario\\");

    FS_ListMaps(check_setup_map_list, &listed);
    T_ASSERT(listed.lost_temple);
    T_ASSERT(listed.scenario);
    T_ASSERT(!listed.campaign);
    T_ASSERT(FS_FileExists("Maps\\(4)LostTemple.w3m"));
    read_data = FS_ReadFile("Maps\\(4)LostTemple.w3m\\war3map.w3i", &read_size);
    T_NOT_NULL(read_data);
    if (read_data) {
        T_EQ(read_size, sizeof(map_info));
        T_ASSERT(!memcmp(read_data, map_info, sizeof(map_info)));
        FS_FreeFile(read_data);
    }
    if (mounted) FS_RemoveArchive(mounted); /* later map lists must not include the two installer maps */
    remove(nested_path);
}
#endif
