/*
 * test_client_stubs.c — Global client state and stubs for standalone net tests.
 *
 * Provides the client_state, client_static, refExport_t, menuExport_t, and
 * mouseEvent_t globals that are normally defined in cl_main.c and referenced
 * by client/cl_parse.c, common/net.c, and common/msg.c.  Not a test harness
 * — these are the real global symbols the code expects.
 */
#include <string.h>
#include <strings.h>
#include <stdio.h>
#include <stdlib.h>
#include <zlib.h>

#include "../../client/client.h"
#include "../../client/cl_ground_images.h"
#include "../../client/cl_peers.h"
#ifdef BZ_TESTS
#include "shared/test.h"
#endif

struct client_state cl;
struct client_static cls;
refExport_t re;
menuExport_t menu;
mouseEvent_t mouse;
static uint64_t test_performance_counter;
uint64_t SDL_GetPerformanceCounter(void) { return ++test_performance_counter; }
uint64_t SDL_GetPerformanceFrequency(void) { return 1000; }
uint32_t test_fow_upload_calls;
uint32_t test_cursor_draw_calls;
uint32_t test_client_realtime, test_cursor_time;
uint32_t CL_RealTime(void) { return test_client_realtime; }
drawCursor_t test_cursor_presented;
bool test_mouse_captured;
/* The server-net harness has no common/main.c: the server thread's join is counted, never busy. */
uint32_t test_server_thread_joins;
void Com_ServerWorkerJoin(void) { test_server_thread_joins++; }
bool Com_ServerWorkerBusy(void) { return false; }
/* Nor common/common.c: its clock stands still unless a test moves it. */
double test_monotonic_msec;
double Com_MonotonicMilliseconds(void) { return test_monotonic_msec; }
bool CL_MouseCaptured(void) { return test_mouse_captured; }
keyCode_t CL_GamepadSlotKey(int slot, bool *sony) { (void)slot; (void)sony; return 0; }
char test_forwarded_command[128];
uint32_t test_menu_return_requests;
char test_console_message[MAX_CONSOLE_MESSAGE_LEN];
static PATHSTR test_existing_file;
static box2_t test_world_bounds;
static size2_t test_window_size;
static UICANVASPOLICY test_canvas_policy = UI_CANVAS_POLICY;
static rect_t test_ui_scene;

typedef struct { char name[64]; char value[128]; uint32_t flags; } mockCvar_t;
static mockCvar_t mock_cvars[32];
#define MOCK_CVAR_COUNT (sizeof(mock_cvars) / sizeof(mock_cvars[0]))

void test_client_stubs_clear_cvars(void) { memset(mock_cvars, 0, sizeof(mock_cvars)); }
void test_client_stubs_set_existing_file(cstring_t path) {
    snprintf(test_existing_file, sizeof(test_existing_file), "%s", path ? path : "");
}

bool FS_FileExists(cstring_t fileName) {
    return fileName && test_existing_file[0] && !strcasecmp(fileName, test_existing_file);
}

void test_client_stubs_set_world_bounds(box2_t bounds) { test_world_bounds = bounds; }
box2_t CM_GetWorldBounds(void) { return test_world_bounds; }

void test_client_stubs_set_cvar(cstring_t name, cstring_t value) {
    FOR_LOOP(i, MOCK_CVAR_COUNT) {
        if (!mock_cvars[i].name[0] || !strcmp(mock_cvars[i].name, name)) {
            snprintf(mock_cvars[i].name, sizeof(mock_cvars[i].name), "%s", name ? name : "");
            snprintf(mock_cvars[i].value, sizeof(mock_cvars[i].value), "%s", value ? value : "");
            return;
        }
    }
}

