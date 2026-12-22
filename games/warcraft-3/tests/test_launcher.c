/*
 * test_launcher.c — the launcher every start shows (client/cl_launcher.c, docs/first-run-setup.md), run through its
 * real entry point CL_Launcher. A test's step pushes clicks, keys and controller buttons into SDL's own event queue
 * between frames, as a player's hand would (dropped folders: LT_Drop); the renderer is a stand-in that remembers each
 * frame's texts and where they were drawn; update.json comes from a local feed (OWW_UPDATE_FEED), as in
 * docs/updates.md.
 * The installs are made-up folders (test_wc3data_install).
 */
#include <math.h>
#include <stdio.h>
#include <string.h>
#ifdef _WIN32
#include <direct.h>
#define lt_mkdir(path) _mkdir(path)
#define lt_setenv(name, value) _putenv_s(name, value) /* the C runtime's copy, which getenv reads */
#else
#include <sys/stat.h>
#define lt_mkdir(path) mkdir(path, 0755)
#define lt_setenv(name, value) setenv(name, value, 1)
#endif

#include "client/cl_process.h"
#include "test_launcher.h"
#include "client/cl_statistics.h"

#define LT_UPDATE_WAIT_MS 10000 // ms; real time a test waits at most for real threads (the update check, lt.wait)

ltState_t lt;

static char lt_font, lt_texture;
static uint32_t lt_waits; /* frames that waited for a real thread (LT_EndFrame), not counted toward LT_MAX_FRAMES */
refExport_t re; /* client/cl_main.c's in the game; here the stand-in below */

/* ------------------------------------------------------------------------------------------------ stand-ins */

static font_t *LT_LoadFont(cstring_t name, uint32_t size) { return (void)name, (void)size, (font_t *)&lt_font; }
static texture_t *LT_LoadTexture(cstring_t name) { return (void)name, (texture_t *)&lt_texture; }
static model_t *LT_LoadModel(cstring_t name) { return (void)name, NULL; }
static size2_t LT_GetWindowSize(void) { return (size2_t){ LT_WINDOW_W, LT_WINDOW_H }; }
static void LT_SetUIScene(rect_t const *scene) { (void)scene; }
static void LT_DrawFill(rect_t const *rect, color32_t color) { (void)rect, (void)color; }
static void LT_DrawImageEx(drawImage_t const *image) { (void)image; }
static void LT_DrawBackdrop(drawBackdrop_t const *backdrop) { (void)backdrop; }
static void LT_DrawLoadingIndicator(rect_t const *rect, uint32_t time, color32_t color) {
    (void)rect, (void)time, (void)color;
}
static void LT_RenderFrame(viewDef_t const *view) { (void)view; }
static bool LT_SetEntityAnimFrame(model_t const *model, cstring_t anim, renderEntity_t *entity) {
    return (void)model, (void)anim, (void)entity, false;
}
static void LT_BeginFrame(void) { lt.num_texts = 0; }
/* After each frame the test's step, or once the frame limit is reached the window closes: the step is stuck. The real
 * com_cmdfile (common/cmd.c) runs too, with no file named.
 * The launcher's frames run on tests/test_ui_clock.h's stand-in clock and take microseconds, but the update check is a
 * real thread: a frame while it looks sleeps 1 ms of real time and does not count, so a step waiting for update.json
 * waits for the thread itself. Counting those frames ran out the budget before a slow runner's thread had read the
 * file (issue #1271: a 100 ms thread is enough). A step waiting on another real thread, such as the statistics worker's
 * post, says so through lt.wait and is given the same real time. */
static void LT_EndFrame(void) {
    updateStatus_t st;
    CL_UpdateStatus(&st);
    if ((st.looking || (lt.wait && lt.wait())) && lt_waits < LT_UPDATE_WAIT_MS) lt_waits++, SDL_Delay(1);
    if (++lt.frames - lt_waits < LT_MAX_FRAMES) {
        if (lt.step) lt.step();
        return;
    }
    lt.timed_out = true;
    SDL_PushEvent(&(SDL_Event){ .type = SDL_QUIT });
}
static void LT_Screenshot(void) {}
static void LT_WindowChanged(void) {}
static void LT_SetWindowSize(uint32_t w, uint32_t h, uint32_t flags) {
    lt.window = (size2_t){ w, h }, lt.window_flags = flags, lt.window_sets++;
}
static bool LT_DrawCursor(drawCursor_t const *cursor) { return (void)cursor, false; }
static bool LT_CaptureCursor(cursorImage_t *out) { return (void)out, false; }
static void LT_DrawSprite(drawSprite_t const *sprite) { (void)sprite; }
static size2_t LT_GetTextureSize(texture_t const *texture) { return (void)texture, (size2_t){ 0, 0 }; }
static void LT_SetWindowChrome(windowChrome_t const *chrome) {
    lt.chrome = chrome ? *chrome : (windowChrome_t){ 0 }, lt.framed = !chrome;
}
static void LT_SetWindowState(windowState_t state) { lt.state = state; }
static windowState_t LT_GetWindowState(void) { return lt.state; }

/* Text LT_CHAR_W per character and LT_LINE_H per line, wrapped where the launcher asks for it. */
static vec2_t LT_GetTextSize(drawText_t const *d) {
    float const k = look.k, w = (float)strlen(d->text) * LT_CHAR_W * k;
    bool const wrap = (d->flags & DRAW_WORD_WRAP) && d->textWidth > 0;
    return (vec2_t){ wrap ? MIN(w, d->textWidth) : w, (wrap ? MAX(1.0f, ceilf(w / d->textWidth)) : 1) * LT_LINE_H * k };
}

static void LT_DrawText(drawText_t const *d) {
    ltText_t *t = lt.num_texts < LT_MAX_TEXTS ? &lt.texts[lt.num_texts++] : NULL;
    if (!t) return;
    snprintf(t->text, sizeof(t->text), "%s", d->text);
    t->rect = (rect_t){ d->rect.x / look.k, d->rect.y / look.k, d->rect.w / look.k, d->rect.h / look.k };
    t->color = d->color;
}

/* client/cl_main.c's renderer start: counted, with the display it asks for (the editor's tests read it too). */
uint32_t test_init_flags = ~0u;
void CL_InitRenderer(uint32_t flags) { lt.renderer_inits++, lt.init_flags = test_init_flags = flags; }
void CL_InitRendererSized(uint32_t width, uint32_t height, uint32_t flags) {
    CL_InitRenderer(flags);
    if (width && height) LT_SetWindowSize(width, height, flags);
}
bool CL_QueryDisplayBounds(size2_t *out) {
    SDL_Rect area;
    if (SDL_GetDisplayUsableBounds(0, &area) || area.w <= 0 || area.h <= 0) return false;
    *out = (size2_t){ (uint32_t)area.w, (uint32_t)area.h };
    return true;
}
float CL_DisplayScale(void) { return lt.display_scale > 0.0f ? lt.display_scale : 1.0f; }
/* client/cl_process.c's start: recorded, not started. A test that plays has the launcher's window closed after it,
 * as the player would; the launcher itself stays open (launcher.play_starts_the_game_and_stays_open). */
