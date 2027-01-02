/*
 * test_commands.c — Quake-style command and map resolver coverage.
 */

#include <stdio.h>
#include <string.h>
#include <time.h>
#ifdef _WIN32
#include <sys/utime.h>
#else
#include <utime.h>
#endif

#include "common.h"
#include "common/sys_path.h"
#include "test.h"

/* The focused command harness does not link common/main.c's server thread; joins are counted. */
static uint32_t server_thread_joins;
void Com_ServerWorkerShutdown(void) {}
void Com_ServerWorkerJoin(void) { server_thread_joins++; }
bool Com_ServerWorkerBusy(void) { return false; }

static PATHSTR last_loading_map;
static PATHSTR last_sv_map;
static PATHSTR last_load_name;
static PATHSTR last_load_map;
static PATHSTR last_connect_host;
static char last_forwarded[1024];
static uint32_t forwarded_count;
static bool command_tests_initialized;
static bool late_command_called;
static bool save_map_readable;
static bool load_game_ok;
static bool load_multiplayer; /* the last load was a multiplayer save's (SV_LoadMultiplayerGame) */
static uint32_t control_groups_load_calls;
static PATHSTR last_control_groups_load;
static unsigned short last_connect_port;

extern bool cl_screenshot_pending;
extern uint32_t cl_screenshot_delay;
void CL_Screenshot_f(void);
bool CL_ScreenshotReady(void);

void Key_Init(void) {
}

void Key_WriteBindings(FILE *file) {
    (void)file;
}

void Key_BeginConfigs(void) {}
void Key_KeepDefaults(void) {}
void Key_DropRetired(void) {}

void Cmd_ForwardToServer(cstring_t text) {
    forwarded_count++;
    snprintf(last_forwarded, sizeof(last_forwarded), "%s", text ? text : "");
}

void CL_SetGameplayBindings(void) {
}

void CL_Connect(cstring_t host, unsigned short port) {
    snprintf(last_connect_host, sizeof(last_connect_host), "%s", host ? host : "");
    last_connect_port = port;
}

void CL_BeginLoadingMap(cstring_t mapName) {
    snprintf(last_loading_map, sizeof(last_loading_map), "%s", mapName ? mapName : "");
}

void CL_ControlGroupsLoad(cstring_t name) {
    control_groups_load_calls++;
    snprintf(last_control_groups_load, sizeof(last_control_groups_load), "%s", name ? name : "");
}

void CL_Shutdown(void) {
}

void SV_Map(cstring_t pFilename) {
    snprintf(last_sv_map, sizeof(last_sv_map), "%s", pFilename ? pFilename : "");
}

bool SV_GetSaveMap(cstring_t name, string_t map, uint32_t map_size) {
    (void)name;
    if (!save_map_readable) return false;
    strlcpy(map, "Maps\\Campaign\\Human02.w3m", map_size);
    return true;
}

bool SV_LoadGame(cstring_t name, cstring_t map) {
    snprintf(last_load_name, sizeof(last_load_name), "%s", name ? name : "");
    snprintf(last_load_map, sizeof(last_load_map), "%s", map ? map : "");
    load_multiplayer = false;
    return load_game_ok;
}

bool SV_ReadMultiplayerSave(cstring_t name, saveLobby_t *out) {
    (void)name;
    memset(out, 0, sizeof(*out));
    strlcpy(out->map, "Maps\\Download\\Two Rivers.w3x", sizeof(out->map));
    return save_map_readable;
}

bool SV_LoadMultiplayerGame(cstring_t name, cstring_t map) {
    bool const ok = SV_LoadGame(name, map);
    load_multiplayer = true;
    return ok;
}

void SV_Shutdown(void) {
}

void Sys_Quit(void) {
}

static void reset_map_handoff(void) {
    last_loading_map[0] = '\0';
    last_sv_map[0] = '\0';
    last_load_name[0] = '\0';
    last_load_map[0] = '\0';
    control_groups_load_calls = 0;
    last_control_groups_load[0] = '\0';
    last_connect_host[0] = '\0';
    last_forwarded[0] = '\0';
    late_command_called = false;
    save_map_readable = load_game_ok = true;
    last_connect_port = 0;
}

static void Test_LateCommand_f(void) {
    late_command_called = true;
}

static void setup_command_tests(void) {
    if (command_tests_initialized) {
        return;
    }

    cstring_t argv[] = { "test_commands", "-config", "" };

    Com_Init(3, argv);
    T_ASSERT(FS_AddArchive("build/tests/tests.mpq") != NULL);
    reset_map_handoff();
    command_tests_initialized = true;
}

/* test_threads.c shares this harness's engine start-up and fixture archive. */
void test_commands_setup(void) { setup_command_tests(); }