static bool mock_CameraUsesTerrainHeight(void) { return false; }
static size2_t mock_GetWindowSize(void) { return test_window_size; }
static vec2_t mock_GetTextSize(drawText_t const *text) { (void)text; return (vec2_t){ 0.01f, 0.01f }; }
static void mock_SetUIScene(rect_t const *scene) { test_ui_scene = *scene; }
/* The scene the client canvas last pushed to the renderer; tests compare it with CL_Canvas(). */
rect_t test_client_stubs_ui_scene(void) { return test_ui_scene; }
/* Stands in for the per-game hook in games/<game>/common/world_*.c. */
UICANVASPOLICY CL_GameCanvasPolicy(void) { return test_canvas_policy; }
cstring_t CL_GameOrderQueueReleaseCommand(void) { return NULL; }
void test_client_stubs_set_canvas_policy(UICANVASPOLICY policy) {
    test_canvas_policy = policy;
    CL_CanvasResolvePolicy();
}
static void mock_DrawLoadingIndicator(rect_t const *rect, uint32_t time, color32_t color) { (void)rect; (void)time; (void)color; }
static void mock_DrawFill(rect_t const *rect, color32_t color) { (void)rect; (void)color; }
/* The default: bars over units show the life, as in 1.29.2 (r_health_bar_colors 0). */
static bool mock_HealthBarColor(entityState_t const *unit, uint32_t viewer, color32_t *color) { (void)unit; (void)viewer; (void)color; return false; }
static void mock_DrawImageEx(drawImage_t const *image) { (void)image; }
static bool mock_DrawCursor(drawCursor_t const *cursor) {
    test_cursor_draw_calls++;
    test_cursor_presented = *cursor;
    test_cursor_time = cursor->time;
    return true;
}

void V_RenderView(void) {}
void V_LoadScene(void) {}
void CON_DrawConsole(void) {}
void CON_printf(cstring_t fmt, ...) {
    va_list args;

    va_start(args, fmt);
    vsnprintf(test_console_message, sizeof(test_console_message), fmt, args);
    va_end(args);
}
bool CL_GameplayInputReady(void) { return cls.state == ca_active && cls.key_dest == key_game; }
bool test_input_focused, test_mouse_over_ui; /* the window has the keyboard; the pointer is over the HUD */
bool CL_InputFocused(void) { return test_input_focused; }
bool CL_MouseOverGameplayUI(void) { return test_mouse_over_ui; }
bool CL_PlacementPointer(vec2_t *at) { (void)at; return cl.cursorEntity != NULL; }
bool CL_PlacementPoint(float x, float y, vec3_t *point) { return re.TraceLocation(&cl.viewDef, x, y, point); }
/* What other players show goes into the scene lists of client/cl_view.c, which is not linked: counted, the last kept. */
uint32_t test_scene_entities, test_scene_decals;
renderEntity_t test_scene_entity;
renderDecal_t test_scene_decal;
void V_AddEntity(renderEntity_t *ent) { test_scene_entity = *ent; test_scene_entities++; }
void V_AddDecal(renderDecal_t *decal) { test_scene_decal = *decal; test_scene_decals++; }
cstring_t CL_HeldOrderWords(void) { return ""; } /* no key is held here; cl_input.c, which reads them, is not linked */
vec2_t CL_MouseScroll(void) { return (vec2_t){0}; }
bool CL_MovieKeyEvent(keyCode_t key, bool down) { (void)key; (void)down; return false; }
bool CL_GameBuildSameTypeSelection(gameSameTypeSelection_t *selection) {
    uint32_t count = 0;
    uint32_t class_id;

    if (!selection || !selection->command || selection->command_size < 2 || !selection->visible_count)
        return false;
    class_id = cl.ents[selection->anchor].current.class_id;
    snprintf(selection->command, selection->command_size, "select %u sametype", selection->anchor);
    FOR_LOOP(i, selection->visible_count) {
        uint32_t const number = selection->visible[i];
        size_t used;
        if (!number || number == selection->anchor || number >= MAX_CLIENT_ENTITIES ||
            cl.ents[number].current.class_id != class_id || count >= MIN(selection->limit, 61)) continue;
        used = strlen(selection->command);
        if (used + 12 >= selection->command_size) break;
        snprintf(selection->command + used, selection->command_size - used, " %u", number);
        count++;
    }
    return true;
}
/* Transient-window tests exercise focus without owning a real SDL text-input session. */
void CL_SetTransientTextInput(bool enabled) { (void)enabled; }

int Cvar_Integer(cstring_t name, int fallback) {
    FOR_LOOP(i, MOCK_CVAR_COUNT) {
        if (mock_cvars[i].name[0] && !strcmp(mock_cvars[i].name, name))
            return atoi(mock_cvars[i].value);
    }
    return fallback;
}