bool CL_StartSelf(cstring_t const *args, uint32_t count) {
    size_t n = 0;
    if (lt.fail_start) return false;
    lt.args[0] = '\0';
    for (uint32_t i = 0; i < count && n < sizeof(lt.args); i++)
        n += (size_t)snprintf(lt.args + n, sizeof(lt.args) - n, "%s%s", i ? " " : "", args[i]);
    lt.starts++;
    if (lt.close_on_start) SDL_PushEvent(&(SDL_Event){ .type = SDL_QUIT });
    return true;
}
bool CL_StartSelfLogged(cstring_t const *args, uint32_t count) { return CL_StartSelf(args, count); }
int CL_ReadSelfLog(char *buf, uint32_t size) { (void)buf, (void)size; return -1; } /* no process: no output */
void CL_ReapProcesses(void) {}
uint32_t CL_ProcessRunning(bool editor) { return editor ? lt.running_editor : lt.running_game; }
bool CL_ProcessTakeFailure(bool *editor, int *code) {
    if (!lt.fail_pending) return false;
    lt.fail_pending = false;
    if (editor) *editor = lt.fail_editor;
    if (code) *code = lt.fail_code;
    return true;
}

/* The sound and music the launcher's skin plays (cl_launcher_skin.c): recorded. test_commands links no mixer; the
 * file player's stand-in is test_editor_sound.c's. */
extern PATHSTR test_sound_played;
extern float test_sound_volume;
static PATHSTR lt_sound_named, lt_music;
static uint32_t lt_music_stops;
static int32_t lt_music_volume = -1;
void S_PlaySoundByNameVolume(cstring_t name, float scale) {
    lt.sound_plays++, lt.sound_click_volume = scale;
    snprintf(lt_sound_named, sizeof(lt_sound_named), "%s", name);
}
void S_PlaySoundByName(cstring_t name) { S_PlaySoundByNameVolume(name, 1.0f); }
void S_SetMix(soundMix_t const *mix) { if (mix) lt.mix = *mix, lt.mix_sets++; }
void CL_MusicInit(void) { if (!lt.audio_init_frame) lt.audio_init_frame = lt.frames; }
void CL_MusicShutdown(void) {}
void CL_MusicUpdate(void) {}
void CL_MusicSetVolume(int32_t volume) { lt_music_volume = lt.music_volume = volume; }
void CL_MusicPlayMenuFade(cstring_t playlist, int32_t fade_ms) {
    lt.music_fade_ms = fade_ms;
    snprintf(lt_music, sizeof(lt_music), "%s", playlist);
    snprintf(lt.music_playlist, sizeof(lt.music_playlist), "%s", playlist);
}
void CL_MusicPlayMenu(cstring_t playlist) { CL_MusicPlayMenuFade(playlist, 0); }
void CL_MusicStopMenu(void) { lt_music_stops++, lt.music_stops++, lt_music[0] = lt.music_playlist[0] = '\0'; }
/* client/cl_editor_lib.c's probe; the tests say whether the module is there, whatever the build tree holds. */
bool CL_EditorPresent(void) { return lt.editor; }
void CON_printf(cstring_t fmt, ...) { (void)fmt; }
bool HTTP_Available(void) { return false; }
bool HTTP_Get(cstring_t url, httpRequest_t *req, string_t err, size_t errsz) {
    return (void)url, (void)req, snprintf(err, errsz, "no network in tests"), false;
}
void Sys_OpenURL(cstring_t url) { snprintf(lt.url, sizeof(lt.url), "%s", url); }

/* ------------------------------------------------------------------------------------------------ the hand */

ltText_t const *LT_Find(cstring_t text) {
    for (uint32_t i = lt.num_texts; i-- > 0;)
        if (!strcmp(lt.texts[i].text, text)) return &lt.texts[i];
    return NULL;
}

bool LT_DrawnPart(cstring_t part) {
    for (uint32_t i = 0; i < lt.num_texts; i++)
        if (strstr(lt.texts[i].text, part)) return true;
    return false;
}

/* The chooser is open: its title is "Select Warcraft III", or "Find Warcraft III" on a machine without an
 * install (CI's), since its search also looks at the machine's own folders. */
bool LT_Chooser(void) { return LT_DrawnPart("Select Warcraft III") || LT_DrawnPart("Find Warcraft III"); }

bool LT_Off(cstring_t label) {
    ltText_t const *t = LT_Find(label);
    return t && !memcmp(&t->color, &SETUP_OFF, sizeof(color32_t));
}

/* The pointer to a window pixel, through SDL's queue. */
void LT_Move(int x, int y) {
    SDL_PushEvent(&(SDL_Event){ .motion = { .type = SDL_MOUSEMOTION, .x = x, .y = y } });
}

/* A left click on the middle of the control whose label is text, through SDL's queue in window pixels. */
bool LT_Click(cstring_t label) {
    ltText_t const *t = LT_Find(label);
    if (!t) return false;
    int const x = (int)((t->rect.x + t->rect.w / 2) / look.px), y = (int)((t->rect.y + LT_LINE_H / 2) / look.px);
    SDL_PushEvent(&(SDL_Event){ .motion = { .type = SDL_MOUSEMOTION, .x = x, .y = y } });
    SDL_PushEvent(&(SDL_Event){ .button = { .type = SDL_MOUSEBUTTONDOWN, .button = SDL_BUTTON_LEFT,
                                            .state = SDL_PRESSED, .x = x, .y = y } });
    return true;
}

void LT_Key(SDL_Keycode sym) {
    SDL_PushEvent(&(SDL_Event){ .key = { .type = SDL_KEYDOWN, .state = SDL_PRESSED, .keysym = { .sym = sym } } });
}

void LT_Pad(SDL_GameControllerButton button) {
    SDL_PushEvent(&(SDL_Event){ .cbutton = { .type = SDL_CONTROLLERBUTTONDOWN, .button = (uint8_t)button,
                                             .state = SDL_PRESSED } });
}

/* A folder dropped on the window, handed to the launcher's event handler as SDL_PollEvent hands it one. Not through
 * SDL's queue: sdl2-compat (SDL2 2.32.50 and later on SDL3, MSYS2's SDL2) crashed in SDL_PollEvent on an
 * SDL_DROPFILE that SDL_PushEvent queued; drops the system makes are not affected. */
void LT_Drop(cstring_t path) {
    CL_LauncherEvent(&(SDL_Event){ .drop = { .type = SDL_DROPFILE, .file = SDL_strdup(path) } });
}

/* update.json in the feed: a release, its title and two entries. */
void LT_Feed(cstring_t tag, cstring_t title) {
    char path[MAX_PATHLEN + 16];
    FILE *f;
    snprintf(path, sizeof(path), "%s/update.json", lt.feed);
    if (!(f = fopen(path, "wb"))) return;
    fprintf(f, "{\"version\":\"%s\",\"tag\":\"%s\",\"protocol\":1,\"title\":\"%s\",\"entries\":[\"First entry\","
               "\"Second entry\"],\"files\":{}}", tag + 1, tag, title);
    fclose(f);
}

void LT_Install(cstring_t name, bool tft, string_t out) {
    snprintf(out, MAX_PATHLEN, "%s", Test_TempPath(name));
    test_wc3data_install(out, tft);
}

/* The chooser's search for other launchers stays on this computer. */
static uint32_t LT_NoNetworks(netInterface_t *out, uint32_t max) { (void)out, (void)max; return 0; }

