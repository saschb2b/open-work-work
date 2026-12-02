/*
 * cl_launcher.c - the launcher every start shows (docs/first-run-setup.md): the Warcraft III install in use with
 * Change, the edition, Play (and Editor beside it when a libeditor module is present), the game's own updates, the
 * newest release's news and the start's settings.
 *
 * It runs from common/main.c before any game data is mounted, in the window and renderer the game then keeps (CL_Init
 * skips its own re.Init), and draws with the install's own menu art through cl_setup.c's look. Mouse, keyboard and
 * game controller (Steam Deck Game Mode) all work. It names no game rule: updates and news come from the updater
 * (cl_update.c), the Editor button from the module's presence. -play, a +map, +menu_*, +load, -connect or -data
 * start, and the "Start the game directly" setting go past it.
 */

#include "client.h"
#include "client/cl_launcher.h"
#include "common/video_modes.h"

#if defined(_WIN32)
#define LAUNCHER_EDITOR_LIB "libeditor.dll"
#elif defined(__APPLE__)
#define LAUNCHER_EDITOR_LIB "libeditor.dylib"
#else
#define LAUNCHER_EDITOR_LIB "libeditor.so"
#endif

/* The launcher page's controls, in Tab order. */
typedef enum {
    LN_ROC, LN_TFT, LN_PLAY, LN_EDITOR, LN_CHANGE, LN_UPDATE, LN_NOTES, LN_SETTINGS, LN_QUIT, NUM_LN
} launcherItem_t;
/* The settings dialog's rows. */
typedef enum { LS_MODE, LS_FULLSCREEN, LS_DIRECT, LS_DONE, NUM_LS } launcherSetting_t;
enum { MOVE_UP, MOVE_DOWN, MOVE_LEFT, MOVE_RIGHT };

/* The start's command line as the launcher reads it. */
typedef struct {
    bool launcher; /* -launcher: show it even with "Start the game directly" on */
    bool setup;    /* -setup: show it with the install chooser open */
    bool edition;  /* -tft or -roc */
    bool data;     /* -data <folder> */
    bool editor;   /* -editor: the editor, when its module is here */
    bool direct;   /* an argument that starts the game directly (launcher_direct) */
} launcherArgs_t;

/* Where the D-pad and arrow keys go from each control: up, down, left, right. Editor without its module is not
 * there: a move onto it lands on Play, which then has its row to itself. */
static launcherItem_t const launcher_moves[NUM_LN][4] = {
    [LN_ROC] = { LN_SETTINGS, LN_PLAY, LN_ROC, LN_TFT },
    [LN_TFT] = { LN_SETTINGS, LN_EDITOR, LN_ROC, LN_NOTES },
    [LN_PLAY] = { LN_ROC, LN_CHANGE, LN_PLAY, LN_EDITOR },
    [LN_EDITOR] = { LN_TFT, LN_CHANGE, LN_PLAY, LN_NOTES },
    [LN_CHANGE] = { LN_PLAY, LN_UPDATE, LN_CHANGE, LN_NOTES },
    [LN_UPDATE] = { LN_CHANGE, LN_UPDATE, LN_UPDATE, LN_NOTES },
    [LN_NOTES] = { LN_QUIT, LN_NOTES, LN_UPDATE, LN_NOTES },
    [LN_SETTINGS] = { LN_SETTINGS, LN_NOTES, LN_ROC, LN_QUIT },
    [LN_QUIT] = { LN_QUIT, LN_NOTES, LN_SETTINGS, LN_QUIT },
};

/* Start arguments that go straight into the game, past the launcher; a trailing '*' takes any argument it begins. */
static cstring_t const launcher_direct[] = {
    "-play",
    "-data",
    "-data=*",
    "+map",
    "+menu_*",
    "+load",
    "-connect",
    "+connect",
    "+test",
};

static cstring_t const launcher_setting_names[NUM_LS] = {
    "Resolution",
    "Fullscreen",
    "Start the game directly",
    "Done",
};

static struct {
    wc3Data_t install;      /* the install in use; install.roc is false while there is none */
    bool tft;               /* the edition: The Frozen Throne */
    bool editor;            /* a libeditor module is here (docs/editor.md) */
    bool done;
    launchResult_t result;
    bool page;              /* the page has the input: no chooser or settings dialog on top */
    bool chooser;           /* the install chooser (cl_setup.c) is open */
    bool settings;          /* the settings dialog is open */
    int focus, hover;       /* page controls (launcherItem_t); hover -1: none */
    int sfocus, shover;     /* settings rows (launcherSetting_t) */
    char notice[320];
    bool dirty;             /* a choice config.cfg keeps */
    rect_t rects[NUM_LN], srects[NUM_LS];
} ln;

static bool launcher_active;   /* the launcher loop runs: its commands answer */
static bool launcher_renderer; /* it brought the renderer up before the data was mounted */

/* ------------------------------------------------------------------------------------------------ choices */

/* The Editor button needs libeditor's entry point (docs/editor.md); the library is opened to look and closed again.
 * Steam Deck Game Mode never shows it: the editor wants the mouse and keyboard of Desktop Mode. */