float Cvar_Value(cstring_t name, float fallback) {
    cstring_t value = Cvar_String(name, NULL);
    return value ? (float)atof(value) : fallback;
}

cstring_t Cvar_String(cstring_t name, cstring_t fallback) {
    FOR_LOOP(i, MOCK_CVAR_COUNT) {
        if (mock_cvars[i].name[0] && !strcmp(mock_cvars[i].name, name))
            return mock_cvars[i].value;
    }
    return fallback;
}

/* Marks a mock cvar as registered with `flags`; plain test_client_stubs_set_cvar() leaves it unflagged. */
void test_client_stubs_set_cvar_flags(cstring_t name, uint32_t flags) {
    FOR_LOOP(i, MOCK_CVAR_COUNT)
        if (mock_cvars[i].name[0] && !strcmp(mock_cvars[i].name, name)) mock_cvars[i].flags = flags;
}

uint32_t Cvar_Flags(cstring_t name) {
    FOR_LOOP(i, MOCK_CVAR_COUNT)
        if (mock_cvars[i].name[0] && !strcmp(mock_cvars[i].name, name)) return mock_cvars[i].flags;
    return 0;
}

cvar_t *Cvar_Set(cstring_t name, cstring_t value) {
    test_client_stubs_set_cvar(name, value);
    return NULL;
}