/* A fresh launcher test: the stand-in renderer, the feed the updater reads at its first start, and the defaults. */
void LT_Begin(ltStep_t step) {
    static bool started;
    test_commands_setup();
    FS_SetHomeDirectory(Test_TempPath("launcher-home"));
    T_ASSERT(CL_StatisticsSave(false)); /* returning player unless the test asks for first start */
    if (!started) {
        snprintf(lt.feed, sizeof(lt.feed), "%s", Test_TempPath("launcher-feed"));
        lt_mkdir(lt.feed);
        LT_Feed("v0.2.0", "One file to start");
        lt_setenv("OWW_UPDATE_FEED", lt.feed);
        T_ASSERT(!SDL_InitSubSystem(SDL_INIT_EVENTS));
        started = true;
    }
    re = (refExport_t){ .LoadFont = LT_LoadFont, .LoadTexture = LT_LoadTexture, .LoadModel = LT_LoadModel,
                        .GetWindowSize = LT_GetWindowSize, .SetUIScene = LT_SetUIScene, .DrawFill = LT_DrawFill,
                        .DrawImageEx = LT_DrawImageEx, .DrawBackdrop = LT_DrawBackdrop,
                        .DrawLoadingIndicator = LT_DrawLoadingIndicator,
                        .RenderFrame = LT_RenderFrame, .SetEntityAnimFrame = LT_SetEntityAnimFrame,
                        .BeginFrame = LT_BeginFrame, .EndFrame = LT_EndFrame, .Screenshot = LT_Screenshot,
                        .WindowChanged = LT_WindowChanged, .SetWindowSize = LT_SetWindowSize,
                        .SetWindowChrome = LT_SetWindowChrome, .SetWindowState = LT_SetWindowState,
                        .GetWindowState = LT_GetWindowState, .DrawCursor = LT_DrawCursor,
                        .CaptureCursor = LT_CaptureCursor,
                        .DrawSprite = LT_DrawSprite, .GetTextureSize = LT_GetTextureSize,
                        .GetTextSize = LT_GetTextSize, .DrawText = LT_DrawText };
    lt.num_texts = lt.frames = lt.stage = lt.renderer_inits = lt.window_sets = lt_waits = 0;
    lt.timed_out = false, lt.step = step, lt.wait = NULL, lt.url[0] = '\0', lt.framed = true, lt.state = WINDOW_NORMAL;
    lt.starts = 0, lt.args[0] = '\0', lt.close_on_start = true, lt.editor = lt.fail_start = false;
    lt.running_game = lt.running_editor = 0, lt.fail_pending = lt.fail_editor = false, lt.fail_code = 0;
    lt.sound_plays = 0, lt.sound_file_volume = -1.0f, lt.sound_click_volume = -1.0f;
    lt.music_volume = -1, lt.music_fade_ms = -1, lt.music_stops = 0, lt.music_playlist[0] = '\0';
    lt.mix = (soundMix_t){ 0 }, lt.mix_sets = 0;
    lt.audio_init_frame = 0, lt.display_scale = 1.0f, lt.http_post_hook = NULL;
    test_sound_volume = -1.0f;
    SDL_FlushEvents(SDL_FIRSTEVENT, SDL_LASTEVENT);
    Cvar_Set("cl_launcher", "1");
    Cvar_Set("cl_launcher_expansion", "1");
    Cvar_Set("cl_launcher_music", "1");
    Cvar_Set("cl_launcher_scale", "0");
    Cvar_Set("cl_update_check", "1");
    Cvar_Set("cl_share", "0");
    Cvar_Set("cl_share_allow", "");
    Cvar_Set("cl_share_port", "9"); /* the discard port: no launcher at home shares there, so none joins a test's chooser */
    NET_SetInterfaceHook(LT_NoNetworks);
    Cvar_Set("dedicated", "0");
    Cvar_Set("fs_expansion", "0");
    Cvar_Set("data", "");
}

launchResult_t LT_Run(int argc, cstring_t *argv) {
    launchResult_t const result = CL_Launcher(argc, argv);
    T_ASSERT(!lt.timed_out);
    lt.step = NULL;
    return result;
}

cstring_t const lt_plain[] = { "openwarcraft3" };

/* ------------------------------------------------------------------------------------------------ tests */

/* -play, +map, +menu_*, -connect and -data start the game at once and alone; without -tft,
 * -roc or -data the edition is the one the launcher remembers. A dedicated server never shows it. */
TEST(launcher, direct_starts_go_past_it) {
    PATHSTR dir;
    LT_Begin(NULL);
    LT_Install("launcher-direct", true, dir);
    cstring_t const map[] = { "openwarcraft3", "+map", "Maps/(2)Rivercross.w3m" };
    cstring_t const play[] = { "openwarcraft3", "-play" };
    cstring_t const menu[] = { "openwarcraft3", "+menu_options" };
    cstring_t const join[] = { "openwarcraft3", "-connect", "192.168.0.2" };
    cstring_t const roc[] = { "openwarcraft3", "-roc", "-play" };
    cstring_t const data[] = { "openwarcraft3", "-data", dir };
    struct { cstring_t const *argv; int argc; cstring_t expansion; } const starts[] = {
        { map, 3, "1" },
        { play, 2, "1" },
        { menu, 2, "1" },
        { join, 3, "1" },
        { roc, 3, "0" },  /* -roc was the start's own choice */
        { data, 3, "0" }, /* a -data start keeps Reign of Chaos, as before the launcher */
    };
    FOR_LOOP(i, sizeof(starts) / sizeof(*starts)) {
        Cvar_Set("data", dir);
        Cvar_Set("fs_expansion", "0");
        T_EQ(LT_Run(starts[i].argc, (cstring_t *)starts[i].argv), LAUNCH_PLAY);
        T_STREQ(Cvar_String("fs_expansion", ""), starts[i].expansion);
    }
    T_EQ(lt.renderer_inits, 0u);
    T_ASSERT(CL_LauncherDirectArg("+menu_single_player_campaign"));
    T_ASSERT(CL_LauncherDirectArg("-data=D:/Warcraft III"));
    T_ASSERT(!CL_LauncherDirectArg("-tft") && !CL_LauncherDirectArg("+set") && !CL_LauncherDirectArg("+menu"));

    Cvar_Set("cl_launcher", "0"); /* Start the game directly (test_launcher_minimized.c) changes none of them */
    Cvar_Set("cl_launcher_expansion", "0");
    T_EQ(LT_Run(2, (cstring_t *)play), LAUNCH_PLAY);
    T_STREQ(Cvar_String("fs_expansion", ""), "0");
    T_EQ(lt.renderer_inits, 0u);
    T_EQ(lt.starts, 0u);

    Cvar_Set("data", "");
    Cvar_Set("dedicated", "1");
    T_EQ(LT_Run(3, (cstring_t *)map), LAUNCH_PLAY);
    T_EQ(lt.renderer_inits, 0u);
    Cvar_Set("dedicated", "0");
    Cvar_Set("cl_launcher", "1");
}

/* A start with a map but no usable folder still needs one: the chooser opens and says why; its Quit (controller B,
 * with no install to go back to) quits. */
static void LT_StepMovedFolder(void) {
    if (lt.stage == 0 && LT_DrawnPart("are no longer in")) {
        T_ASSERT(LT_Chooser());
        LT_Pad(SDL_CONTROLLER_BUTTON_B);
        lt.stage++;
    }
}