static bool CL_LauncherFindEditor(void) {
    void *lib = CL_SetupGameMode() ? NULL : SDL_LoadObject(LAUNCHER_EDITOR_LIB);
    bool const found = lib && SDL_LoadFunction(lib, "GetEditorAPI");
    if (lib) SDL_UnloadObject(lib);
    return found;
}

bool CL_LauncherDirectArg(cstring_t arg) {
    for (size_t i = 0; i < sizeof(launcher_direct) / sizeof(*launcher_direct); i++) {
        cstring_t const d = launcher_direct[i];
        size_t const n = strlen(d);
        if (d[n - 1] == '*' ? !strncmp(arg, d, n - 1) : !strcmp(arg, d))
            return true;
    }
    return false;
}

static void CL_LauncherFinish(launchResult_t result) {
    ln.result = result;
    ln.done = true;
}

static bool CL_LauncherShown(int item) { return item != LN_EDITOR || ln.editor; }

/* The install in use: its art, and the edition the launcher remembers when it has The Frozen Throne. */
static void CL_LauncherSetInstall(wc3Data_t const *data) {
    ln.install = *data;
    ln.tft = data->tft && Cvar_Integer("cl_launcher_expansion", 1);
    ln.notice[0] = '\0';
    ln.focus = LN_PLAY;
    CL_SkinLoad(data);
    CL_SkinEdition(ln.tft);
}

static void CL_LauncherEdition(bool tft) {
    if (!ln.install.roc || (tft && !ln.install.tft)) return;
    ln.tft = tft;
    ln.dirty = true;
    Cvar_Set("cl_launcher_expansion", tft ? "1" : "0");
    CL_SkinEdition(tft);
}

/* A folder dropped onto the window or picked by a script: the chooser takes it when open, else the page does. */
static void CL_LauncherUseFolder(cstring_t path) {
    wc3Data_t data;
    if (ln.chooser) CL_SetupUseFolder(path);
    else if (CL_SetupProbeFolder(path, &data, ln.notice, sizeof(ln.notice))) CL_LauncherSetInstall(&data);
}

/* The update row for one updater state: its line, its button and what the button does. */
void CL_LauncherUpdateView(updateStatus_t const *s, launcherUpdateView_t *out) {
    updVersion_t v;
    *out = (launcherUpdateView_t){ .button = "Check Now", .action = s->can_look ? LU_CHECK : LU_NONE, .progress = -1 };
    switch (s->state) {
    case UPDATE_AVAILABLE:
        if (s->can_install)
            snprintf(out->text, sizeof(out->text), "Open Work Work %s is out%s.", s->version,
                     s->lan_differs ? ": LAN games need it" : "");
        else
            snprintf(out->text, sizeof(out->text), "Open Work Work %s is out. This copy cannot update itself (%s).",
                     s->version, s->why_not);
        out->button = s->can_install ? "Update" : "Releases", out->action = s->can_install ? LU_INSTALL : LU_RELEASES;
        break;
    case UPDATE_DOWNLOADING:
        snprintf(out->text, sizeof(out->text), "Downloading Open Work Work %s: %u%%", s->version, s->percent);
        out->button = "Update", out->action = LU_NONE, out->progress = s->percent / 100.0f;
        break;
    case UPDATE_READY:
        snprintf(out->text, sizeof(out->text), "Open Work Work %s is ready: restart to finish the update.", s->version);
        out->button = "Restart", out->action = LU_RESTART;
        break;
    case UPDATE_FAILED:
        snprintf(out->text, sizeof(out->text), "The update failed: %s.", s->error);
        out->button = s->can_retry ? "Try Again" : "Releases", out->action = s->can_retry ? LU_INSTALL : LU_RELEASES;
        break;
    case UPDATE_NONE:
        if (s->looking) snprintf(out->text, sizeof(out->text), "Looking for a newer release..."), out->action = LU_NONE;
        else if (s->answered && UPD_ParseVersion(s->current, &v))
            snprintf(out->text, sizeof(out->text), "Open Work Work %s is the newest release.", s->current);
        else if (s->answered) snprintf(out->text, sizeof(out->text), "A development build: it does not update itself.");
        else if (s->skipped[0]) snprintf(out->text, sizeof(out->text), "No update check: %s.", s->skipped);
        else snprintf(out->text, sizeof(out->text), "The newest release could not be read.");
        break;
    }
}

static void CL_LauncherUpdateAction(void) {
    updateStatus_t status;
    launcherUpdateView_t view;
    CL_UpdateStatus(&status);
    CL_LauncherUpdateView(&status, &view);
    switch (view.action) {
    case LU_CHECK: Cmd_ExecuteString("update_check"); break;
    case LU_INSTALL: Cmd_ExecuteString("update_install"); break;
    case LU_RESTART: CL_UpdateRestart(); CL_LauncherFinish(LAUNCH_QUIT); break;
    case LU_RELEASES: Sys_OpenURL(UPD_RELEASES); break;
    case LU_NONE: break;
    }
}

/* Release Notes: the newest release's page, built from its tag (update.json carries no address); all releases when
 * no update.json was read. */
static void CL_LauncherOpenNotes(void) {
    updNews_t news;
    char url[UPD_URL_MAX];
    if (CL_UpdateNews(&news)) UPD_NotesUrl(news.tag, url, sizeof(url));
    else snprintf(url, sizeof(url), "%s", UPD_RELEASES);
    Sys_OpenURL(url);
}