TEST(commands, deferred_tail_preserves_unknown_commands_arguments_and_order) {
    char text[512];
    setup_command_tests();
    Cmd_AddCommand("test_defer", Cbuf_CopyToDefer);
    Cbuf_AddText("test_defer;set defer_order before\n");
    for (int i = 0; i < 12; i++) Cbuf_AddText("future_game_command\n");
    memset(text, 'x', sizeof(text));
    memcpy(text, "future_game_command \"", 21);
    text[sizeof(text) - 3] = '"';
    text[sizeof(text) - 2] = '\n';
    text[sizeof(text) - 1] = 0;
    Cbuf_AddText(text);
    forwarded_count = 0;
    Cbuf_Execute();
    T_EQ(forwarded_count, 0);
    Cbuf_AddText("set defer_order after\n");
    Cbuf_InsertFromDefer();
    Cbuf_Execute();
    T_EQ(forwarded_count, 13);
    text[sizeof(text) - 2] = 0;
    T_STREQ(last_forwarded, text);
    T_STREQ(Cvar_String("defer_order", ""), "after");
    Cbuf_InsertFromDefer();
    Cbuf_Execute();
    T_EQ(forwarded_count, 13);
}

TEST(commands, canceled_or_replaced_loading_discards_old_tail) {
    setup_command_tests();
    forwarded_count = 0;
    Cbuf_AddText("old_world_command\n");
    Cbuf_CopyToDefer();
    Cbuf_ClearDefer();
    Cbuf_InsertFromDefer();
    Cbuf_Execute();
    T_EQ(forwarded_count, 0);
    Cbuf_AddText("old_world_command\n");
    Cbuf_CopyToDefer();
    Cbuf_AddText("new_world_command");
    Cbuf_CopyToDefer();
    Cbuf_AddText("set defer_separator ok\n");
    Cbuf_InsertFromDefer();
    Cbuf_Execute();
    T_EQ(forwarded_count, 1);
    T_STREQ(Cvar_String("defer_separator", ""), "ok");
    T_STREQ(last_forwarded, "new_world_command");
}

TEST(commands, command_registration) {
    setup_command_tests();

    T_ASSERT(Cmd_Exists("cmdlist"));
    T_ASSERT(Cmd_Exists("load"));
    T_ASSERT(Cmd_Exists("map"));
    T_ASSERT(Cmd_Exists("maps"));
    T_ASSERT(Cmd_Exists("dir"));
    T_ASSERT(Cmd_Exists("path"));
}

/* Every command runs between server frames: one that changes server state must not race the server thread. */
TEST(commands, every_executed_command_waits_for_the_server_thread) {
    setup_command_tests();
    server_thread_joins = 0;
    Cmd_ExecuteString("cmdlist");
    T_EQ(server_thread_joins, 1u);
    Cbuf_AddText("set test_join_a 1\nset test_join_b 2\n");
    Cbuf_Execute();
    T_EQ(server_thread_joins, 3u);
}

TEST(commands, save_path_adds_one_sav_extension) {
    PATHSTR path, home;
    char expected[MAX_PATHLEN + 32];

    setup_command_tests();
    snprintf(home, sizeof(home), "%s", Test_TempPath("save-path-test"));
    FS_SetHomeDirectory(home);
    FS_SavePath("quick", path, sizeof(path));
    snprintf(expected, sizeof(expected), "%s/saves/quick.sav", home);
    T_STREQ(path, expected);
    FS_SavePath("manual.SAV", path, sizeof(path));
    snprintf(expected, sizeof(expected), "%s/saves/manual.SAV", home);
    T_STREQ(path, expected);
}

/* Linux filenames preserve UTF-8 bytes; a quoted data directory may also contain spaces. */
TEST(commands, media_paths_preserve_utf8_and_spaces) {
    PATHSTR old_home, path, resolved, root;
    uint32_t size = 0;
    setup_command_tests();
    /* Per-process root keeps the UTF-8/space components without sharing the file with a concurrent run. */
    snprintf(root, sizeof(root), "%s", Test_TempPath("Téléchargements/Games WIP/ROC"));
    snprintf(old_home, sizeof(old_home), "%s", FS_HomePath());
    FS_SetHomeDirectory(root);
    FS_UserPath("AUDIO-PATH-TEST.WAV", path, sizeof(path));
    FILE *file = Sys_Fopen(path, "wb");
    T_NOT_NULL(file);
    if (file) { T_EQ(fwrite("test", 1, 4, file), 4); fclose(file); }
    T_ASSERT(FS_AddDataDirectory(root));
    T_ASSERT(FS_ResolveLoosePath("AUDIO-PATH-TEST.WAV", resolved, sizeof(resolved)));
    T_STREQ(resolved, path);
    T_ASSERT(FS_ResolveLoosePath("Audio-Path-Test.wav", resolved, sizeof(resolved)));
    T_ASSERT(!strcasecmp(resolved, path));
    char *data = FS_ReadFile("AUDIO-PATH-TEST.WAV", &size);
    T_NOT_NULL(data);
    T_EQ(size, 4);
    if (data) T_ASSERT(!memcmp(data, "test", 4));
    FS_FreeFile(data);
    Sys_Remove(path);
    FS_SetHomeDirectory(old_home);
}