TEST(launcher, a_moved_folder_opens_the_chooser) {
    cstring_t const map[] = { "openwarcraft3", "+map", "Maps/(2)Rivercross.w3m" };
    LT_Begin(LT_StepMovedFolder);
    Cvar_Set("data", Test_TempPath("launcher-no-such-folder"));
    T_EQ(LT_Run(3, (cstring_t *)map), LAUNCH_QUIT);
    T_EQ(lt.stage, 1u);
    T_EQ(lt.renderer_inits, 1u);
}

/* Mouse: Reign of Chaos, then Play. */
static void LT_StepMouse(void) {
    if (lt.stage == 0 && LT_Click("Reign of Chaos")) lt.stage++;
    else if (lt.stage == 1 && LT_Click("Play")) lt.stage++;
}

/* The window closed while the chooser is open (-setup): the next launcher shows its page, which takes the mouse. */
static void LT_StepCloseWindow(void) {
    if (lt.stage == 0 && LT_Chooser()) SDL_PushEvent(&(SDL_Event){ .type = SDL_QUIT }), lt.stage++;
}

TEST(launcher, closing_the_window_closes_the_chooser) {
    PATHSTR dir;
    cstring_t const setup[] = { "openwarcraft3", "-setup" };
    LT_Begin(LT_StepCloseWindow);
    LT_Install("launcher-closed", true, dir);
    Cvar_Set("data", dir);
    T_EQ(LT_Run(2, (cstring_t *)setup), LAUNCH_QUIT);
    T_EQ(lt.stage, 1u);
    LT_Begin(LT_StepMouse);
    Cvar_Set("data", dir);
    T_EQ(LT_Run(1, (cstring_t *)lt_plain), LAUNCH_QUIT);
    T_EQ(lt.stage, 2u);
    T_EQ(lt.starts, 1u);
}

/* Keyboard from Play's focus: up to The Frozen Throne, Enter; down to Play, Enter. Editor is not there without its
 * module. */
static void LT_StepKeys(void) {
    if (lt.stage != 0 || !LT_Find("Play")) return;
    T_ASSERT(!LT_Find("Editor"));
    LT_Key(SDLK_UP), LT_Key(SDLK_RETURN), LT_Key(SDLK_DOWN), LT_Key(SDLK_RETURN);
    lt.stage++;
}

TEST(launcher, plays_the_edition_chosen_on_it) {
    PATHSTR dir;
    char want[MAX_PATHLEN + 32];
    LT_Begin(LT_StepMouse);
    LT_Install("launcher-edition", true, dir);
    Cvar_Set("data", dir);
    T_EQ(LT_Run(1, (cstring_t *)lt_plain), LAUNCH_QUIT);
    T_EQ(lt.stage, 2u);
    T_EQ(lt.renderer_inits, 1u);
    snprintf(want, sizeof(want), "-play -data %s -roc", dir);
    T_STREQ(lt.args, want); /* the game in a process of its own, past the launcher, with the install and edition */
    T_STREQ(Cvar_String("data", ""), dir);
    T_STREQ(Cvar_String("cl_launcher_expansion", ""), "0"); /* remembered */

    LT_Begin(LT_StepKeys);
    Cvar_Set("data", dir);
    Cvar_Set("cl_launcher_expansion", "0");
    T_EQ(LT_Run(1, (cstring_t *)lt_plain), LAUNCH_QUIT);
    T_EQ(lt.stage, 1u);
    snprintf(want, sizeof(want), "-play -data %s -tft", dir);
    T_STREQ(lt.args, want);
    T_STREQ(Cvar_String("cl_launcher_expansion", ""), "1");
}

/* Play starts the game and the launcher stays open, as a game launcher does. The pointer on the square beside Play
 * names it (Settings); after the start Play reads Starting... and the line under it says where the game is, and a
 * second press so soon (a double click) starts no second game. Escape leaves the page as it is; B closes it. */
static void LT_StepStaysOpen(void) {
    ltText_t const *play = LT_Find("Play"), *starting = LT_Find("Starting...");
    switch (lt.stage) {
    case 0:
        if (!play) return;
        T_ASSERT(!LT_Find("Settings"));
        LT_Move((int)((play->rect.x + play->rect.w + SETUP_PX(28)) / look.px),
                (int)((play->rect.y + LT_LINE_H / 2) / look.px)), lt.stage++;
        break;
    case 1:
        T_ASSERT(LT_Find("Settings")); /* the tooltip of the square with the bars */
        LT_Click("Play"), lt.stage++;
        break;
    case 2:
        if (lt.starts != 1 || !starting) return;
        T_ASSERT(LT_DrawnPart("Starting Warcraft III..."));
        LT_Click("Starting..."), lt.stage++;
        break;
    case 3:
        T_EQ(lt.starts, 1u);
        LT_Key(SDLK_ESCAPE), lt.stage++;
        break;
    case 4:
        T_ASSERT(starting != NULL); /* still open */
        LT_Pad(SDL_CONTROLLER_BUTTON_B), lt.stage++;
        break;
    }
}

TEST(launcher, play_starts_the_game_and_stays_open) {
    PATHSTR dir;
    LT_Begin(LT_StepStaysOpen);
    LT_Install("launcher-stays", true, dir);
    Cvar_Set("data", dir);
    lt.close_on_start = false;
    T_EQ(LT_Run(1, (cstring_t *)lt_plain), LAUNCH_QUIT);
    T_EQ(lt.stage, 5u);
    T_EQ(lt.starts, 1u);
}

/* The first start: no folder yet, so the chooser is open; a folder dropped on the window is taken, the page shows it,
 * and the controller's Start plays it. */
static char lt_drop[MAX_PATHLEN];
static void LT_StepFirstStart(void) {
    if (lt.stage == 0 && LT_Chooser()) LT_Drop(lt_drop), lt.stage++;
    else if (lt.stage == 1 && LT_Find("Reign of Chaos + The Frozen Throne") && !LT_Chooser())
        LT_Pad(SDL_CONTROLLER_BUTTON_START), lt.stage++;
}

TEST(launcher, first_start_chooses_a_folder_then_plays) {
    LT_Begin(LT_StepFirstStart);
    LT_Install("launcher-first", true, lt_drop);
    T_EQ(LT_Run(1, (cstring_t *)lt_plain), LAUNCH_QUIT);
    T_EQ(lt.stage, 2u);
    T_STREQ(Cvar_String("data", ""), lt_drop);
    T_ASSERT(strstr(lt.args, "-play") && strstr(lt.args, lt_drop) && strstr(lt.args, "-tft"));
}

/* A Reign of Chaos install: The Frozen Throne is off. A folder without War3.mpq dropped on the page is explained and
 * not taken, even inside an install (its Maps folder); a dropped War3.mpq stands for its folder. Change (controller
 * X) opens the chooser, which takes a folder picked by script (launcher_pick). */