void CL_ParseTEnt(sizeBuf_t *msg) { (void)msg; }
void CL_BeginLoadingMap(cstring_t mapName) { (void)mapName; cl.playerstate.client_ui_state = CLIENT_UI_LOADING; cls.state = ca_connected; cl.num_active = cl.num_modelless = 0; }
void CL_SetGameplayInput(void) { cls.key_dest = key_game; }
void CL_ReloadImageResources(void) {}
char test_disconnect_notice[128]; /* the reason of the last disconnect */
void CL_Disconnect(cstring_t reason, bool notify) {
    (void)notify;
    snprintf(test_disconnect_notice, sizeof(test_disconnect_notice), "%s", reason ? reason : "");
    cls.state = ca_disconnected;
}
void CL_EntityEvent(entityState_t const *ent) { (void)ent; }
void S_RegisterSound(cstring_t path) { (void)path; }
void S_PlaySoundFile(cstring_t path) { (void)path; }
uint32_t test_sound_packets; /* sounds the parser played (test_client_replay.c) */
soundPlayback_t test_sound_playback;
bool S_PlaySoundPlayback(cstring_t path, vec3_t const *origin, bool positioned, int channel, float volume,
                         float attenuation, float timeofs, soundPolicy_t const *policy,
                         soundPlayback_t const *playback) {
    (void)path; (void)origin; (void)positioned; (void)channel; (void)volume; (void)attenuation; (void)timeofs;
    (void)policy;
    if (!path || !*path) return false;
    test_sound_playback = playback ? *playback : (soundPlayback_t){0};
    test_sound_packets++;
    return true;
}
void S_StopPlayback(uint32_t group, uint32_t sequence, unsigned step_ms, uint8_t count, uint8_t const *gains) {
    (void)group; (void)sequence; (void)step_ms; (void)count; (void)gains;
}
void S_SetPlaybackRate(uint32_t group, uint32_t sequence, float rate) {
    (void)group; (void)sequence; (void)rate;
}
uint32_t test_sound_seek_group, test_sound_seek_sequence;
int32_t test_sound_seek_ms;
void S_SeekPlayback(uint32_t group, uint32_t sequence, int32_t position_ms) {
    test_sound_seek_group = group;
    test_sound_seek_sequence = sequence;
    test_sound_seek_ms = position_ms;
}
uint32_t test_cbuf_adds;
char test_cbuf_last[256]; /* the last text queued, for tests of commands the server queues (lobby countdown) */
void Cbuf_AddText(cstring_t text) { snprintf(test_cbuf_last, sizeof(test_cbuf_last), "%s", text); test_cbuf_adds++; }
void Cbuf_ExecuteNow(cstring_t text) { Cbuf_AddText(text); } /* a key's binding (keys.c), recorded the same way */
void Cbuf_AddCommand(cstring_t name, cstring_t arg) { /* cmd.c quotes arg; the angle brackets show it came as one word */
    snprintf(test_cbuf_last, sizeof(test_cbuf_last), "%s <%s>", name, arg);
    test_cbuf_adds++;
}
char test_started_self[512]; /* the words of the last CL_StartSelf (cl_process.c), a space before each */
bool test_start_self_fails;  /* a phone, a tablet or the browser: no second process */
bool CL_StartSelf(cstring_t const *args, uint32_t count) {
    test_started_self[0] = '\0';
    FOR_LOOP(i, count) {
        size_t const len = strlen(test_started_self);
        snprintf(test_started_self + len, sizeof(test_started_self) - len, " %s", args[i]);
    }
    return !test_start_self_fails;
}
void Cbuf_ClearDefer(void) {}
void Cbuf_InsertFromDefer(void) {}
int Cmd_Argc(void) { return 0; }
cstring_t Cmd_Argv(int arg) { (void)arg; return ""; }
cstring_t Cmd_ArgsFrom(int arg) { (void)arg; return ""; }
void Cmd_AddCommand(cstring_t name, xcommand_t function) { (void)name; (void)function; }
void CL_RequestMenuReturn(void) { test_menu_return_requests++; }
bool CL_MovieActive(void) { return false; }
bool CL_LoadingShowsAlternateText(uint32_t now) { (void)now; return false; }
void CL_MovieDraw(void) {}
void CL_MusicSetMap(cstring_t playlist, bool random, int32_t index, uint32_t session_id) { (void)playlist; (void)random; (void)index; (void)session_id; }
void CL_MusicClearMap(void) {}
void CL_MusicPlay(cstring_t playlist, bool random, int32_t index, int32_t start_ms, int32_t fade_ms, uint32_t played_mask, uint32_t session_id) { (void)playlist; (void)random; (void)index; (void)start_ms; (void)fade_ms; (void)played_mask; (void)session_id; }
void CL_MusicStop(bool fade_out) { (void)fade_out; }
void CL_MusicResume(void) {}
void CL_MusicPlayThematic(cstring_t playlist, int32_t index, int32_t start_ms, uint32_t session_id) { (void)playlist; (void)index; (void)start_ms; (void)session_id; }
void CL_MusicEndThematic(void) {}
void CL_MusicSetVolume(int32_t volume) { (void)volume; }
void CL_MusicSetPosition(int32_t millisecs) { (void)millisecs; }
void CL_MusicSetThematicVolume(int32_t volume) { (void)volume; }
void CL_SetSoundBusGain(unsigned bus, uint8_t gain) { cl.sound_bus_loss[bus] = UINT8_MAX - gain; }
void CL_MusicSetThematicPosition(int32_t millisecs) { (void)millisecs; }
void Cmd_ForwardToServer(cstring_t text) {
    snprintf(test_forwarded_command, sizeof(test_forwarded_command), "%s", text ? text : "");
}
unsigned int test_sdl_ticks; /* the wall clock a test sets: a window's fade to black (cl_window.c) */
unsigned int SDL_GetTicks(void) { return test_sdl_ticks; }
int SDL_ShowCursor(int toggle) { (void)toggle; return 1; }
_Thread_local jmp_buf *com_abortframe;
_Thread_local char com_errormsg[MAXPRINTMSG];
_Thread_local bool com_fatalunwinds;
/* Com_Error never returns (common/common.c): a test that drives an error path arms com_abortframe and sees the unwind,
 * as Main_Frame would; one that did not expect an error stops the run here instead of walking on past it. */
void Com_Error(errorCode_t code, cstring_t fmt, ...) {
    va_list argptr;
    va_start(argptr, fmt);
    vsnprintf(com_errormsg, sizeof(com_errormsg), fmt, argptr);
    va_end(argptr);
    if (com_abortframe) longjmp(*com_abortframe, code + 1);
    fprintf(stderr, "Com_Error outside an armed test frame: %s\n", com_errormsg);
    abort();
}