TEST(commands, save_list_returns_newest_sav_basenames_first) {
    PATHSTR older, newer, ignored;
    char list[256] = { 0 };
    FILE *file;
    cstring_t second;
#ifdef _WIN32
    struct _utimbuf times;
#else
    struct utimbuf times;
#endif
    time_t now = time(NULL);

    setup_command_tests();
    /* A private home: the listing must not see saves written by a concurrent test run. */
    FS_SetHomeDirectory(Test_TempPath("save-list-test"));
    FS_SavePath("Zulu", newer, sizeof(newer));
    FS_SavePath("alpha", older, sizeof(older));
    FS_UserPath("saves/ignored.txt", ignored, sizeof(ignored));
    remove(older);
    remove(newer);
    remove(ignored);

    file = fopen(newer, "wb"); T_NOT_NULL(file); if (file) fclose(file);
    file = fopen(older, "wb"); T_NOT_NULL(file); if (file) fclose(file);
    file = fopen(ignored, "wb"); T_NOT_NULL(file); if (file) fclose(file);

    times.actime = now - 20;
    times.modtime = now - 20;
#ifdef _WIN32
    T_EQ(_utime(older, &times), 0);
#else
    T_EQ(utime(older, &times), 0);
#endif
    times.actime = now - 10;
    times.modtime = now - 10;
#ifdef _WIN32
    T_EQ(_utime(newer, &times), 0);
#else
    T_EQ(utime(newer, &times), 0);
#endif

    T_EQ(FS_ListSaves(list, sizeof(list)), 2);
    T_STREQ(list, "Zulu");
    second = list + strlen(list) + 1;
    T_STREQ(second, "alpha");
    T_EQ(second[strlen(second) + 1], '\0');

    remove(older);
    remove(newer);
    remove(ignored);
}

TEST(commands, save_list_keeps_basenames_containing_spaces) {
    PATHSTR path;
    char list[256] = { 0 };
    FILE *file;

    setup_command_tests();
    FS_SetHomeDirectory(Test_TempPath("save-space-list-test"));
    FS_SavePath("Night Elf 04 custom save", path, sizeof(path));
    remove(path);
    file = fopen(path, "wb"); T_NOT_NULL(file);
    if (file) fclose(file);
    T_EQ(FS_ListSaves(list, sizeof(list)), 1);
    T_STREQ(list, "Night Elf 04 custom save");
    T_EQ(list[strlen(list) + 1], '\0');
    T_ASSERT(FS_DeleteSave("Night Elf 04 custom save"));
}

TEST(commands, delete_save_removes_named_save_file) {
    PATHSTR path;
    FILE *file;

    setup_command_tests();
    FS_SetHomeDirectory(Test_TempPath("save-delete-test"));
    FS_SavePath("manual", path, sizeof(path));
    remove(path);
    file = fopen(path, "wb"); T_NOT_NULL(file); if (file) fclose(file);
    T_ASSERT(FS_DeleteSave("manual"));
    T_ASSERT(!FS_FileExists(path));
}

TEST(commands, config_path_uses_home_game_directory) {
    PATHSTR path, home;
    char expected[MAX_PATHLEN + sizeof("/config.cfg")];

    setup_command_tests();
    snprintf(home, sizeof(home), "%s", Test_TempPath("config-path-test"));
    FS_SetHomeDirectory(home);
    FS_ConfigPath("config.cfg", path, sizeof(path));
    snprintf(expected, sizeof(expected), "%s/config.cfg", home);
    T_STREQ(path, expected);
}

TEST(commands, config_loader_reports_missing_files) {
    setup_command_tests();

    T_ASSERT(!Cvar_LoadConfig(Test_TempPath("config-path-test/missing.cfg")));
    {
        /* A private file keeps the shipped game config's cvars out of later tests. */
        char path[MAX_PATHLEN];
        FILE *f;
        snprintf(path, sizeof(path), "%s", Test_TempPath("config-loader-present.cfg"));
        f = fopen(path, "w");
        T_ASSERT(f != NULL);
        fputs("set test_config_loader_probe \"1\"\n", f);
        fclose(f);
        T_ASSERT(Cvar_LoadConfig(path));
        Cbuf_Execute();
        T_STREQ(Cvar_String("test_config_loader_probe", NULL), "1");
    }
}