static char lt_other[MAX_PATHLEN], lt_maps[MAX_PATHLEN + 16], lt_mpq[MAX_PATHLEN + 16];
static void LT_StepChange(void) {
    char pick[MAX_PATHLEN + 16];
    switch (lt.stage) {
    case 0:
        if (!LT_Find("Play")) return;
        T_ASSERT(LT_Off("The Frozen Throne"));
        LT_Click("The Frozen Throne"); /* does nothing */
        LT_Drop(lt_maps);
        lt.stage++;
        break;
    case 1:
        if (!LT_DrawnPart("There is no War3.mpq in")) return;
        T_ASSERT(LT_Find("Reign of Chaos")); /* the install in use stays */
        T_ASSERT(!LT_Find("Reign of Chaos + The Frozen Throne"));
        LT_Drop(lt_mpq);
        lt.stage++;
        break;
    case 2:
        if (!LT_Find("Reign of Chaos + The Frozen Throne")) return;
        T_ASSERT(!LT_DrawnPart("There is no War3.mpq in"));
        LT_Pad(SDL_CONTROLLER_BUTTON_X);
        lt.stage++;
        break;
    case 3:
        if (!LT_Chooser()) return;
        T_ASSERT(LT_Find("Back")); /* there is an install to go back to */
        snprintf(pick, sizeof(pick), "launcher_pick %s", lt_other);
        Cmd_ExecuteString(pick);
        lt.stage++;
        break;
    case 4:
        if (LT_Chooser() || !LT_Find("Reign of Chaos + The Frozen Throne")) return;
        T_ASSERT(!LT_Off("The Frozen Throne"));
        Cmd_ExecuteString("launcher_button start");
        lt.stage++;
        break;
    }
}

TEST(launcher, change_takes_another_folder) {
    PATHSTR dir, drop;
    LT_Begin(LT_StepChange);
    LT_Install("launcher-roc", false, dir);
    LT_Install("launcher-other", true, lt_other);
    LT_Install("launcher-dropped", true, drop);
    snprintf(lt_maps, sizeof(lt_maps), "%s/Maps", dir);
    lt_mkdir(lt_maps);
    snprintf(lt_mpq, sizeof(lt_mpq), "%s/War3.mpq", drop);
    Cvar_Set("data", dir);
    T_EQ(LT_Run(1, (cstring_t *)lt_plain), LAUNCH_QUIT);
    T_EQ(lt.stage, 5u);
    T_STREQ(Cvar_String("data", ""), lt_other);
    T_ASSERT(strstr(lt.args, lt_other) && strstr(lt.args, "-tft"));
}

/* Settings (controller Y): Start the game directly and Music, set at once and written to config.cfg when the launcher
 * closes.
 * The display is the game's (its Options): no resolution or fullscreen here, and the launcher's own window comes up
 * plain while the game's is borderless. */
static void LT_StepSettings(void) {
    switch (lt.stage) {
    case 0:
        if (LT_Find("Play")) LT_Pad(SDL_CONTROLLER_BUTTON_Y), lt.stage++;
        break;
    case 1:
        if (!LT_Find("Start the game directly")) return;
        T_ASSERT(LT_Find("Off")); /* the launcher shows: start directly is off */
        T_ASSERT(!LT_Find("Resolution") && !LT_Find("Fullscreen"));
        T_ASSERT(LT_DrawnPart("in its Options, Video"));
        LT_Pad(SDL_CONTROLLER_BUTTON_A);
        lt.stage++;
        break;
    case 2:
        T_STREQ(Cvar_String("cl_launcher", ""), "0");
        T_ASSERT(LT_Find("Music"));
        LT_Pad(SDL_CONTROLLER_BUTTON_DPAD_DOWN), LT_Pad(SDL_CONTROLLER_BUTTON_A); /* Music off */
        lt.stage++;
        break;
    case 3:
        T_STREQ(Cvar_String("cl_launcher_music", ""), "0");
        T_ASSERT(LT_Find("Check for updates"));
        LT_Pad(SDL_CONTROLLER_BUTTON_DPAD_DOWN), LT_Pad(SDL_CONTROLLER_BUTTON_A); /* Check for updates off */
        lt.stage++;
        break;
    case 4:
        T_STREQ(Cvar_String("cl_update_check", ""), "0");
        LT_Pad(SDL_CONTROLLER_BUTTON_DPAD_DOWN); /* Usage statistics */
        LT_Pad(SDL_CONTROLLER_BUTTON_DPAD_DOWN); /* Share files on my network (test_launcher_share.c) */
        LT_Pad(SDL_CONTROLLER_BUTTON_DPAD_DOWN), LT_Pad(SDL_CONTROLLER_BUTTON_A); /* Done */
        lt.stage++;
        break;
    case 5:
        if (LT_Find("Start the game directly")) return;
        T_ASSERT(LT_Find("Play")); /* the page again, the dialog closed */
        LT_Key(SDLK_ESCAPE); /* backs out of nothing on the page: the launcher stays */
        LT_Pad(SDL_CONTROLLER_BUTTON_B); /* quits */
        lt.stage++;
        break;
    }
}

static void LT_StepShown(void) {
    if (lt.stage == 0 && LT_Find("Play")) LT_Pad(SDL_CONTROLLER_BUTTON_B), lt.stage++;
}

TEST(launcher, settings_apply_at_once_and_are_kept) {
    PATHSTR dir;
    char config[MAX_PATHLEN], text[8192] = "";
    FILE *f;
    LT_Begin(LT_StepSettings);
    LT_Install("launcher-settings", true, dir);
    snprintf(config, sizeof(config), "%s", Test_TempPath("launcher-config.cfg"));
    remove(config);
    Cvar_Set("config", config);
    Cvar_Set("data", dir);
    Cvar_Set("vid_native", "1");
    Cvar_Set("vid_fullscreen", "1"); /* the game's borderless default */
    T_EQ(LT_Run(1, (cstring_t *)lt_plain), LAUNCH_QUIT);
    T_EQ(lt.stage, 6u);
    T_EQ(lt.init_flags, (uint32_t)VID_WINDOWED); /* the launcher's window came up plain */
    T_STREQ(Cvar_String("vid_fullscreen", ""), "1"); /* and the game's setting is as it was */
    T_STREQ(Cvar_String("vid_native", ""), "1");
    if ((f = fopen(config, "rb"))) text[fread(text, 1, sizeof(text) - 1, f)] = '\0', fclose(f);
    T_ASSERT(strstr(text, "seta cl_launcher \"0\"") != NULL);
    T_ASSERT(strstr(text, "seta cl_launcher_music \"0\"") != NULL);
    T_ASSERT(strstr(text, "seta cl_update_check \"0\"") != NULL);
    T_ASSERT(strstr(text, "seta vid_fullscreen \"1\"") != NULL);

    /* the next start runs the game at once; -launcher shows the page and starts nothing */
    cstring_t const page[] = { "openwarcraft3", "-launcher" };
    LT_Begin(NULL);
    Cvar_Set("cl_launcher", "0");
    Cvar_Set("data", dir);
    T_EQ(LT_Run(1, (cstring_t *)lt_plain), LAUNCH_QUIT);
    T_EQ(lt.starts, 1u);
    LT_Begin(LT_StepShown);
    Cvar_Set("cl_launcher", "0");
    Cvar_Set("data", dir);
    T_EQ(LT_Run(2, (cstring_t *)page), LAUNCH_QUIT);
    T_EQ(lt.starts, 0u);
    T_EQ(lt.init_flags, (uint32_t)VID_WINDOWED);
    Cvar_Set("config", "");
    Cvar_Set("vid_native", "0");
    Cvar_Set("vid_fullscreen", "0");
}

/* -editor without the editor's module: the launcher shows, says so, and has no Editor button. Right from Reign of
 * Chaos passes the missing button and reaches Change Folder, left from there passes it back to Reign of Chaos; down
 * twice and Enter then play. */