void test_client_stubs_init(void) {
    SAFE_DELETE(cl.loading.data, MemFree);
    memset(&cl, 0, sizeof(cl));
    memset(&cls, 0, sizeof(cls));
    memset(&re, 0, sizeof(re));
    memset(&menu, 0, sizeof(menu));
    memset(&mouse, 0, sizeof(mouse));
    test_fow_upload_calls = 0;
    test_cursor_draw_calls = 0;
    test_mouse_captured = test_mouse_over_ui = false;
    test_input_focused = true;
    test_scene_entities = test_scene_decals = 0;
    CL_ClearPeers();
    CL_ClearGroundImages();
    test_client_realtime = test_cursor_time = 0;
    test_monotonic_msec = 0;
    test_forwarded_command[0] = test_disconnect_notice[0] = '\0';
    test_sdl_ticks = 0;
    test_menu_return_requests = 0;
    test_console_message[0] = '\0';
    test_started_self[0] = '\0';
    test_start_self_fails = false;
    test_existing_file[0] = '\0';
    test_world_bounds = (box2_t){ 0 };
    test_window_size = MAKE(size2_t, 1024, 768);
    test_canvas_policy = UI_CANVAS_POLICY;
    test_ui_scene = (rect_t){ 0 };
    re.GetWindowSize = mock_GetWindowSize;
    re.GetTextSize = mock_GetTextSize;
    re.SetUIScene = mock_SetUIScene;
    re.CameraUsesTerrainHeight = mock_CameraUsesTerrainHeight;
    re.DrawLoadingIndicator = mock_DrawLoadingIndicator;
    re.DrawFill = mock_DrawFill;
    re.DrawImageEx = mock_DrawImageEx;
    re.DrawCursor = mock_DrawCursor;
    re.HealthBarColor = mock_HealthBarColor;
    CL_CanvasInit();
}

/* Window changes reach the canvas the way SDL events do: resolved at once, before any hit test. */
void test_client_stubs_set_window_size(uint32_t width, uint32_t height) {
    test_window_size = MAKE(size2_t, width, height);
    CL_CanvasWindowChanged();
}

handle_t MemAlloc(long size) {
    void *p = malloc((size_t)size);
    if (p) memset(p, 0, (size_t)size);
    return p;
}
void MemFree(handle_t p) { free(p); }

#ifdef BZ_TESTS
/* Standalone clients already resolve every save through Test_TempPath below. */
cstring_t FS_HomePath(void) { return Test_TempPath("client-home"); }
void FS_SetHomeDirectory(cstring_t dir) { (void)dir; }
void FS_SavePath(cstring_t name, string_t out, uint32_t size) {
    snprintf(out, size, "%s.sav", Test_TempPath(name ? name : "save"));
}
#endif

bool CL_ChatActive(void) { return false; }
cstring_t CL_ChatText(void) { return ""; }
uint32_t CL_ChatMode(void) { return 0; } /* Enter's line editor: the prompt frame of value 0 draws */
void CL_ChatReset(void) {}
bool CL_MutedLobbyLine(cstring_t text) { (void)text; return false; } /* client/cl_mute.c, tested in the engine suite */
uint32_t CL_EntityOverlayMask(void) { return 0; }
bool CL_EntityOverlayAllHeld(void) { return false; }

/* The files the LAN map transfer (client/cl_mapxfer.c, server/sv_lan.c) sees without common/common.c: a map path
 * names the file below the folder of the machine a test is playing (host or joiner); none is set, no file is there.
 * Received maps are written there too, into folders the test made. */