TEST(commands, share_authored_ui_assets_are_readable) {
    uint32_t size = 0;
    handle_t data;

    setup_command_tests();
    data = FS_ReadFile("UI\\FrameDef\\OpenWarcraft3\\CampaignList.fdf", &size);
    T_NOT_NULL(data); T_ASSERT(size > 0);
    if (data) FS_FreeFile(data);
}

/* The game import now probes these same VFS rules during map spawning.
 * A mounted map MPQ must override archives/loose paths, and removing that
 * priority mount must immediately remove its private asset from lookup. */
TEST(commands, priority_archive_file_exists_tracks_map_mount) {
    static uint8_t const payload[] = { 'M', 'A', 'P' };
    cstring_t const filename = "ReplaceableTextures\\Shadows\\WC3PriorityProbe.blp";
    cstring_t const archive_path = Test_TempPath("wc3-priority-exists.mpq");
    handle_t archive = NULL;
    uint32_t size = 0;
    void *data = NULL;
    handle_t const previous = FS_GetPriorityArchive();

    setup_command_tests();
    T_ASSERT(!FS_FileExists(filename));
    T_ASSERT(SFileCreateArchive(archive_path, 0, 16, &archive));
    T_NOT_NULL(archive);
    if (!archive) return;
    T_ASSERT(SFileAddFileFromBuffer(archive, filename, payload, sizeof(payload)));
    T_ASSERT(SFileCloseArchive(archive));
    archive = NULL;
    T_ASSERT(SFileOpenArchive(archive_path, 0, 0, &archive));
    T_NOT_NULL(archive);
    if (!archive) return;
    FS_SetPriorityArchive(archive);
    T_ASSERT(FS_FileExists(filename));
    data = FS_ReadFile(filename, &size);
    T_NOT_NULL(data);
    T_EQ(size, sizeof(payload));
    if (data) {
        T_ASSERT(!memcmp(data, payload, sizeof(payload)));
        FS_FreeFile(data);
    }
    FS_SetPriorityArchive(previous);
    T_ASSERT(!FS_FileExists(filename));
    T_ASSERT(SFileCloseArchive(archive));
    remove(archive_path);
}

TEST(commands, command_and_cvar_completion) {
    char out[128];

    setup_command_tests();

    T_EQ(Cmd_CompleteCommand("cmdli", out, sizeof(out), false), 1);
    T_STREQ(out, "cmdlist");
    T_EQ(Cmd_CompleteCommand("ma", out, sizeof(out), false), 2);
    T_STREQ(out, "map");
    T_EQ(Cvar_CompleteVariable("scr_show", out, sizeof(out), false), 1);
    T_STREQ(out, "scr_showfps");
    T_ASSERT(Cvar_String("scr_showfps", NULL) != NULL);
}

TEST(commands, registered_renderer_cvar_accepts_bare_assignment) {
    setup_command_tests();
    Cvar_Set("r_stats", "0");
    Cmd_ExecuteString("r_stats 1");
    T_STREQ(Cvar_String("r_stats", NULL), "1");
}

TEST(commands, cursor_defaults_to_native_sdl) {
    setup_command_tests();
    T_STREQ(Cvar_String("r_cursor", NULL), "0");
}

TEST(commands, cursor_allows_game_authored_override) {
    cstring_t argv[] = { "test_commands", "+r_cursor", "1" };
    PATHSTR old;

    setup_command_tests();
    snprintf(old, sizeof(old), "%s", Cvar_String("r_cursor", ""));
    COM_InitArgv(3, argv);
    Cbuf_AddEarlyCommands(true);
    T_STREQ(Cvar_String("r_cursor", NULL), "1");
    Cvar_Set("r_cursor", old); /* the default cursor check may run after this override */
}

TEST(commands, data_command_line_sets_data_cvar) {
    cstring_t argv[] = { "test_commands", "-data", "tests/data dir" };

    setup_command_tests();
    Cvar_ApplyCommandLine(3, argv);

    T_STREQ(Cvar_String("data", NULL), "tests/data dir");
}

TEST(commands, tft_command_line_exposes_expansion_archives) {
    cstring_t argv[] = { "test_commands", "-tft" };

    setup_command_tests();
    Cvar_Set("fs_expansion", "0");
    Cvar_ApplyCommandLine(2, argv);

    T_STREQ(Cvar_String("fs_expansion", NULL), "1");
}

TEST(commands, roc_command_line_hides_expansion_archives) {
    cstring_t argv[] = { "test_commands", "-roc" };

    setup_command_tests();
    Cvar_Set("fs_expansion", "1");
    Cvar_ApplyCommandLine(2, argv);

    T_STREQ(Cvar_String("fs_expansion", NULL), "0");
}