static void CL_LauncherApplyVideo(void) {
    videoMode_t const *mode = video_mode_get(Cvar_Integer("vid_mode", BZ_VIDEO_MODE_DEFAULT));
    re.SetWindowSize(mode->width, mode->height);
}

/* One step of a settings row (dir -1 or 1), applied at once; Done closes the dialog. */
static void CL_LauncherChangeSetting(int row, int dir) {
    uint32_t const count = video_mode_count();
    uint32_t mode = Cvar_Integer("vid_native", 0) ? count : (uint32_t)Cvar_Integer("vid_mode", 0) % count;
    char text[16];
    switch (row) {
    case LS_MODE: /* the fixed modes, then the desktop's own size, as the game's options list them */
        mode = (mode + count + 1 + dir) % (count + 1);
        Cvar_Set("vid_native", mode == count ? "1" : "0");
        if (mode < count) snprintf(text, sizeof(text), "%u", mode), Cvar_Set("vid_mode", text);
        CL_LauncherApplyVideo();
        break;
    case LS_FULLSCREEN:
        Cvar_Set("vid_fullscreen", Cvar_Integer("vid_fullscreen", 0) ? "0" : "1");
        CL_LauncherApplyVideo();
        break;
    case LS_DIRECT:
        Cvar_Set("cl_launcher", Cvar_Integer("cl_launcher", 1) ? "0" : "1");
        break;
    default:
        ln.settings = false;
        return;
    }
    ln.dirty = true;
}

static void CL_LauncherSettingValue(int row, string_t out, size_t size) {
    videoMode_t const *mode = video_mode_get(Cvar_Integer("vid_mode", BZ_VIDEO_MODE_DEFAULT));
    switch (row) {
    case LS_MODE:
        if (Cvar_Integer("vid_native", 0)) snprintf(out, size, "Desktop");
        else snprintf(out, size, "%u x %u", (unsigned)mode->width, (unsigned)mode->height);
        break;
    case LS_FULLSCREEN: snprintf(out, size, "%s", Cvar_Integer("vid_fullscreen", 0) ? "On" : "Off"); break;
    case LS_DIRECT: snprintf(out, size, "%s", Cvar_Integer("cl_launcher", 1) ? "Off" : "On"); break;
    default: out[0] = '\0'; break;
    }
}

static void CL_LauncherActivate(int item) {
    switch (item) {
    case LN_ROC: case LN_TFT: CL_LauncherEdition(item == LN_TFT); break;
    case LN_PLAY: if (ln.install.roc) CL_LauncherFinish(LAUNCH_PLAY); break;
    case LN_EDITOR: if (ln.editor && ln.install.roc) CL_LauncherFinish(LAUNCH_EDITOR); break;
    case LN_CHANGE: CL_SetupOpen(NULL, ln.install.roc), ln.chooser = true; break;
    case LN_UPDATE: CL_LauncherUpdateAction(); break;
    case LN_NOTES: CL_LauncherOpenNotes(); break;
    case LN_SETTINGS: ln.settings = true, ln.sfocus = LS_MODE, ln.shover = -1; break;
    case LN_QUIT: CL_LauncherFinish(LAUNCH_QUIT); break;
    }
}

/* ------------------------------------------------------------------------------------------------ page */
/* Laid out like a game launcher: the edition's main-menu scene fills the window, the game's panel with a large Play
 * sits bottom left, the news on the right, Settings and Quit at the top right. FDF units, window height 0.6. */

/* A control of the page in its rect (ln.rects[item], set by the caller), with the page's focus and mouse-over. */
static void CL_LauncherButton(int item, cstring_t label, uint32_t state) {
    if (ln.page && ln.focus == item) state |= SB_FOCUS;
    if (ln.page && ln.hover == item) state |= SB_HOVER;
    CL_SetupButton(&ln.rects[item], label, state);
}

static void CL_LauncherDrawTop(float W) {
    float const m = 0.035f, bw = 0.085f, bh = 0.028f;
    updVersion_t v;
    char line[64];
    float const h = CL_SetupText(&(setupText_t){ look.big, "Open Work Work", m, 0.03f, 0.5f, SETUP_YELLOW,
                                                 FONT_JUSTIFYLEFT });
    if (UPD_ParseVersion(BZ_VERSION, &v)) snprintf(line, sizeof(line), "Version %s", BZ_VERSION);
    else snprintf(line, sizeof(line), "Development build");
    CL_SetupText(&(setupText_t){ look.small, line, m + 0.002f, 0.034f + h, 0.5f, SETUP_GREY, FONT_JUSTIFYLEFT });
    ln.rects[LN_SETTINGS] = (rect_t){ W - m - 2 * bw - 0.008f, 0.03f, bw, bh };
    ln.rects[LN_QUIT] = (rect_t){ W - m - bw, 0.03f, bw, bh };
    CL_LauncherButton(LN_SETTINGS, "Settings", SB_ON);
    CL_LauncherButton(LN_QUIT, "Quit", SB_ON);
}