static void LT_StepEditor(void) {
    if (lt.stage != 0 || !LT_Find("Play")) return;
    T_ASSERT(!LT_Find("Editor"));
    T_ASSERT(LT_DrawnPart("has no editor"));
    LT_Key(SDLK_UP), LT_Key(SDLK_UP), LT_Key(SDLK_RIGHT), LT_Key(SDLK_LEFT), LT_Key(SDLK_DOWN), LT_Key(SDLK_DOWN);
    LT_Key(SDLK_RETURN);
    lt.stage++;
}

TEST(launcher, editor_waits_for_its_module) {
    PATHSTR dir;
    cstring_t const editor[] = { "openwarcraft3", "-editor" };
    LT_Begin(LT_StepEditor);
    LT_Install("launcher-editor", true, dir);
    Cvar_Set("data", dir);
    T_EQ(LT_Run(2, (cstring_t *)editor), LAUNCH_QUIT);
    T_EQ(lt.stage, 1u);
    T_ASSERT(!strncmp(lt.args, "-play ", 6));
}

/* With the editor's module: the Editor pill beside Change Folder, right of the art column's Play, starts the editor
 * (this program with -editor, in a process of its own) by mouse and by keyboard (up twice to Reign of Chaos, right),
 * and -editor goes straight to it with the edition the launcher remembers, as -play goes to the game. */
static void LT_StepEditorButton(void) {
    ltText_t const *ed = LT_Find("Editor"), *change = LT_Find("Change Folder"), *play = LT_Find("Play");
    if (lt.stage != 0 || !ed || !change || !play) return;
    T_ASSERT(ed->rect.y == change->rect.y);
    T_ASSERT(ed->rect.x < change->rect.x);
    T_ASSERT(ed->rect.x > play->rect.x + play->rect.w);
    T_ASSERT(LT_Click("Editor"));
    lt.stage++;
}

static void LT_StepEditorKeys(void) {
    if (lt.stage != 0 || !LT_Find("Editor")) return;
    LT_Key(SDLK_UP), LT_Key(SDLK_UP), LT_Key(SDLK_RIGHT), LT_Key(SDLK_RETURN);
    lt.stage++;
}

TEST(launcher, editor_button_opens_the_editor) {
    PATHSTR dir;
    cstring_t const editor[] = { "openwarcraft3", "-editor", "Maps\\Codec\\RoC.w3m" };
    LT_Begin(LT_StepEditorButton);
    LT_Install("launcher-editor-module", true, dir);
    Cvar_Set("data", dir);
    lt.editor = true;
    T_EQ(LT_Run(1, (cstring_t *)lt_plain), LAUNCH_QUIT);
    T_EQ(lt.stage, 1u);
    T_EQ(lt.renderer_inits, 1u);
    T_ASSERT(!strncmp(lt.args, "-editor -data ", 14) && strstr(lt.args, "-tft")); /* its own process and window */
    LT_Begin(LT_StepEditorKeys);
    Cvar_Set("data", dir);
    lt.editor = true;
    T_EQ(LT_Run(1, (cstring_t *)lt_plain), LAUNCH_QUIT);
    T_EQ(lt.stage, 1u);
    T_ASSERT(!strncmp(lt.args, "-editor ", 8));
    LT_Begin(NULL);
    Cvar_Set("data", dir);
    lt.editor = true;
    T_EQ(LT_Run(3, (cstring_t *)editor), LAUNCH_EDITOR);
    T_EQ(lt.renderer_inits, 0u);
    T_STREQ(Cvar_String("fs_expansion", ""), "1");
    cstring_t map;
    T_ASSERT(CL_EditorArgs(3, editor, &map));
    T_STREQ(map, "Maps\\Codec\\RoC.w3m");
}

/* A left click at a window pixel, through SDL's queue: the title bar's controls have marks, not texts. */
static void LT_ClickAt(int x, int y) {
    SDL_PushEvent(&(SDL_Event){ .motion = { .type = SDL_MOUSEMOTION, .x = x, .y = y } });
    SDL_PushEvent(&(SDL_Event){ .button = { .type = SDL_MOUSEBUTTONDOWN, .button = SDL_BUTTON_LEFT,
                                            .state = SDL_PRESSED, .x = x, .y = y } });
}

/* The window's own title bar: the system's frame goes, the bar left of the three controls (46 pixels each at 720
 * high) moves the window and its edges resize it; maximise toggles, minimise minimises, close quits. */
static void LT_StepTitleBar(void) {
    int const y = 20, close = LT_WINDOW_W - 23, max = close - 46, min = max - 46;
    if (!LT_Find("Play")) return;
    switch (lt.stage) {
    case 0:
        T_ASSERT(!lt.framed);
        T_EQ(lt.chrome.num_drag, 1u);
        T_ASSERT(lt.chrome.drag[0].x == 0 && lt.chrome.drag[0].h > 30 && lt.chrome.drag[0].h < 50);
        T_ASSERT(lt.chrome.drag[0].w > LT_WINDOW_W - 3 * 46 - 2 && lt.chrome.drag[0].w < LT_WINDOW_W - 3 * 46 + 2);
        T_ASSERT(lt.chrome.border > 0);
        LT_ClickAt(max, y), lt.stage++;
        break;
    case 1: if (lt.state == WINDOW_MAXIMIZED) LT_ClickAt(max, y), lt.stage++; break;
    case 2: if (lt.state == WINDOW_NORMAL) LT_ClickAt(min, y), lt.stage++; break;
    case 3: if (lt.state == WINDOW_MINIMIZED) LT_ClickAt(close, y), lt.stage++; break;
    }
}

static void LT_StepQuit(void) {
    if (LT_Find("Play")) LT_Pad(SDL_CONTROLLER_BUTTON_B);
}

/* The launcher's own window: a plain one of a launcher's size, whatever the game's display says. With the game's
 * Borderless (the default config) the launcher's resize took the whole screen. SDL's dummy display (1024 by 768)
 * stands in for the screen. */
TEST(launcher, window_is_plain_whatever_the_game_display) {
    PATHSTR dir;
    SDL_Rect area;
    LT_Begin(LT_StepQuit);
    LT_Install("launcher-window", true, dir);
    Cvar_Set("data", dir);
    Cvar_Set("vid_native", "1");
    Cvar_Set("vid_fullscreen", "1"); /* the game's borderless default */
    SDL_SetHint(SDL_HINT_VIDEODRIVER, "dummy"); /* the display's size is the video subsystem's */
    T_ASSERT(!SDL_InitSubSystem(SDL_INIT_VIDEO));
    T_ASSERT(!SDL_GetDisplayUsableBounds(0, &area));
    T_EQ(LT_Run(1, (cstring_t *)lt_plain), LAUNCH_QUIT);
    SDL_QuitSubSystem(SDL_INIT_VIDEO);
    size2_t const want = CL_LauncherWindowSize((size2_t){ (uint32_t)area.w, (uint32_t)area.h }, false);
    T_EQ(lt.init_flags, (uint32_t)VID_WINDOWED);
    T_EQ(lt.window_sets, 1u);
    T_EQ(lt.window_flags, (uint32_t)VID_WINDOWED); /* a plain window, not the game's borderless one */
    T_EQ(lt.window.width, want.width);
    T_EQ(lt.window.height, want.height);
    T_STREQ(Cvar_String("vid_fullscreen", ""), "1"); /* and the game's setting is as it was */
    Cvar_Set("vid_native", "0");
    Cvar_Set("vid_fullscreen", "0");
}