TEST(commands, plus_tft_compatibility_flag_selects_expansion_early) {
    cstring_t argv[] = { "test_commands", "+tft" };

    setup_command_tests();
    reset_map_handoff();
    Cvar_Set("fs_expansion", "0");
    COM_InitArgv(2, argv);
    Cbuf_AddEarlyCommands(true);

    T_STREQ(Cvar_String("fs_expansion", NULL), "1");
    T_STREQ(COM_Argv(1), "");

    Cbuf_AddLateCommands();
    Cbuf_Execute();
    T_STREQ(last_forwarded, "");
}

TEST(commands, plus_roc_compatibility_flag_selects_base_game_early) {
    cstring_t argv[] = { "test_commands", "+roc" };

    setup_command_tests();
    reset_map_handoff();
    Cvar_Set("fs_expansion", "1");
    COM_InitArgv(2, argv);
    Cbuf_AddEarlyCommands(true);

    T_STREQ(Cvar_String("fs_expansion", NULL), "0");
    T_STREQ(COM_Argv(1), "");

    Cbuf_AddLateCommands();
    Cbuf_Execute();
    T_STREQ(last_forwarded, "");
}

TEST(commands, roc_uses_base_ai_scripts_without_dropping_localized_data) {
    setup_command_tests();
    Cvar_Set("fs_expansion", "0");
    Cvar_Set("fs_expansion_archive_prefix", "");
    T_ASSERT(FS_ArchiveFileVisible("data/War3x.mpq", "UI\\CampaignStrings_exp.txt"));
    Cvar_Set("fs_expansion_archive_prefix", "War3x");

    T_ASSERT(!FS_ArchiveFileVisible("data/War3Local.mpq", "Scripts\\human.ai"));
    T_ASSERT(!FS_ArchiveFileVisible("data/war3local.MPQ", "Scripts\\campaign.ai"));
    T_ASSERT(FS_ArchiveFileVisible("data/War3Local.mpq", "Scripts\\HumanMelee.pld"));
    T_ASSERT(FS_ArchiveFileVisible("data/War3Local.mpq", "UI\\WorldEditStrings.txt"));
    T_ASSERT(FS_ArchiveFileVisible("data/War3.mpq", "Scripts\\human.ai"));
    T_ASSERT(!FS_ArchiveFileVisible("data/War3x.mpq", "UI\\CampaignStrings_exp.txt"));
    T_ASSERT(!FS_ArchiveFileVisible("data/War3xLocal.mpq", "UI\\war3skins.txt"));
    /* The localized font lives in War3xLocal on 1.29 and RoC text needs its glyphs. */
    T_ASSERT(FS_ArchiveFileVisible("data/War3xLocal.mpq", "Fonts\\Frizqt__.ttf"));
    T_ASSERT(FS_ArchiveFileVisible("data/War3xLocal.mpq", "fonts\\FRIZQT__.TTF"));
    T_ASSERT(FS_ArchiveFileVisible("data/War3xLocal.mpq", "Fonts/Frizqt__.ttf"));
    T_ASSERT(!FS_ArchiveFileVisible("data/War3xLocal.mpq", "Fontsets\\x.txt"));

    Cvar_Set("fs_expansion", "1");
    T_ASSERT(FS_ArchiveFileVisible("data/War3Local.mpq", "Scripts\\human.ai"));
    T_ASSERT(FS_ArchiveFileVisible("data/War3x.mpq", "UI\\CampaignStrings_exp.txt"));
    T_ASSERT(FS_ArchiveFileVisible("data/War3xLocal.mpq", "UI\\war3skins.txt"));
}

static void write_probe_archive(cstring_t path, cstring_t font_path, cstring_t font,
                                cstring_t extra_font_path, cstring_t text) {
    handle_t archive = NULL;

    T_ASSERT(SFileCreateArchive(path, 0, 16, &archive));
    T_NOT_NULL(archive);
    if (!archive) return;
    T_ASSERT(SFileAddFileFromBuffer(archive, font_path, font, (uint32_t)strlen(font)));
    if (extra_font_path) {
        T_ASSERT(SFileAddFileFromBuffer(archive, extra_font_path, font, (uint32_t)strlen(font)));
    }
    T_ASSERT(SFileAddFileFromBuffer(archive, "UI\\ProbeText.txt", text, (uint32_t)strlen(text)));
    T_ASSERT(SFileCloseArchive(archive));
}

static void expect_probe_file(cstring_t name, cstring_t expected) {
    uint32_t size = 0;
    char *data = FS_ReadFile(name, &size);

    T_NOT_NULL(data);
    if (!data) return;
    T_EQ(size, strlen(expected));
    T_ASSERT(!memcmp(data, expected, strlen(expected)));
    FS_FreeFile(data);
}