/* The updater's line, its progress while downloading, and its one button. */
static void CL_LauncherDrawUpdate(float x, float y, float w) {
    updateStatus_t status;
    launcherUpdateView_t view;
    float const tw = w - 0.115f;
    CL_UpdateStatus(&status);
    CL_LauncherUpdateView(&status, &view);
    CL_SetupFill(x, y - 0.008f, w, look.px, (color32_t){ 104, 86, 48, 255 });
    CL_SetupText(&(setupText_t){ look.small, view.text, x, y + 0.002f, tw,
                                 status.state == UPDATE_FAILED ? SETUP_RED
                                 : status.state == UPDATE_NONE ? SETUP_GREY : SETUP_YELLOW, FONT_JUSTIFYLEFT, true });
    if (view.progress >= 0) {
        CL_SetupFill(x, y + 0.026f, tw, 0.005f, (color32_t){ 30, 22, 12, 255 });
        CL_SetupFill(x, y + 0.026f, tw * view.progress, 0.005f, SETUP_YELLOW);
    }
    ln.rects[LN_UPDATE] = (rect_t){ x + w - 0.105f, y, 0.105f, 0.028f };
    CL_LauncherButton(LN_UPDATE, view.button, view.action != LU_NONE ? SB_ON : 0);
}

/* The game's panel: the edition, Play (and Editor), the install in use with Change, and the updater. */
static void CL_LauncherDrawGame(float gw) {
    float const m = 0.035f, pad = 0.014f, gap = 0.008f, x = m + pad, iw = gw - 2 * pad, top = 0.31f;
    float const pw = ln.editor ? iw * 0.64f : iw, ew = (iw - gap) / 2, tw = iw - 0.095f;
    bool const have = ln.install.roc;
    char line[256], path[MAX_PATHLEN];
    rect_t const block = { m, top, gw, 0.235f };

    if (ln.notice[0])
        CL_SetupText(&(setupText_t){ look.small, ln.notice, m, top - 0.01f - CL_SetupMeasure(look.small, ln.notice, gw),
                                     gw, SETUP_RED, FONT_JUSTIFYLEFT, true });
    CL_SetupPanel(&block, PANEL_BOX);
    ln.rects[LN_ROC] = (rect_t){ x, top + pad, ew, 0.03f };
    ln.rects[LN_TFT] = (rect_t){ x + ew + gap, top + pad, ew, 0.03f };
    CL_LauncherButton(LN_ROC, "Reign of Chaos", (have ? SB_ON : 0) | (have && !ln.tft ? SB_DOWN : 0));
    CL_LauncherButton(LN_TFT, "The Frozen Throne", (ln.install.tft ? SB_ON : 0) | (ln.tft ? SB_DOWN : 0));
    ln.rects[LN_PLAY] = (rect_t){ x, top + 0.052f, pw, 0.058f };
    ln.rects[LN_EDITOR] = ln.editor ? (rect_t){ x + pw + gap, top + 0.052f, iw - pw - gap, 0.058f } : (rect_t){ 0 };
    CL_LauncherButton(LN_PLAY, "Play", (have ? SB_ON : 0) | SB_BIG);
    if (ln.editor) CL_LauncherButton(LN_EDITOR, "Editor", have ? SB_ON : 0);
    if (have) WC3Data_Describe(&ln.install, line, sizeof(line));
    CL_SetupText(&(setupText_t){ look.body, have ? line : "No Warcraft III folder chosen", x, top + 0.122f, tw,
                                 have ? SETUP_WHITE : SETUP_RED, FONT_JUSTIFYLEFT });
    if (have)
        CL_SetupText(&(setupText_t){ look.small, CL_SetupFit(look.small, ln.install.path, tw, path, sizeof(path)), x,
                                     top + 0.141f, tw, SETUP_GREY, FONT_JUSTIFYLEFT });
    ln.rects[LN_CHANGE] = (rect_t){ x + iw - 0.085f, top + 0.125f, 0.085f, 0.028f };
    CL_LauncherButton(LN_CHANGE, "Change", SB_ON);
    CL_LauncherDrawUpdate(x, top + 0.175f, iw);
}