/* The window's size on screens from a small laptop's to an unscaled 4K one: 1280 by 720 where it fits, half the
 * height on a very tall screen, within nine tenths of the free area; Game Mode's whole screen. */
TEST(launcher, window_size_suits_the_screen) {
    static struct { size2_t area; bool fill; size2_t want; } const cases[] = {
        { { 2560, 1392 }, false, { 1280, 720 } }, /* 1440p less its taskbar: a quarter of the screen */
        { { 1920, 1040 }, false, { 1280, 720 } }, /* 1080p */
        { { 3840, 2112 }, false, { 1877, 1056 } }, /* 4K at 100%: half its height */
        { { 1366, 728 }, false, { 1164, 655 } }, /* a small laptop: nine tenths of its height */
        { { 1080, 1872 }, false, { 972, 546 } }, /* a portrait screen: nine tenths of its width */
        { { 1280, 800 }, true, { 1280, 800 } }, /* Steam Deck Game Mode: the screen */
    };
    FOR_LOOP(i, sizeof(cases) / sizeof(*cases)) {
        size2_t const got = CL_LauncherWindowSize(cases[i].area, cases[i].fill);
        T_EQ(got.width, cases[i].want.width);
        T_EQ(got.height, cases[i].want.height);
    }
}

TEST(launcher, title_bar_moves_sizes_and_closes_the_window) {
    PATHSTR dir;
    LT_Begin(LT_StepTitleBar);
    LT_Install("launcher-title-bar", true, dir);
    Cvar_Set("data", dir);
    T_EQ(LT_Run(1, (cstring_t *)lt_plain), LAUNCH_QUIT);
    T_EQ(lt.stage, 4u);
}

/* The skin (cl_launcher_skin.c): the start sound once its gap is past; the edition's music from the theme file,
 * "@Theme" looked up as Theme_V1 for The Frozen Throne and as Theme for Reign of Chaos, which has no Theme_V0, at the
 * skin's share of the volume; the
 * game's click on a press; the edition's accent; the music stopping while another window has the focus. */
static void LT_StepSkin(void) {
    color32_t const accent = CL_SkinAccent();
    switch (lt.stage) {
    case 0:
        if (!LT_Find("Play") || !test_sound_played[0]) return;
        T_STREQ(test_sound_played, "Fixture\\Work.wav");
        T_STREQ(lt_music, "Fixture\\Tft.mp3");
        T_EQ(lt_music_volume, 50); /* 0.4 of 127: behind the launcher, not at full blast */
        T_ASSERT(accent.r == 10 && accent.g == 20 && accent.b == 30);
        LT_Click("Reign of Chaos"), lt.stage++;
        break;
    case 1:
        if (strcmp(lt_music, "Fixture\\Any.mp3")) return;
        T_STREQ(lt_sound_named, "GlueScreenClick");
        CL_LauncherEvent(&(SDL_Event){ .window = { .type = SDL_WINDOWEVENT, .event = SDL_WINDOWEVENT_FOCUS_LOST } });
        lt.stage++;
        break;
    case 2:
        if (lt_music[0]) return; /* stopped behind the game's window */
        LT_Pad(SDL_CONTROLLER_BUTTON_B), lt.stage++;
        break;
    }
}

TEST(launcher, skin_plays_its_sounds_and_the_editions_music) {
    static cstring_t const vars[][2] = {
        { "cl_launcher_theme", "LauncherTheme.txt" },
        { "cl_launcher_theme_section", "Default" },
        { "cl_launcher_skin_music", "@Theme" },
        { "cl_launcher_skin_start_sound", "Fixture\\Work.wav" },
        { "cl_launcher_skin_click", "GlueScreenClick" },
        { "cl_launcher_skin_accent_v1", "10 20 30" },
        { "cl_launcher_skin_music_volume", "0.4" },
    };
    PATHSTR dir, themes;
    char path[MAX_PATHLEN + 32];
    FILE *f;
    LT_Begin(LT_StepSkin);
    LT_Install("launcher-skin", true, dir);
    snprintf(themes, sizeof(themes), "%s", Test_TempPath("launcher-theme"));
    lt_mkdir(themes);
    snprintf(path, sizeof(path), "%s/LauncherTheme.txt", themes);
    if ((f = fopen(path, "wb"))) fputs("[Default]\nTheme_V1=Fixture\\Tft.mp3\nTheme=Fixture\\Any.mp3\n", f), fclose(f);
    T_ASSERT(FS_AddDataDirectory(themes));
    FOR_LOOP(i, sizeof(vars) / sizeof(*vars)) Cvar_Set(vars[i][0], vars[i][1]);
    test_sound_played[0] = lt_sound_named[0] = lt_music[0] = '\0';
    Cvar_Set("data", dir);
    T_EQ(LT_Run(1, (cstring_t *)lt_plain), LAUNCH_QUIT);
    T_EQ(lt.stage, 3u);
    FOR_LOOP(i, sizeof(vars) / sizeof(*vars)) Cvar_Set(vars[i][0], "");
}

/* The update view for each updater state: concise copy, action button, progress, and banner vs footer placement. */
TEST(launcher, update_row_follows_the_updater) {
    launcherUpdateView_t v;
    CL_LauncherUpdateView(&(updateStatus_t){ .state = UPDATE_AVAILABLE, .can_install = true, .lan_differs = true,
                                             .version = "0.3.0", .current = "0.2.0" }, &v);
    T_STREQ(v.text, "Open Work Work 0.3.0 is available \xe2\x80\x94 required for LAN play");
    T_STREQ(v.button, "Update");
    T_EQ(v.action, LU_INSTALL);
    T_ASSERT(v.banner);
    CL_LauncherUpdateView(&(updateStatus_t){ .state = UPDATE_AVAILABLE, .version = "0.3.0", .current = "0.2.0",
                                             .why_not = "Flatpak updates it" }, &v);
    T_STREQ(v.text, "Open Work Work 0.3.0 is available (Flatpak updates it)");
    T_EQ(v.action, LU_RELEASES);
    T_ASSERT(v.banner);
    CL_LauncherUpdateView(&(updateStatus_t){ .state = UPDATE_DOWNLOADING, .version = "0.3.0", .current = "0.2.0",
                                             .percent = 42 }, &v);
    T_STREQ(v.text, "Downloading Open Work Work 0.3.0 \xe2\x80\x94 42%");
    T_EQ(v.action, LU_NONE);
    T_FEQ(v.progress, 0.42f, 0.001f);
    T_ASSERT(v.banner);
    CL_LauncherUpdateView(&(updateStatus_t){ .state = UPDATE_READY, .version = "0.3.0", .current = "0.2.0" }, &v);
    T_STREQ(v.text, "Open Work Work 0.3.0 is ready \xe2\x80\x94 restart to apply");
    T_STREQ(v.button, "Restart");
    T_EQ(v.action, LU_RESTART);
    T_ASSERT(v.banner);
    CL_LauncherUpdateView(&(updateStatus_t){ .state = UPDATE_FAILED, .can_retry = true, .current = "0.2.0",
                                             .error = "no space" }, &v);
    T_STREQ(v.text, "Update failed: no space");
    T_STREQ(v.button, "Try Again");
    T_EQ(v.action, LU_INSTALL);
    T_ASSERT(v.banner);
    CL_LauncherUpdateView(&(updateStatus_t){ .state = UPDATE_FAILED, .current = "0.2.0", .error = "no space" }, &v);
    T_EQ(v.action, LU_RELEASES);
    T_ASSERT(v.banner);
    CL_LauncherUpdateView(&(updateStatus_t){ .looking = true, .can_look = true, .current = "0.5.0" }, &v);
    T_STREQ(v.text, "v0.5.0 \xc2\xb7 Checking...");
    T_EQ(v.action, LU_NONE);
    T_ASSERT(!v.banner);
    CL_LauncherUpdateView(&(updateStatus_t){ .answered = true, .can_look = true, .current = "0.5.0" }, &v);
    T_STREQ(v.text, "v0.5.0 \xc2\xb7 Up to date");
    T_STREQ(v.button, "Check");
    T_EQ(v.action, LU_CHECK);
    T_ASSERT(!v.banner);
    CL_LauncherUpdateView(&(updateStatus_t){ .answered = true, .current = "dev" }, &v);
    T_STREQ(v.text, "Dev build");
    T_EQ(v.action, LU_NONE);
    T_ASSERT(!v.banner);
    CL_LauncherUpdateView(&(updateStatus_t){ .can_look = true, .current = "0.5.0",
                                             .skipped = "cl_update_check is 0" }, &v);
    T_STREQ(v.text, "v0.5.0 \xc2\xb7 Updates off");
    T_EQ(v.action, LU_CHECK);
    T_ASSERT(!v.banner);
    CL_LauncherUpdateView(&(updateStatus_t){ .current = "dev", .skipped = "a dev build" }, &v);
    T_STREQ(v.text, "Development build");
    T_EQ(v.action, LU_NONE);
    T_ASSERT(!v.banner);
    CL_LauncherUpdateView(&(updateStatus_t){ .can_look = true, .current = "0.5.0" }, &v);
    T_STREQ(v.text, "v0.5.0 \xc2\xb7 Offline");
    T_ASSERT(!v.banner);
}