/* A data folder of its own: FS_AddDataDirectory mounts every .mpq below it (CONTRIBUTING.md, Where tests write). */
TEST(commands, roc_reads_localized_fonts_with_patch_precedence) {
    setup_command_tests();
    T_EQ(Test_FreshDir(Test_TempPath("roc-fonts")), 0);
    write_probe_archive(Test_TempPath("roc-fonts/War3.mpq"), "Fonts\\ProbeFont.ttf", "BASEFONT", NULL, "BASETEXT");
    write_probe_archive(Test_TempPath("roc-fonts/War3x.mpq"), "Fonts\\TftOnly.ttf", "TFTFONT", NULL, "TFTTEXT");
    write_probe_archive(Test_TempPath("roc-fonts/wAr3XLoCaL.MPQ"), "Fonts\\ProbeFont.ttf", "LOCALFONT", "Fonts\\Localized.ttf", "LOCALTEXT");
    write_probe_archive(Test_TempPath("roc-fonts/War3Patch.mpq"), "Fonts\\ProbeFont.ttf", "PATCHFONT", NULL, "PATCHTEXT");
    T_ASSERT(FS_AddDataDirectory(Test_TempPath("roc-fonts")));

    Cvar_Set("fs_expansion_archive_prefix", "War3x");
    Cvar_Set("fs_expansion", "0");
    expect_probe_file("/fOnTs/LOCALIZED.TTF", "LOCALFONT");
    expect_probe_file("Fonts/ProbeFont.ttf", "PATCHFONT");
    expect_probe_file("UI\\ProbeText.txt", "PATCHTEXT");
    T_ASSERT(!FS_FileExists("Fonts\\TftOnly.ttf"));

    Cvar_Set("fs_expansion", "1");
    expect_probe_file("Fonts\\TftOnly.ttf", "TFTFONT");
    expect_probe_file("UI\\ProbeText.txt", "LOCALTEXT");
    Cvar_Set("fs_expansion", "0");
}

TEST(commands, dash_cvars_are_not_command_line_cvars) {
    cstring_t argv[] = { "test_commands", "-scr_showfps=0" };

    setup_command_tests();
    Cvar_Set("scr_showfps", "1");
    Cvar_ApplyCommandLine(2, argv);

    T_STREQ(Cvar_String("scr_showfps", NULL), "1");
    Cvar_Set("scr_showfps", "0");
}

TEST(commands, display_modes_require_explicit_flag) {
    cstring_t args[] = { "test_commands", "-vid_modes" };
    cstring_t other[] = { "test_commands", "-vid_modes_extra" };

    setup_command_tests();
    T_STREQ(Cvar_String("vid_modes", NULL), "0");
    Cvar_ApplyCommandLine(2, other);
    T_STREQ(Cvar_String("vid_modes", NULL), "0");
    Cvar_ApplyCommandLine(2, args);
    T_STREQ(Cvar_String("vid_modes", NULL), "1");
    Cvar_Set("vid_modes", "0");
}

TEST(commands, fast_forward_requires_explicit_flag) {
    cstring_t args[] = { "test_commands", "-com_fast_forward" };
    cstring_t other[] = { "test_commands", "-com_fast_forward_extra" };

    setup_command_tests();
    T_STREQ(Cvar_String("com_fast_forward", NULL), "0");
    Cvar_ApplyCommandLine(2, other);
    T_STREQ(Cvar_String("com_fast_forward", NULL), "0");
    Cvar_ApplyCommandLine(2, args);
    T_STREQ(Cvar_String("com_fast_forward", NULL), "1");
    Cvar_Set("com_fast_forward", "0");
}

TEST(commands, plus_cvars_apply_immediately) {
    cstring_t argv[] = { "test_commands", "+game_port", "28010", "+scr_showfps", "0" };

    setup_command_tests();
    Cvar_Set("game_port", PORT_SERVER_STRING);
    Cvar_Set("scr_showfps", "1");
    COM_InitArgv(5, argv);
    Cbuf_AddEarlyCommands(true);

    T_STREQ(Cvar_String("game_port", NULL), "28010");
    T_STREQ(Cvar_String("scr_showfps", NULL), "0");
    Cvar_Set("scr_showfps", "0"); /* the command line's value kept "1" to go back to, which a later test then read */
}

TEST(commands, obsolete_r_module_is_ignored) {
    setup_command_tests();
    T_NULL(Cvar_Set("r_module", "stdout"));
    T_NULL(Cvar_String("r_module", NULL));
}