/* What's New: the newest release's title and entries from update.json (docs/releases/<tag>.md), as many as fit. */
static void CL_LauncherDrawNews(float W, float nw) {
    rect_t const panel = { W - 0.035f - nw, 0.085f, nw, 0.46f };
    float const pad = 0.03f, x = panel.x + pad, w = nw - 2 * pad, end = panel.y + panel.h - pad - 0.042f;
    float y = panel.y + pad;
    updNews_t news;
    updateStatus_t status;
    char line[256];

    CL_SetupPanel(&panel, PANEL_DIALOG);
    y += CL_SetupText(&(setupText_t){ look.title, "What's New", x, y, w, SETUP_YELLOW, FONT_JUSTIFYLEFT }) + 0.01f;
    if (CL_UpdateNews(&news)) {
        /* %.30s: tag is char[32] with its 'v' skipped; -O2's fortify cannot bound tag + 1 by itself */
        snprintf(line, sizeof(line), "Open Work Work %.30s", news.tag + 1);
        y += CL_SetupText(&(setupText_t){ look.heading, line, x, y, w, SETUP_WHITE, FONT_JUSTIFYLEFT }) + 0.005f;
        if (news.title[0])
            y += CL_SetupText(&(setupText_t){ look.body, news.title, x, y, w, SETUP_YELLOW, FONT_JUSTIFYLEFT, true }) + 0.014f;
        else if (!news.num_entries) /* update.json from before 0.3.0 carries no news */
            CL_SetupText(&(setupText_t){ look.body, "This release's notes are on GitHub.", x, y, w, SETUP_GREY,
                                         FONT_JUSTIFYLEFT, true });
        for (uint32_t i = 0; i < news.num_entries; i++) {
            float const h = CL_SetupMeasure(look.small, news.entries[i], w - 0.014f);
            if (y + h > end - (i + 1 < news.num_entries ? 0.02f : 0)) { /* keep a line for what did not fit */
                snprintf(line, sizeof(line), "and %u more in the release notes", (unsigned)(news.num_entries - i));
                CL_SetupText(&(setupText_t){ look.small, line, x, y, w, SETUP_GREY, FONT_JUSTIFYLEFT });
                break;
            }
            CL_SetupFill(x + 0.002f, y + 0.0045f, 0.0045f, 0.0045f, SETUP_YELLOW);
            y += CL_SetupText(&(setupText_t){ look.small, news.entries[i], x + 0.014f, y, w - 0.014f, SETUP_WHITE,
                                              FONT_JUSTIFYLEFT, true }) + 0.006f;
        }
    } else {
        CL_UpdateStatus(&status);
        if (status.looking) snprintf(line, sizeof(line), "Looking for the newest release...");
        else if (status.skipped[0]) snprintf(line, sizeof(line), "No look for releases at this start: %s. Every "
                                                                 "release's notes are on GitHub.", status.skipped);
        else snprintf(line, sizeof(line), "The newest release could not be read. Every release's notes are on GitHub.");
        CL_SetupText(&(setupText_t){ look.body, line, x, y, w, SETUP_GREY, FONT_JUSTIFYLEFT, true });
    }
    ln.rects[LN_NOTES] = (rect_t){ x, panel.y + panel.h - pad - 0.03f, w, 0.03f };
    CL_LauncherButton(LN_NOTES, CL_UpdateNews(&news) ? "Release Notes" : "All Releases", SB_ON);
}

static void CL_LauncherDrawSettings(float W) {
    rect_t const dialog = { W / 2 - 0.23f, 0.12f, 0.46f, 0.33f };
    float const x = dialog.x + 0.04f, w = dialog.w - 0.08f, row_h = 0.036f;
    float y = dialog.y + 0.04f;
    char value[64];

    CL_SetupPanel(&dialog, PANEL_DIALOG);
    y += CL_SetupText(&(setupText_t){ look.title, "Settings", dialog.x, y, dialog.w, SETUP_YELLOW, FONT_JUSTIFYCENTER }) +
         0.02f;
    for (int r = 0; r < LS_DONE; r++) {
        rect_t const rect = { x, y + r * row_h, w, row_h - 0.004f };
        ln.srects[r] = rect;
        if (ln.shover == r) CL_SetupHighlight(&rect, false);
        if (ln.sfocus == r) CL_SetupHighlight(&rect, true);
        CL_LauncherSettingValue(r, value, sizeof(value));
        CL_SetupText(&(setupText_t){ look.body, launcher_setting_names[r], rect.x + 0.01f, rect.y + 0.009f,
                                     rect.w * 0.6f, SETUP_WHITE, FONT_JUSTIFYLEFT });
        CL_SetupText(&(setupText_t){ look.body, value, rect.x, rect.y + 0.009f, rect.w - 0.01f, SETUP_YELLOW,
                                     FONT_JUSTIFYRIGHT });
    }
    CL_SetupText(&(setupText_t){ look.small, "With Start the game directly on, the next start opens the main menu at "
                                 "once. Start Open Work Work with -launcher to see this page again.",
                                 x, y + LS_DONE * row_h + 0.01f, w, SETUP_GREY, FONT_JUSTIFYLEFT, true });
    ln.srects[LS_DONE] = (rect_t){ dialog.x + (dialog.w - 0.14f) / 2, dialog.y + dialog.h - 0.065f, 0.14f, 0.03f };
    CL_SetupButton(&ln.srects[LS_DONE], launcher_setting_names[LS_DONE],
                   SB_ON | (ln.sfocus == LS_DONE ? SB_FOCUS : 0) | (ln.shover == LS_DONE ? SB_HOVER : 0));
}

static void CL_LauncherDraw(void) {
    float W, nw, gw;
    if (!CL_SetupLayout(re.GetWindowSize())) return;
    W = look.wf;
    nw = MAX(0.3f, MIN(0.42f, W * 0.36f));
    gw = MIN(0.42f, W - nw - 0.105f);
    ln.page = !ln.chooser && !ln.settings;
    CL_SetupBackground(W, 0.6f);
    CL_SetupFill(0, 0, W, 0.6f, (color32_t){ 0, 0, 0, 50 });
    CL_LauncherDrawTop(W);
    CL_LauncherDrawGame(gw);
    CL_LauncherDrawNews(W, nw);
    if (!ln.page) CL_SetupFill(0, 0, W, 0.6f, (color32_t){ 0, 0, 0, 150 }); /* the dialog on top is all that is lit */
    if (CL_SetupDrawPage(W)) return;
    if (ln.settings) {
        CL_LauncherDrawSettings(W);
        CL_SetupFooter(W, "(A) Change     (B) Done", "Enter  Change     Left, Right  Change     Escape  Done");
        return;
    }
    CL_SetupFooter(W, "(A) Select     (Start) Play     (X) Change     (Y) Settings     (B) Quit",
                   "Enter  Select     Arrows  Move     Drop a Warcraft III folder on this window to use it");
}