static PATHSTR test_fs_root;
void test_client_stubs_set_fs_root(cstring_t root) {
    snprintf(test_fs_root, sizeof(test_fs_root), "%s", root ? root : "");
}
static bool test_fs_path(cstring_t name, cstring_t suffix, string_t out) {
    if (!test_fs_root[0]) return false;
    if (snprintf(out, MAX_PATHLEN, "%s/%s%s", test_fs_root, name, suffix) >= MAX_PATHLEN) return false;
    for (char *p = out; *p; p++)
        if (*p == '\\') *p = '/';
    return true;
}
bool FS_OpenStream(cstring_t name, fsStream_t *out) {
    PATHSTR path;
    *out = (fsStream_t){ 0 };
    if (!test_fs_path(name, "", path) || !(out->disk = fopen(path, "rb"))) return false;
    fseek(out->disk, 0, SEEK_END), out->size = (uint32_t)ftell(out->disk);
    return true;
}
bool FS_ReadStream(fsStream_t *stream, uint32_t offset, void *buf, uint32_t len) {
    return offset <= stream->size && len <= stream->size - offset && !fseek(stream->disk, (long)offset, SEEK_SET) &&
           fread(buf, 1, len, stream->disk) == len;
}
bool FS_CrcStream(fsStream_t *stream, uint32_t *crc) {
    static uint8_t buf[65536];
    uint32_t at = 0, len;
    *crc = (uint32_t)crc32(0, NULL, 0);
    for (; at < stream->size; at += len) {
        len = MIN((uint32_t)sizeof(buf), stream->size - at);
        if (!FS_ReadStream(stream, at, buf, len)) return false;
        *crc = (uint32_t)crc32(*crc, buf, len);
    }
    return true;
}
void FS_CloseStream(fsStream_t *stream) {
    if (stream->disk) fclose(stream->disk);
    *stream = (fsStream_t){ 0 };
}
bool FS_UserMapPathValid(cstring_t path) { return path && !strncasecmp(path, "Maps\\", 5) && !strstr(path, ".."); }
FILE *FS_CreateUserMap(cstring_t path) {
    PATHSTR part;
    return FS_UserMapPathValid(path) && test_fs_path(path, ".part", part) ? fopen(part, "wb") : NULL;
}
FILE *FS_CreatePartFile(cstring_t path) {
    PATHSTR part;
    return snprintf(part, sizeof(part), "%s.part", path) < (int)sizeof(part) ? fopen(part, "wb") : NULL;
}
bool FS_ClosePartFile(cstring_t path, FILE *file, bool keep) {
    PATHSTR part;
    bool const named = snprintf(part, sizeof(part), "%s.part", path) < (int)sizeof(part);
    keep = fclose(file) == 0 && keep && named;
    if (keep) remove(path);
    if (keep && !rename(part, path)) return true;
    if (named) remove(part);
    return false;
}
bool FS_CloseUserMap(cstring_t path, FILE *part, bool keep) {
    PATHSTR file;
    if (test_fs_path(path, "", file)) return FS_ClosePartFile(file, part, keep);
    fclose(part);
    return false;
}
/* A multiplayer save (server/sv_savexfer.c reads it, client/cl_mapxfer.c receives it): <machine>/saves/multiplayer,
 * a folder the test made. */
void FS_MultiplayerSavePath(cstring_t rel, string_t out, uint32_t out_size) {
    PATHSTR name, path;
    out[0] = '\0';
    if (rel && snprintf(name, sizeof(name), "saves/multiplayer/%s", rel) < (int)sizeof(name) &&
        test_fs_path(name, ".sav", path))
        snprintf(out, out_size, "%s", path);
}
/* A replay sent to a guest's machine (#948): <machine>/replays, a folder the test made (common.c's makes it). */
void FS_ReplayPath(cstring_t name, bool create, string_t out, uint32_t out_size) {
    PATHSTR rel, path;
    (void)create;
    out[0] = '\0';
    if (snprintf(rel, sizeof(rel), "replays/%s", name) < (int)sizeof(rel) && test_fs_path(rel, ".owr", path))
        snprintf(out, out_size, "%s", path);
}
/* cl_rejoin.c is not linked: no rejoin waits for a map in these suites. */
void CL_RejoinMapReady(void) {}
/* cl_rejoin.c keeps tokens in the user folder; these suites only need the message consumed. */
void CL_ParseRejoin(sizeBuf_t *msg) { UINAME text; FOR_LOOP(i, 3) MSG_ReadStringN(msg, text, sizeof(text)); }
handle_t FS_ReadFile(cstring_t filename, uint32_t *size) {
    (void)filename;
    if (size) *size = 0;
    return NULL;
}
void FS_FreeFile(void *buf) { (void)buf; }

void Reforged_SetMap(cstring_t name) { (void)name; }
void Reforged_Apply(cstring_t map) { (void)map; }