TEST(commands, plus_map_is_early_launch_selector) {
    cstring_t argv[] = { "test_commands", "+map", "Human02" };

    setup_command_tests();
    Cvar_Set("map", "");
    reset_map_handoff();
    COM_InitArgv(3, argv);
    Cbuf_AddEarlyCommands(true);
    Cbuf_AddLateCommands();
    Cbuf_Execute();

    T_STREQ(Cvar_String("map", NULL), "Human02");
    T_STREQ(last_loading_map, "");
    T_STREQ(last_sv_map, "");
}

TEST(commands, remaining_plus_commands_run_late) {
    cstring_t argv[] = { "test_commands", "+test_late_command" };

    setup_command_tests();
    if (!Cmd_Exists("test_late_command")) {
        Cmd_AddCommand("test_late_command", Test_LateCommand_f);
    }
    late_command_called = false;
    COM_InitArgv(2, argv);
    Cbuf_AddEarlyCommands(true);
    Cbuf_AddLateCommands();
    Cbuf_Execute();

    T_ASSERT(late_command_called);
}

TEST(commands, screenshot_optional_delay_counts_rendered_frames) {
    setup_command_tests();
    if (!Cmd_Exists("screenshot")) Cmd_AddCommand("screenshot", CL_Screenshot_f);
    cl_screenshot_pending = false; cl_screenshot_delay = 0;
    Cmd_ExecuteString("screenshot 3");
    T_ASSERT(cl_screenshot_pending); T_EQ(cl_screenshot_delay, 3);
    T_ASSERT(!CL_ScreenshotReady()); T_ASSERT(!CL_ScreenshotReady()); T_ASSERT(CL_ScreenshotReady());
    T_ASSERT(!cl_screenshot_pending); T_EQ(cl_screenshot_delay, 0);
    Cmd_ExecuteString("screenshot"); T_ASSERT(CL_ScreenshotReady());
    Cmd_ExecuteString("screenshot invalid"); T_ASSERT(!cl_screenshot_pending);
}

/* fixture_maps_are_listed_from_mpq's tally; found has a bit per fixture_maps row, 64 since the list passed 32 maps */
typedef struct { uint32_t count; uint64_t found; } mapListState_t;

static cstring_t const fixture_maps[] = {
    "Maps\\Campaign\\Human02.w3m",
    "Maps\\Campaign\\Human03.w3m",
    "Maps\\FrozenThrone\\Campaign\\NightElfX04.w3x",
    "Maps\\Campaign\\Orc01.w3m",
    "Maps\\Melee\\TwinRivers.w3m",
    "Maps\\FrozenThrone\\TwinRivers.w3x",
    "Maps\\MapOverlay.w3x",
    "Maps\\Transport.w3m",
    "Maps\\FixedSettings.w3m",
    "Maps\\SlotList-forces.w3m",
    "Maps\\SlotList-fixedcpu.w3m",
    "Maps\\SlotList-plain.w3m",
    "Maps\\SlotList-solo.w3m",
    "Maps\\Launch-lobby.w3m",
    "Maps\\Launch-direct.w3m",
    "Maps\\Launch-adjustable.w3m",
    "Maps\\Launch-saved.w3m",
    "Maps\\Launch-script.w3m",
    "Maps\\Launch-props.w3m",
    "Maps\\Launch-scenario.w3m",
    "Maps\\Launch-objects.w3m",
    "Maps\\Launch-regions.w3m",
    "Maps\\Launch-weather.w3x",
    "Maps\\Launch-placed.w3m",
    "Maps\\Launch-units.w3m",
    "Maps\\Launch-resized.w3m",
    "Maps\\Launch-misc.w3m",
    "Maps\\Launch-newmap.w3m",
    "Maps\\Launch-newmap.w3x",
    "Maps\\Launch-generated.w3m",
    "Maps\\Launch-generated.w3x",
    "Maps\\Launch-sound.w3m",
    "Maps\\Launch-sound.w3x",
    "Maps\\Codec\\RoC.w3m",
    "Maps\\Codec\\TFT.w3x",
    "Maps\\Codec\\F28.w3x",
    "Maps\\Codec\\F31.w3x",
    "Maps\\Codec\\F32.w3x",
    "Maps\\Codec\\F33.w3x",
    "Maps\\Editor\\Pathing.w3m",
    "Maps\\Editor\\Pathing.w3x",
    "Maps\\Editor\\Imported.w3m",
    "Maps\\Editor\\Imported.w3x",
};

static void count_fixture_map(cstring_t path, void *userData) {
    mapListState_t *state = userData; state->count++;
    FOR_LOOP(i, sizeof(fixture_maps) / sizeof(fixture_maps[0]))
        if (!strcmp(path, fixture_maps[i])) state->found |= 1ull << i;
}