/* ------------------------------------------------------------------------------------------------ input */

static int CL_LauncherHit(rect_t const *rects, int count, float x, float y) {
    for (int i = 0; i < count; i++)
        if (CL_SetupInside(&rects[i], x, y)) return i;
    return -1;
}

static void CL_LauncherMove(int dir) {
    int const item = launcher_moves[ln.focus][dir];
    ln.focus = CL_LauncherShown(item) ? item : LN_PLAY;
}

static void CL_LauncherTab(int dir) {
    do ln.focus = (ln.focus + dir + NUM_LN) % NUM_LN;
    while (!CL_LauncherShown(ln.focus));
}

static void CL_LauncherPageEvent(SDL_Event const *event) {
    int hit;
    switch (event->type) {
    case SDL_MOUSEMOTION:
        ln.hover = CL_LauncherHit(ln.rects, NUM_LN, event->motion.x * look.px, event->motion.y * look.px);
        break;
    case SDL_MOUSEBUTTONDOWN:
        hit = CL_LauncherHit(ln.rects, NUM_LN, event->button.x * look.px, event->button.y * look.px);
        if (event->button.button == SDL_BUTTON_LEFT && hit >= 0) ln.focus = hit, CL_LauncherActivate(hit);
        break;
    case SDL_KEYDOWN:
        switch (event->key.keysym.sym) {
        case SDLK_UP: CL_LauncherMove(MOVE_UP); break;
        case SDLK_DOWN: CL_LauncherMove(MOVE_DOWN); break;
        case SDLK_LEFT: CL_LauncherMove(MOVE_LEFT); break;
        case SDLK_RIGHT: CL_LauncherMove(MOVE_RIGHT); break;
        case SDLK_TAB: CL_LauncherTab(event->key.keysym.mod & KMOD_SHIFT ? -1 : 1); break;
        case SDLK_RETURN: case SDLK_KP_ENTER: case SDLK_SPACE: CL_LauncherActivate(ln.focus); break;
        case SDLK_ESCAPE: CL_LauncherFinish(LAUNCH_QUIT); break;
        default: break;
        }
        break;
    case SDL_CONTROLLERBUTTONDOWN:
        switch (event->cbutton.button) {
        case SDL_CONTROLLER_BUTTON_DPAD_UP: CL_LauncherMove(MOVE_UP); break;
        case SDL_CONTROLLER_BUTTON_DPAD_DOWN: CL_LauncherMove(MOVE_DOWN); break;
        case SDL_CONTROLLER_BUTTON_DPAD_LEFT: CL_LauncherMove(MOVE_LEFT); break;
        case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: CL_LauncherMove(MOVE_RIGHT); break;
        case SDL_CONTROLLER_BUTTON_A: CL_LauncherActivate(ln.focus); break;
        case SDL_CONTROLLER_BUTTON_START: CL_LauncherActivate(LN_PLAY); break;
        case SDL_CONTROLLER_BUTTON_X: CL_LauncherActivate(LN_CHANGE); break;
        case SDL_CONTROLLER_BUTTON_Y: CL_LauncherActivate(LN_SETTINGS); break;
        case SDL_CONTROLLER_BUTTON_B: CL_LauncherFinish(LAUNCH_QUIT); break;
        default: break;
        }
        break;
    default:
        break;
    }
}

/* The settings dialog: up and down pick a row, left and right (or A, Enter, a click) change it. */
static void CL_LauncherSettingsEvent(SDL_Event const *event) {
    int hit, move = 0, change = 0;
    switch (event->type) {
    case SDL_MOUSEMOTION:
        ln.shover = CL_LauncherHit(ln.srects, NUM_LS, event->motion.x * look.px, event->motion.y * look.px);
        return;
    case SDL_MOUSEBUTTONDOWN:
        hit = CL_LauncherHit(ln.srects, NUM_LS, event->button.x * look.px, event->button.y * look.px);
        if (event->button.button == SDL_BUTTON_LEFT && hit >= 0) ln.sfocus = hit, change = 1;
        break;
    case SDL_KEYDOWN:
        switch (event->key.keysym.sym) {
        case SDLK_UP: move = -1; break;
        case SDLK_DOWN: case SDLK_TAB: move = 1; break;
        case SDLK_LEFT: change = ln.sfocus != LS_DONE ? -1 : 0; break;
        case SDLK_RIGHT: change = ln.sfocus != LS_DONE ? 1 : 0; break;
        case SDLK_RETURN: case SDLK_KP_ENTER: case SDLK_SPACE: change = 1; break;
        case SDLK_ESCAPE: ln.settings = false; break;
        default: break;
        }
        break;
    case SDL_CONTROLLERBUTTONDOWN:
        switch (event->cbutton.button) {
        case SDL_CONTROLLER_BUTTON_DPAD_UP: move = -1; break;
        case SDL_CONTROLLER_BUTTON_DPAD_DOWN: move = 1; break;
        case SDL_CONTROLLER_BUTTON_DPAD_LEFT: change = ln.sfocus != LS_DONE ? -1 : 0; break;
        case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: change = ln.sfocus != LS_DONE ? 1 : 0; break;
        case SDL_CONTROLLER_BUTTON_A: change = 1; break;
        case SDL_CONTROLLER_BUTTON_B: case SDL_CONTROLLER_BUTTON_Y: ln.settings = false; break;
        default: break;
        }
        break;
    default:
        return;
    }
    ln.sfocus = MAX(0, MIN(NUM_LS - 1, ln.sfocus + move));
    if (change) CL_LauncherChangeSetting(ln.sfocus, change);
}