/* Bundled release-notes.json loads without any network check, and the title bar stays free of a version badge. */
static void LT_StepTitleClean(void) {
    ltText_t const *title = LT_Find("Open Work Work"), *play = LT_Find("Play"), *dev = NULL;
    if (lt.stage != 0 || !title || !play) return;
    for (uint32_t i = 0; i < lt.num_texts; i++)
        if (strstr(lt.texts[i].text, "Dev build") || strstr(lt.texts[i].text, "Development build")) dev = &lt.texts[i];
    if (!dev) return;
    T_ASSERT(!LT_Find("DEV")); /* no dominant version pill in the title bar */
    T_ASSERT(dev->rect.y > play->rect.y + play->rect.h); /* build version sits quietly in the rail footer */
    SDL_PushEvent(&(SDL_Event){ .type = SDL_QUIT });
    lt.stage++;
}

TEST(launcher, bundled_release_notes_and_clean_title_bar) {
    PATHSTR dir, share;
    char game_dir[MAX_PATHLEN + 32], notes_path[MAX_PATHLEN + 64];
    updNews_t news;
    FILE *f;
    snprintf(share, sizeof(share), "%s", Test_TempPath("launcher-bundled-share"));
    lt_mkdir(share);
    snprintf(game_dir, sizeof(game_dir), "%s/%s", share, BZ_GAME);
    lt_mkdir(game_dir);
    snprintf(notes_path, sizeof(notes_path), "%s/release-notes.json", game_dir);
    if ((f = fopen(notes_path, "wb"))) {
        fputs("{\"tag\":\"v0.5.0\",\"title\":\"Bundled notes\",\"entries\":[\"Works offline\",\"No check needed\"]}", f);
        fclose(f);
    }
    T_ASSERT(CL_UpdateReadBundledNews(share, &news));
    T_STREQ(news.tag, "v0.5.0");
    T_STREQ(news.title, "Bundled notes");
    T_EQ(news.num_entries, 2u);
    T_EQ(news.total_entries, 2u);
    T_STREQ(news.entries[0], "Works offline");
    T_ASSERT(!CL_UpdateReadBundledNews(Test_TempPath("launcher-missing-share"), &news));

    LT_Begin(LT_StepTitleClean);
    LT_Install("launcher-title-clean", true, dir);
    Cvar_Set("data", dir);
    T_EQ(LT_Run(1, (cstring_t *)lt_plain), LAUNCH_QUIT);
    T_EQ(lt.stage, 1u);
}

/* Skin polish: empty cl_launcher_theme must not crash (FS_ReadLooseFile("") opened the directory), edition/app icons
 * load from config cvars and clear on unload, and switching editions triggers the smooth accent/scene transition. */
TEST(launcher, skin_icons_empty_theme_and_transition) {
    PATHSTR dir;
    wc3Data_t data = { 0 };
    LT_Begin(NULL);
    LT_Install("launcher-skin-icons", true, dir);
    T_ASSERT(WC3Data_Probe(dir, &data));
    Cvar_Set("cl_launcher_theme", "");
    Cvar_Set("cl_launcher_skin_icon_v0", "Fixture\\RocIcon.blp");
    Cvar_Set("cl_launcher_skin_icon_v1", "Fixture\\TftIcon.blp");
    Cvar_Set("cl_launcher_skin_app_icon", "Fixture\\AppIcon.blp");
    Cvar_Set("cl_launcher_skin_accent_v0", "168 112 32");
    Cvar_Set("cl_launcher_skin_accent_v1", "36 110 176");

    CL_SkinLoad(&data);
    T_ASSERT(CL_SkinEditionIcon(false) != NULL);
    T_ASSERT(CL_SkinEditionIcon(true) != NULL);
    T_ASSERT(CL_SkinAppIcon() != NULL);
    T_FEQ(CL_SkinTransition(), 0.0f, 0.001f);
    color32_t const tft_acc = CL_SkinLiveAccent();
    T_EQ(tft_acc.r, 36u);
    T_EQ(tft_acc.g, 110u);
    T_EQ(tft_acc.b, 176u);

    CL_SkinEdition(false);
    T_ASSERT(CL_SkinTransition() > 0.0f);
    color32_t const roc_acc = CL_SkinAccent();
    T_EQ(roc_acc.r, 168u);
    T_EQ(roc_acc.g, 112u);
    T_EQ(roc_acc.b, 32u);

    CL_SkinUnload();
    T_ASSERT(CL_SkinEditionIcon(false) == NULL && CL_SkinEditionIcon(true) == NULL && CL_SkinAppIcon() == NULL);
    color32_t const mix = CL_SetupMix((color32_t){ 0, 100, 200, 255 }, (color32_t){ 100, 200, 0, 255 }, 0.5f);
    T_EQ(mix.r, 50u);
    T_EQ(mix.g, 150u);
    T_EQ(mix.b, 100u);
    color32_t const scl = CL_SetupScale((color32_t){ 200, 100, 50, 255 }, 1.5f, 128);
    T_EQ(scl.r, 255u);
    T_EQ(scl.g, 150u);
    T_EQ(scl.b, 75u);
    T_EQ(scl.a, 128u);

    Cvar_Set("cl_launcher_skin_icon_v0", "");
    Cvar_Set("cl_launcher_skin_icon_v1", "");
    Cvar_Set("cl_launcher_skin_app_icon", "");
    Cvar_Set("cl_launcher_skin_accent_v0", "");
    Cvar_Set("cl_launcher_skin_accent_v1", "");
}