/* Nested overlay, terrain and loadable transport archives are included in the fixture map list. */
TEST(commands, fixture_maps_are_listed_from_mpq) {
    mapListState_t state = { 0 };
    uint32_t expected = sizeof(fixture_maps) / sizeof(fixture_maps[0]);
    setup_command_tests();
    T_EQ(FS_ListMaps(count_fixture_map, &state), expected);
    T_EQ(state.count, expected);
    T_EQ(state.found, (1ull << expected) - 1);
}

TEST(commands, short_map_name_resolves_from_fixture_mpq) {
    PATHSTR path;
    setup_command_tests();
    T_EQ(FS_ResolveMapPath("Human02", path, sizeof(path)), FS_MAP_RESOLVE_OK);
    T_STREQ(path, "Maps\\Campaign\\Human02.w3m");
    T_EQ(FS_ResolveMapPath("orc01", path, sizeof(path)), FS_MAP_RESOLVE_OK);
    T_STREQ(path, "Maps\\Campaign\\Orc01.w3m");
}

TEST(commands, explicit_map_path_still_resolves) {
    PATHSTR path;

    setup_command_tests();

    T_EQ(FS_ResolveMapPath("Maps/Campaign/Human02.w3m", path, sizeof(path)), FS_MAP_RESOLVE_OK);
    T_STREQ(path, "Maps\\Campaign\\Human02.w3m");
}

TEST(commands, ambiguous_short_map_name_is_rejected) {
    PATHSTR path;
    setup_command_tests();
    T_EQ(FS_ResolveMapPath("TwinRivers", path, sizeof(path)), FS_MAP_RESOLVE_AMBIGUOUS);
}

TEST(commands, map_command_uses_resolver) {
    setup_command_tests();
    reset_map_handoff();

    Cmd_ExecuteString("map Human02");

    T_STREQ(last_loading_map, "Maps\\Campaign\\Human02.w3m");
    T_STREQ(last_sv_map, "Maps\\Campaign\\Human02.w3m");
}

TEST(commands, map_command_rejects_ambiguous_short_name) {
    setup_command_tests();
    reset_map_handoff();

    Cmd_ExecuteString("map TwinRivers");

    T_STREQ(last_loading_map, "");
    T_STREQ(last_sv_map, "");
}

TEST(commands, load_command_reloads_saved_map_without_connect) {
    setup_command_tests();
    reset_map_handoff();
    Cvar_Set("dedicated", "0"); Cvar_Set("game_port", "28015");

    Cmd_ExecuteString("load quick");

    T_STREQ(last_loading_map, "Maps\\Campaign\\Human02.w3m");
    T_STREQ(last_load_name, "quick");
    T_STREQ(last_load_map, "Maps\\Campaign\\Human02.w3m");
    T_EQ(control_groups_load_calls, 1);
    T_STREQ(last_control_groups_load, "quick");
    /* Q2 load reconnects with "new" on the existing slot, not CL_Connect. */
    T_STREQ(last_connect_host, "");
}

TEST(commands, load_command_accepts_quoted_save_name_with_spaces) {
    setup_command_tests();
    reset_map_handoff();
    Cvar_Set("dedicated", "0"); Cvar_Set("game_port", "28015");

    Cmd_ExecuteString("load \"Night Elf 04 custom save\"");

    T_STREQ(last_load_name, "Night Elf 04 custom save");
    T_STREQ(last_load_map, "Maps\\Campaign\\Human02.w3m");
}

/* A LAN lobby made from a multiplayer save starts it with mpload (server/sv_lobby_load.c): the loading screen of the
 * save's map, then the server loads it; an unreadable save starts nothing. */
TEST(commands, mpload_loads_a_multiplayer_save_on_its_map) {
    setup_command_tests();
    reset_map_handoff();
    Cvar_Set("dedicated", "0");
    Cmd_ExecuteString("mpload \"Two Rivers 2\"");
    T_STREQ(last_loading_map, "Maps\\Download\\Two Rivers.w3x");
    T_STREQ(last_load_name, "Two Rivers 2");
    T_STREQ(last_load_map, "Maps\\Download\\Two Rivers.w3x");
    T_ASSERT(load_multiplayer);
    reset_map_handoff();
    save_map_readable = false;
    Cmd_ExecuteString("mpload broken");
    T_STREQ(last_loading_map, "");
    T_STREQ(last_load_name, "");
}

TEST(commands, load_command_stops_when_save_map_is_unreadable) {
    setup_command_tests();
    reset_map_handoff();
    save_map_readable = false;

    Cmd_ExecuteString("load broken");

    T_STREQ(last_loading_map, "");
    T_STREQ(last_load_name, "");
    T_STREQ(last_connect_host, "");
}