/* Every event of the launcher's window: quitting, drops and controllers for all of it, the rest to whatever is on
 * top (the chooser, the settings dialog or the page). */
void CL_LauncherEvent(SDL_Event const *event) {
    switch (event->type) {
    case SDL_QUIT:
        CL_LauncherFinish(LAUNCH_QUIT);
        return;
    case SDL_DROPFILE:
        CL_LauncherUseFolder(event->drop.file);
        SDL_free(event->drop.file);
        return;
    case SDL_WINDOWEVENT:
        re.WindowChanged(); /* a resized window: the renderer reads its new drawable at the next frame */
        return;
    case SDL_CONTROLLERDEVICEADDED:
        if (SDL_GameControllerOpen(event->cdevice.which)) look.have_controller = true;
        return;
    case SDL_CONTROLLERBUTTONDOWN:
        look.have_controller = true;
        break;
    default:
        break;
    }
    if (CL_SetupEvent(event)) return;
    if (ln.settings) CL_LauncherSettingsEvent(event);
    else CL_LauncherPageEvent(event);
}

/* ------------------------------------------------------------------------------------------------ entry */

/* Scripted control through com_cmdfile, for tests and agents (docs/first-run-setup.md): launcher_pick <folder>,
 * launcher_rescan, launcher_quit, and launcher_button <a|b|x|y|start|up|down|left|right>, which presses a controller
 * button through SDL's own event queue. */
static void CL_LauncherPick_f(void) { if (launcher_active) CL_LauncherUseFolder(Cmd_ArgsFrom(1)); }
static void CL_LauncherRescan_f(void) { if (launcher_active) CL_SetupRescan(); }
static void CL_LauncherQuit_f(void) { if (launcher_active) CL_LauncherFinish(LAUNCH_QUIT); }
static void CL_LauncherButton_f(void) {
    static struct { cstring_t name; SDL_GameControllerButton button; } const names[] = {
        { "a", SDL_CONTROLLER_BUTTON_A },
        { "b", SDL_CONTROLLER_BUTTON_B },
        { "x", SDL_CONTROLLER_BUTTON_X },
        { "y", SDL_CONTROLLER_BUTTON_Y },
        { "start", SDL_CONTROLLER_BUTTON_START },
        { "up", SDL_CONTROLLER_BUTTON_DPAD_UP },
        { "down", SDL_CONTROLLER_BUTTON_DPAD_DOWN },
        { "left", SDL_CONTROLLER_BUTTON_DPAD_LEFT },
        { "right", SDL_CONTROLLER_BUTTON_DPAD_RIGHT },
    };
    if (!launcher_active) return;
    for (size_t i = 0; i < sizeof(names) / sizeof(*names); i++) {
        if (strcasecmp(Cmd_Argv(1), names[i].name)) continue;
        SDL_PushEvent(&(SDL_Event){ .cbutton = { .type = SDL_CONTROLLERBUTTONDOWN, .button = (uint8_t)names[i].button,
                                                 .state = SDL_PRESSED } });
        return;
    }
    fprintf(stderr, "launcher_button: a, b, x, y, start, up, down, left or right\n");
}

static void CL_LauncherArgs(int argc, cstring_t *argv, launcherArgs_t *out) {
    *out = (launcherArgs_t){ 0 };
    for (int i = 1; i < argc; i++) {
        out->launcher |= !strcmp(argv[i], "-launcher");
        out->setup |= !strcmp(argv[i], "-setup");
        out->edition |= !strcmp(argv[i], "-tft") || !strcmp(argv[i], "-roc");
        out->data |= !strcmp(argv[i], "-data") || !strncmp(argv[i], "-data=", 6);
        out->editor |= !strcmp(argv[i], "-editor");
        out->direct |= CL_LauncherDirectArg(argv[i]);
    }
}

/* The window, the renderer, the controllers and the updater's look come up; then the install in use, or the chooser
 * when there is none (or on -setup). */
static void CL_LauncherBegin(wc3Data_t const *install, cstring_t problem, launcherArgs_t const *args) {
    static struct { cstring_t name; xcommand_t func; } const commands[] = {
        { "launcher_pick", CL_LauncherPick_f },
        { "launcher_rescan", CL_LauncherRescan_f },
        { "launcher_quit", CL_LauncherQuit_f },
        { "launcher_button", CL_LauncherButton_f },
    };
    for (size_t i = 0; i < sizeof(commands) / sizeof(*commands); i++)
        if (!Cmd_Exists(commands[i].name)) Cmd_AddCommand(commands[i].name, commands[i].func);
    if (!Cmd_Exists("screenshot")) Cmd_AddCommand("screenshot", CL_Screenshot_f);
    launcher_active = launcher_renderer = true;
    ln.focus = LN_PLAY, ln.hover = ln.shover = -1;
    CL_InitRenderer();
    SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER);
    SDL_EventState(SDL_DROPFILE, SDL_ENABLE);
    for (int i = 0; i < SDL_NumJoysticks(); i++)
        if (SDL_IsGameController(i) && SDL_GameControllerOpen(i)) look.have_controller = true;
    CL_UpdateInit(); /* the start's look runs while the player reads the page */
    if (install) CL_LauncherSetInstall(install);
    if (install && args->edition) ln.tft = install->tft && Cvar_Integer("fs_expansion", 0), CL_SkinEdition(ln.tft);
    if (!install || args->setup) CL_SetupOpen(problem, install != NULL), ln.chooser = true;
    if (args->editor && !ln.editor)
        snprintf(ln.notice, sizeof(ln.notice), "This copy has no editor yet: Open Work Work's editor comes as its own "
                                               "module once it is built.");
    fprintf(stderr, "CL_Launcher: %s\n", install ? install->path : "no Warcraft III folder yet");
}

static void CL_LauncherFrame(void) {
    SDL_Event event;
    wc3Data_t chosen;
    setupState_t state;
    while (SDL_PollEvent(&event)) CL_LauncherEvent(&event);
    Com_RunCommandFile();
    state = CL_SetupState(&chosen);
    ln.chooser = state == SETUP_OPEN;
    if (state == SETUP_CHOSEN) CL_LauncherSetInstall(&chosen);
    if (state == SETUP_QUIT) CL_LauncherFinish(LAUNCH_QUIT);
    re.BeginFrame();
    CL_LauncherDraw();
    if (CL_ScreenshotReady()) re.Screenshot();
    re.EndFrame();
    SDL_Delay(16);
}

/* The player's choices into the cvars the start goes on with, written at once (writeconfig) so a crash in the
 * first game does not lose them. */
static launchResult_t CL_LauncherEnd(void) {
    static cstring_t const names[] = { "play", "editor", "quit" };
    bool const moved = ln.install.roc && strcmp(Cvar_String("data", ""), ln.install.path);
    launcher_active = false;
    CL_SetupClose();
    CL_SkinUnload(); /* the chosen folder is mounted properly next, by FS_AddDataDirectory */
    if (ln.install.roc) Cvar_Set("data", ln.install.path);
    if (ln.result != LAUNCH_QUIT) Cvar_Set("fs_expansion", ln.tft ? "1" : "0");
    else CL_UpdateShutdown();
    if (moved || ln.dirty) Cmd_ExecuteString("writeconfig");
    fprintf(stderr, "CL_Launcher: %s %s\n", names[ln.result], ln.install.path);
    return ln.result;
}

launchResult_t CL_Launcher(int argc, cstring_t *argv) {
    launcherArgs_t args;
    wc3Data_t probe = { 0 };
    char problem[MAX_PATHLEN + 96] = "";
    cstring_t const dir = Cvar_String("data", "");
    bool usable;

    Cvar_GetD("cl_launcher", "1", CVAR_ARCHIVE, "the launcher at the start (docs/first-run-setup.md): 1=show, "
                                                "0=start the game directly");
    Cvar_GetD("cl_launcher_expansion", "1", CVAR_ARCHIVE, "the launcher's edition: 1=The Frozen Throne when the "
                                                          "install has it, 0=Reign of Chaos");
    if (Cvar_Integer("dedicated", 0)) return LAUNCH_PLAY; /* a dedicated server never shows UI */
    CL_LauncherArgs(argc, argv, &args);
    usable = dir && *dir && WC3Data_Probe(dir, &probe);
    if (dir && *dir && !usable)
        snprintf(problem, sizeof(problem), probe.reforged ? "%s holds Warcraft III: Reforged. Choose the classic game "
                                                            "files (the folder with War3.mpq)."
                                                          : "Your Warcraft III files are no longer in %s. Choose the "
                                                            "folder again.", dir);
    memset(&ln, 0, sizeof(ln));
    ln.editor = CL_LauncherFindEditor();
    if (usable && args.editor && ln.editor) return LAUNCH_EDITOR;
    if (usable && !args.launcher && !args.setup && !args.editor && (args.direct || !Cvar_Integer("cl_launcher", 1))) {
        /* Past the launcher without -tft/-roc or -data: the edition it remembers. -data starts keep Reign of Chaos. */
        if (!args.edition && !args.data)
            Cvar_Set("fs_expansion", probe.tft && Cvar_Integer("cl_launcher_expansion", 1) ? "1" : "0");
        return LAUNCH_PLAY;
    }
    CL_LauncherBegin(usable ? &probe : NULL, problem, &args);
    while (!ln.done) CL_LauncherFrame();
    return CL_LauncherEnd();
}

/* The launcher brought the renderer up before any game data was mounted, so its start-up assets (terrain tables, team
 * colours, selection circles) found nothing; those misses are not cached. Load them again now that the chosen folder
 * is mounted. */
void CL_LauncherMounted(void) {
    if (launcher_renderer) re.LoadAssets();
}
