/*
 * cl_launcher.c - the launcher every start shows (docs/first-run-setup.md): the Warcraft III install in use with
 * Change, the edition, Play, the game's own updates, the newest release's news and the start's settings, with a small
 * Editor button beside Settings when a libeditor module is present.
 *
 * It runs from common/main.c before any game data is mounted, in the window and renderer the game then keeps (CL_Init
 * skips its own re.Init), and draws with the install's own menu art through cl_setup.c's look. Mouse, keyboard and
 * game controller (Steam Deck Game Mode) all work. It names no game rule: updates and news come from the updater
 * (cl_update.c), the Editor button from the module's presence. -play, a +map, +menu_*, +load, -connect or -data
 * start, and the "Start the game directly" setting go past it.
 */

#include "client.h"
#include "client/cl_editor.h"
#include "client/cl_launcher.h"
#include "client/cl_process.h"

/* The launcher page's controls, in Tab order. */
typedef enum {
    LN_ROC, LN_TFT, LN_PLAY, LN_SETTINGS, LN_UPDATE, LN_EDITOR, LN_CHANGE, LN_NOTES, NUM_LN
} launcherItem_t;
/* The settings dialog's rows. */
typedef enum { LS_DIRECT, LS_MUSIC, LS_DONE, NUM_LS } launcherSetting_t;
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

/* Where the D-pad and arrow keys go from each control: up, down, left, right, as the page places them: the art
 * column's foot top to bottom (the editions, Play with its settings beside it, the updater's button), the pills and
 * the news's button on the right. A move onto a control that is not there (Editor without its module, the updater's
 * button while it has nothing to do) goes on one more step the same way, or stays put (CL_LauncherMove). */
static launcherItem_t const launcher_moves[NUM_LN][4] = {
    [LN_ROC] = { LN_ROC, LN_TFT, LN_ROC, LN_EDITOR },
    [LN_TFT] = { LN_ROC, LN_PLAY, LN_TFT, LN_NOTES },
    [LN_PLAY] = { LN_TFT, LN_UPDATE, LN_PLAY, LN_SETTINGS },
    [LN_SETTINGS] = { LN_TFT, LN_UPDATE, LN_PLAY, LN_NOTES },
    [LN_UPDATE] = { LN_PLAY, LN_UPDATE, LN_UPDATE, LN_NOTES },
    [LN_EDITOR] = { LN_EDITOR, LN_NOTES, LN_ROC, LN_CHANGE },
    [LN_CHANGE] = { LN_CHANGE, LN_NOTES, LN_EDITOR, LN_CHANGE },
    [LN_NOTES] = { LN_CHANGE, LN_NOTES, LN_PLAY, LN_NOTES },
};

/* The window's own controls in the title bar, right to left: close, maximise (restore while maximised), minimise. */
typedef enum { WC_CLOSE, WC_MAXIMIZE, WC_MINIMIZE, NUM_WC } windowControl_t;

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
    "Start the game directly",
    "Music",
    "Done",
};

static struct {
    wc3Data_t install;      /* the install in use; install.roc is false while there is none */
    bool tft;               /* the edition: The Frozen Throne */
    bool editor;            /* a libeditor module is here (docs/editor.md) */
    bool update;            /* the updater's button is up: it has something to do (CL_LauncherDrawUpdate) */
    bool done;
    bool page;              /* the page has the input: no chooser or settings dialog on top */
    bool chooser;           /* the install chooser (cl_setup.c) is open */
    bool settings;          /* the settings dialog is open */
    int focus, hover;       /* page controls (launcherItem_t); hover -1: none */
    int sfocus, shover;     /* settings rows (launcherSetting_t) */
    char notice[320];
    bool dirty;             /* a choice config.cfg keeps */
    rect_t rects[NUM_LN], srects[NUM_LS], wrects[NUM_WC];
    int whover;             /* the window control under the mouse (windowControl_t); -1: none */
    uint32_t started;       /* SDL_GetTicks of the last start (Play or Editor); 0: none yet */
    bool started_editor;    /* that start was the editor's */
    bool keys;              /* the keyboard moved the focus: its ring shows (a controller shows it always) */
    bool idle, hidden;      /* the window lost the focus, or is minimised: frames slow down, or stop drawing */
    SDL_Cursor *hand;       /* the pointer over a control, as a desktop app shows it */
    float mx, my;           /* the pointer in FDF units, for the game's own cursor (CL_SkinCursor) */
    bool inside;            /* the pointer is over the window */
    bool over;              /* the pointer is over a control: the hand is up */
    float anim[NUM_LN];     /* smooth hover blend (0..1) per page control */
    float press[NUM_LN];    /* brief tactile press pulse (1..0) per page control */
    float wanim[NUM_WC];    /* smooth hover blend (0..1) per title-bar window control */
    float sanim[NUM_LS];    /* smooth hover blend (0..1) per settings row */
    float modal_a;          /* modal scrim fade-in (0..1) while a dialog is open */
    uint32_t anim_ms;       /* SDL_GetTicks of the previous frame for smooth animation dt */
    texture_t *app_icon;    /* shipped Open Work Work icon for the title bar before any install is mounted */
} ln;

static bool launcher_active;   /* the launcher loop runs: its commands answer */

#define LN_START_HOLD 1500 // milliseconds; a second Play or Editor this soon after a start is a double click: ignored
#define LN_START_SHOW 8000 // milliseconds; how long Play and the status line say the game or the editor is starting
#define LN_FRAME_MS 16     // milliseconds; a frame with the window in front, about 60 a second
#define LN_IDLE_MS 100     // milliseconds; a frame while another window (the game it started) has the focus
#define LN_WINDOW_H 720    // screen points; the window's least height: the page's own 720-pixel grid (SETUP_PX)
#define LN_HOVER_IN 9.5f   // per second; hover ramp-up speed (~105 ms to full glow)
#define LN_HOVER_OUT 6.5f  // per second; hover fade-out speed (~150 ms to rest)
#define LN_PRESS_DECAY 7.5f // per second; click recoil decay speed (~130 ms)
#define LN_MODAL_SPEED 8.0f // per second; modal backdrop fade speed (~125 ms)
#define LN_DT_CAP 0.05f    // seconds; clamp animation delta so idle or hitch frames never overshoot

/* ------------------------------------------------------------------------------------------------ choices */

/* The Editor button needs libeditor's entry point (docs/editor.md, cl_editor.c). Steam Deck Game Mode never shows it:
 * the editor wants the mouse and keyboard of Desktop Mode. */
static bool CL_LauncherFindEditor(void) { return !CL_SetupGameMode() && CL_EditorPresent(); }

bool CL_LauncherDirectArg(cstring_t arg) {
    for (size_t i = 0; i < sizeof(launcher_direct) / sizeof(*launcher_direct); i++) {
        cstring_t const d = launcher_direct[i];
        size_t const n = strlen(d);
        if (d[n - 1] == '*' ? !strncmp(arg, d, n - 1) : !strcmp(arg, d))
            return true;
    }
    return false;
}

static void CL_LauncherFinish(void) {
    ln.done = true;
}

static bool CL_LauncherShown(int item) { return (item != LN_EDITOR || ln.editor) && (item != LN_UPDATE || ln.update); }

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
    case LU_RESTART: CL_UpdateRestart(); CL_LauncherFinish(); break;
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

/* One step of a settings row (dir -1 or 1); Done closes the dialog. The display (window, borderless, its size) is
 * the game's, in its own Options (Video, Display): the launcher has its own window and the editor its own. */
static void CL_LauncherChangeSetting(int row, int dir) {
    cstring_t const var = row == LS_DIRECT ? "cl_launcher" : "cl_launcher_music";
    (void)dir; /* on/off rows: either way flips them */
    CL_SkinClick();
    if (row == LS_DONE) {
        ln.settings = false;
        return;
    }
    Cvar_Set(var, Cvar_Integer(var, 1) ? "0" : "1");
    ln.dirty = true;
}

/* A row's value: Start the game directly is on when the launcher is off (cl_launcher 0). */
static void CL_LauncherSettingValue(int row, string_t out, size_t size) {
    bool const on = row == LS_DIRECT ? !Cvar_Integer("cl_launcher", 1) : Cvar_Integer("cl_launcher_music", 1);
    snprintf(out, size, "%s", row == LS_DONE ? "" : on ? "On" : "Off");
}

/* Play and Editor: this program again as a process of its own, past the launcher (-play, -editor), with the install
 * and the edition chosen here, in a window of its own; the launcher stays open, as a game launcher does. The choices
 * are written first, so the started program reads them from config.cfg. */
static void CL_LauncherStart(bool editor) {
    cstring_t const args[] = { editor ? "-editor" : "-play", "-data", ln.install.path, ln.tft ? "-tft" : "-roc" };
    if (ln.started && SDL_GetTicks() - ln.started < LN_START_HOLD) return; /* a double click starts one */
    Cvar_Set("data", ln.install.path);
    Cmd_ExecuteString("writeconfig"), ln.dirty = false;
    ln.notice[0] = '\0';
    if (CL_StartSelf(args, sizeof(args) / sizeof(*args))) ln.started = SDL_GetTicks() | 1, ln.started_editor = editor;
    else
        snprintf(ln.notice, sizeof(ln.notice), "%s did not start. The log says why.", editor ? "The editor" : "The game");
}

/* A start a moment ago, of the editor or of the game: Play and the status line say so for LN_START_SHOW. */
static bool CL_LauncherStarting(bool editor) {
    return ln.started && ln.started_editor == editor && SDL_GetTicks() - ln.started < LN_START_SHOW;
}

static void CL_LauncherActivate(int item) {
    CL_SkinClick();
    if (item >= 0 && item < NUM_LN) ln.press[item] = 1.0f;
    switch (item) {
    case LN_ROC: case LN_TFT: CL_LauncherEdition(item == LN_TFT); break;
    case LN_PLAY: if (ln.install.roc) CL_LauncherStart(false); break;
    case LN_EDITOR: if (ln.editor && ln.install.roc) CL_LauncherStart(true); break;
    case LN_CHANGE: CL_SetupOpen(NULL, ln.install.roc), ln.chooser = true; break;
    case LN_UPDATE: CL_LauncherUpdateAction(); break;
    case LN_NOTES: CL_LauncherOpenNotes(); break;
    case LN_SETTINGS: ln.settings = true, ln.sfocus = LS_DIRECT, ln.shover = -1; break;
    }
}

/* ------------------------------------------------------------------------------------------------ page */
/* Laid out after a modern game launcher on the 720-pixel reference grid (SETUP_PX): a 40-pixel title bar with the
 * window's own controls; the game's art column on the left (x 0 to 320) with the game's name at its head and, at its
 * foot on solid dark, the edition, Play with its settings and the updater; the page beside it with the pills (Editor,
 * Change Folder) and the install they act on, and the news card under them, as tall as its content. */

#define LN_BAR_H SETUP_PX(40)  // FDF units; the title bar's height: the window controls are 46 by 40
#define LN_ART_W SETUP_PX(320) // FDF units; the art column's width: Play, its settings and 32-pixel margins
#define LN_M SETUP_PX(32)      // FDF units; the margin inside the column and around the page
#define LN_WC_W SETUP_PX(46)   // FDF units; a window control's width, as the system's own
#define LN_LOGO_Y 96           // reference pixels; the logo model's origin under the title bar: its art hangs above it
#define LN_ART_H 160           // reference pixels; the painting's hero band at the head of the news card
#define LN_HEADER_H SETUP_PX(68) // FDF units; the translucent action and install header bar on the right stage
#define LN_NEWS_TEXT ((color32_t){ 194, 200, 212, 255 }) // the news's body text: crisp contrast over dark glass
#define LN_OK_DOT ((color32_t){ 62, 214, 152, 255 })     // healthy install / up-to-date emerald status indicator

/* Advance smooth hover, click-recoil and modal fade animations from SDL_GetTicks(). */
static float CL_LauncherStep(float cur, float target, float speed, float dt) {
    return cur < target ? MIN(target, cur + speed * dt) : MAX(target, cur - speed * dt);
}

static void CL_LauncherTickAnim(void) {
    uint32_t const now = SDL_GetTicks();
    float const dt = ln.anim_ms ? MIN(LN_DT_CAP, (float)(now - ln.anim_ms) / 1000.0f) : 0.016f;
    ln.anim_ms = now;
    for (int i = 0; i < NUM_LN; i++) {
        bool const hov = ln.page && ln.hover == i;
        ln.anim[i] = CL_LauncherStep(ln.anim[i], hov ? 1.0f : 0.0f, hov ? LN_HOVER_IN : LN_HOVER_OUT, dt);
        ln.press[i] = CL_LauncherStep(ln.press[i], 0.0f, LN_PRESS_DECAY, dt);
    }
    for (int i = 0; i < NUM_WC; i++) {
        bool const hov = ln.whover == i;
        ln.wanim[i] = CL_LauncherStep(ln.wanim[i], hov ? 1.0f : 0.0f, hov ? LN_HOVER_IN : LN_HOVER_OUT, dt);
    }
    for (int i = 0; i < NUM_LS; i++) {
        bool const hov = ln.settings && ln.shover == i;
        ln.sanim[i] = CL_LauncherStep(ln.sanim[i], hov ? 1.0f : 0.0f, hov ? LN_HOVER_IN : LN_HOVER_OUT, dt);
    }
    ln.modal_a = CL_LauncherStep(ln.modal_a, ln.page ? 0.0f : 1.0f, LN_MODAL_SPEED, dt);
}

/* A control of the page in its rect (ln.rects[item], set by the caller), with animated hover and click recoil. */
static void CL_LauncherButton(int item, cstring_t label, uint32_t state) {
    if (ln.page && ln.focus == item && (ln.keys || look.have_controller)) state |= SB_FOCUS; /* none for the mouse */
    if (ln.page && ln.hover == item) state |= SB_HOVER;
    CL_SetupButtonEx(&ln.rects[item], label, state, ln.anim[item], ln.press[item]);
}

/* A 12-pixel uppercase section label; returns the y under it. */
static float CL_LauncherLabel(cstring_t text, float x, float y, float w) {
    return y + CL_SetupText(&(setupText_t){ look.label, text, x, y, w, SETUP_GREY, FONT_JUSTIFYLEFT }) + SETUP_PX(8);
}

/* The title bar: sleek obsidian chrome with the app emblem, build badge, drag handle and crisp window controls. */
static void CL_LauncherDrawBar(float W) {
    float const k = 1.0f / look.px, icon_s = SETUP_PX(24);
    color32_t const accent = CL_SkinLiveAccent();
    CL_SetupFill(0, 0, W, LN_BAR_H, (color32_t){ 10, 12, 16, 244 });
    CL_SetupFill(0, LN_BAR_H - look.px, W, look.px, (color32_t){ 255, 255, 255, 18 });
    CL_SetupShadeH(&(rect_t){ 0, LN_BAR_H - look.px, LN_ART_W * 1.35f, look.px }, accent, 0.72f, 0.0f);

    float tx = SETUP_PX(12);
    texture_t const *emblem = CL_SkinAppIcon() ? CL_SkinAppIcon() : ln.app_icon;
    if (emblem) {
        rect_t const er = { tx, (LN_BAR_H - icon_s) * 0.5f, icon_s, icon_s };
        re.DrawImageEx(&(drawImage_t){ .texture = emblem, .shader = SHADER_UI, .screen = er, .uv = { 0, 0, 1, 1 },
                                       .color = { 255, 255, 255, 255 } });
        tx += icon_s + SETUP_PX(9);
    } else {
        CL_SetupIcon(LUI_ICON_PIP, tx + SETUP_PX(5), LN_BAR_H * 0.5f, SETUP_PX(6), accent);
        tx += SETUP_PX(18);
    }
    CL_SetupText(&(setupText_t){ look.heading, "Open Work Work", tx, SETUP_PX(10), SETUP_PX(220),
                                 (color32_t){ 214, 220, 232, 255 }, FONT_JUSTIFYLEFT, false, true });
    char badge[40];
    bool const dev = !strcmp(BZ_VERSION, "dev");
    snprintf(badge, sizeof(badge), "%s%s", dev ? "" : "v", dev ? "DEV" : BZ_VERSION);
    float const bx = tx + CL_SetupWidth(look.heading, "Open Work Work") + SETUP_PX(10);
    float const bw = CL_SetupWidth(look.label, badge) + SETUP_PX(14), bh = SETUP_PX(19);
    rect_t const br = { bx, (LN_BAR_H - bh) * 0.5f, bw, bh };
    CL_SetupRoundFill(&br, SETUP_PX(4), (color32_t){ 255, 255, 255, 16 });
    CL_SetupRoundFrame(&br, SETUP_PX(4), look.px, (color32_t){ 255, 255, 255, 28 });
    CL_SetupText(&(setupText_t){ look.label, badge, br.x, br.y + SETUP_PX(3.5f), br.w, SETUP_GREY, FONT_JUSTIFYCENTER });

    for (int wc = 0; wc < NUM_WC; wc++) {
        rect_t const r = ln.wrects[wc] = (rect_t){ W - (wc + 1) * LN_WC_W, 0, LN_WC_W, LN_BAR_H };
        float const h = ln.wanim[wc];
        if (h > 0.01f)
            CL_SetupFill(r.x, r.y, r.w, r.h, wc == WC_CLOSE ? (color32_t){ 220, 38, 38, (uint8_t)(240 * h) }
                                                            : (color32_t){ 255, 255, 255, (uint8_t)(28 * h) });
        CL_SetupWindowMark(wc, &r, CL_SetupMix(SETUP_GREY, SETUP_WHITE, h));
    }
    if (ln.whover >= 0)
        CL_SetupTip(&ln.wrects[ln.whover], ln.whover == WC_CLOSE ? "Close" : ln.whover == WC_MINIMIZE ? "Minimize"
                    : re.GetWindowState() == WINDOW_MAXIMIZED ? "Restore" : "Maximize", false);
    re.SetWindowChrome(&(windowChrome_t){ .drag = { { 0, 0, (W - NUM_WC * LN_WC_W) * k, LN_BAR_H * k } }, .num_drag = 1,
                                          .border = 6 });
}

/* The updater at the column's foot: status pip or spinner, animated progress bar, and action pill when needed. */
static void CL_LauncherDrawUpdate(float x, float y, float w) {
    updateStatus_t status;
    launcherUpdateView_t view;
    float const bw = SETUP_PX(96), dot_w = SETUP_PX(16);
    color32_t const accent = CL_SkinLiveAccent();
    CL_UpdateStatus(&status);
    CL_LauncherUpdateView(&status, &view);
    bool const button = ln.update = view.action != LU_NONE;
    float const tw = (button ? w - bw - SETUP_PX(8) : w) - dot_w;
    if (view.progress >= 0)
        CL_SetupProgressBar(&(rect_t){ x, y - SETUP_PX(12), w, SETUP_PX(6) }, view.progress, accent, SDL_GetTicks());
    bool const starting = CL_LauncherStarting(false) || CL_LauncherStarting(true);
    bool const busy = starting || status.looking || status.state == UPDATE_DOWNLOADING;
    cstring_t const text = !starting ? view.text : ln.started_editor ? "The editor is starting in its own window."
                                                                     : "Warcraft III is starting in its own window.";
    color32_t const tcol = starting ? SETUP_WHITE : status.state == UPDATE_FAILED ? SETUP_RED
                         : status.state == UPDATE_NONE ? SETUP_GREY : SETUP_YELLOW;
    if (busy)
        re.DrawLoadingIndicator(&(rect_t){ x - SETUP_PX(2), y + SETUP_PX(5), SETUP_PX(16), SETUP_PX(16) },
                                SDL_GetTicks(), starting ? accent : tcol);
    else {
        color32_t const pcol = status.state == UPDATE_FAILED ? SETUP_RED
                             : status.state != UPDATE_NONE ? SETUP_YELLOW
                             : status.answered && !status.skipped[0] ? LN_OK_DOT : SETUP_GREY;
        CL_SetupIcon(LUI_ICON_PIP, x + SETUP_PX(4), y + SETUP_PX(13), SETUP_PX(5), pcol);
    }
    CL_SetupText(&(setupText_t){ look.small, text, x + dot_w, y + SETUP_PX(6), tw, tcol, FONT_JUSTIFYLEFT, true });
    /* No button while the updater has nothing to do (a development build, a check under way): a dead button reads as
     * a broken one. A move onto it then stays on Play (launcher_moves). */
    ln.rects[LN_UPDATE] = button ? (rect_t){ x + w - bw, y, bw, SETUP_PX(28) } : (rect_t){ 0 };
    if (button)
        CL_LauncherButton(LN_UPDATE, view.button,
                          SB_ON | (view.action == LU_INSTALL || view.action == LU_RESTART ? SB_ACCENT : 0));
}

/* One edition tile in the left column: sculpted card surface, edition crest icon, label and active indicator pip. */
static void CL_LauncherDrawEdition(int item, bool tft, cstring_t label, bool enabled, bool chosen) {
    rect_t const *r = &ln.rects[item];
    uint32_t const st = SB_SEGMENT | (enabled ? SB_ON : 0) | (chosen ? SB_DOWN : 0);
    CL_LauncherButton(item, "", st);
    texture_t const *icon = CL_SkinEditionIcon(tft);
    float const ix = r->x + SETUP_PX(12), is = SETUP_PX(26), iy = r->y + (r->h - is) * 0.5f;
    float const tx = icon ? ix + is + SETUP_PX(10) : r->x + SETUP_PX(16);
    if (icon) {
        uint8_t const a = enabled ? (chosen ? 255 : (uint8_t)(175 + 80 * ln.anim[item])) : 85;
        re.DrawImageEx(&(drawImage_t){ .texture = icon, .shader = SHADER_UI, .screen = { ix, iy, is, is },
                                       .uv = { 0, 0, 1, 1 }, .color = { 255, 255, 255, a } });
        CL_SetupFrame(&(rect_t){ ix, iy, is, is }, look.px,
                      chosen ? CL_SetupScale(CL_SkinLiveAccent(), 1.3f, 190) : (color32_t){ 255, 255, 255, 36 });
    }
    color32_t const tcol = !enabled ? SETUP_OFF : chosen ? SETUP_WHITE
                         : CL_SetupMix(SETUP_GREY, SETUP_WHITE, ln.anim[item]);
    float const ty = r->y + (r->h - SETUP_PX(14)) * 0.5f - SETUP_PX(2) + ln.press[item] * SETUP_PX(1);
    CL_SetupText(&(setupText_t){ look.body, label, tx, ty, r->x + r->w - tx - SETUP_PX(22), tcol, FONT_JUSTIFYLEFT,
                                 false, chosen });
    if (chosen && enabled)
        CL_SetupIcon(LUI_ICON_PIP, r->x + r->w - SETUP_PX(14), r->y + r->h * 0.5f, SETUP_PX(5), CL_SkinLiveAccent());
}

/* The left rail: clear around the animated Warcraft III logo at its head, shaded smoothly into deep obsidian at its
 * foot for the edition tiles, sculpted Play/Settings split button and updater status, edged with a glowing accent line. */
static void CL_LauncherDrawGame(void) {
    float const x = LN_M, w = LN_ART_W - 2 * LN_M, rh = SETUP_PX(44), ph = SETUP_PX(56), H = 0.6f;
    bool const have = ln.install.roc, starting = CL_LauncherStarting(false);
    float const upd = H - LN_M - SETUP_PX(28), play = upd - SETUP_PX(22) - ph;
    float const edit = play - SETUP_PX(22) - 2 * rh - SETUP_PX(6), label = edit - SETUP_PX(22);
    color32_t const accent = CL_SkinLiveAccent();
    float y;

    CL_SetupShade(&(rect_t){ 0, LN_BAR_H, LN_ART_W, SETUP_PX(120) }, SETUP_BAR, 0.58f, 0.0f);
    CL_SetupShade(&(rect_t){ 0, SETUP_PX(230), LN_ART_W, SETUP_PX(165) }, SETUP_BAR, 0.0f, 0.76f);
    CL_SetupShade(&(rect_t){ 0, SETUP_PX(395), LN_ART_W, SETUP_PX(65) }, SETUP_BAR, 0.76f, 0.94f);
    CL_SetupFill(0, SETUP_PX(460), LN_ART_W, H - SETUP_PX(460), (color32_t){ 11, 13, 17, 238 });
    /* Luminous sidebar edge: subtle base hairline with an accent glow centred on Play. */
    CL_SetupFill(LN_ART_W - look.px, LN_BAR_H, look.px, H - LN_BAR_H, (color32_t){ 255, 255, 255, 22 });
    CL_SetupShade(&(rect_t){ LN_ART_W - look.px, LN_BAR_H, look.px, play - LN_BAR_H }, accent, 0.14f, 0.65f);
    CL_SetupShade(&(rect_t){ LN_ART_W - look.px, play, look.px, H - play }, accent, 0.65f, 0.16f);

    y = LN_BAR_H + SETUP_PX(36);
    if (!CL_SkinLogo(LN_ART_W / 2, LN_BAR_H + SETUP_PX(LN_LOGO_Y))) { /* the game's own logo, else its name written */
        y += CL_SetupText(&(setupText_t){ look.big, "WARCRAFT III", x, y, w, SETUP_WHITE, FONT_JUSTIFYLEFT, false, true });
        CL_SetupText(&(setupText_t){ look.label, ln.tft ? "THE FROZEN THRONE" : "REIGN OF CHAOS", x + SETUP_PX(2), y,
                                     w, CL_SetupMix(accent, SETUP_WHITE, 0.45f), FONT_JUSTIFYLEFT, false, true });
    }

    if (ln.notice[0])
        CL_SetupText(&(setupText_t){ look.small, ln.notice, x, label - SETUP_PX(12) - CL_SetupMeasure(look.small,
                                     ln.notice, w), w, SETUP_RED, FONT_JUSTIFYLEFT, true });
    CL_LauncherLabel("EDITION", x, label, w);
    ln.rects[LN_ROC] = (rect_t){ x, edit, w, rh };
    ln.rects[LN_TFT] = (rect_t){ x, edit + rh + SETUP_PX(6), w, rh };
    CL_LauncherDrawEdition(LN_ROC, false, "Reign of Chaos", have, have && !ln.tft);
    CL_LauncherDrawEdition(LN_TFT, true, "The Frozen Throne", ln.install.tft, ln.tft);

    ln.rects[LN_PLAY] = (rect_t){ x, play, w - ph, ph };
    ln.rects[LN_SETTINGS] = (rect_t){ x + w - ph, play, ph, ph };
    cstring_t const play_label = starting ? "Starting..." : "Play";
    CL_LauncherButton(LN_PLAY, play_label, (have ? SB_ON : 0) | SB_BIG | SB_JOIN_R);
    float const pw = CL_SetupWidth(look.title, play_label);
    float const icx = ln.rects[LN_PLAY].x + (ln.rects[LN_PLAY].w - pw) * 0.5f - SETUP_PX(12);
    float const icy = play + ph * 0.5f + ln.press[LN_PLAY] * SETUP_PX(1);
    if (starting)
        re.DrawLoadingIndicator(&(rect_t){ icx - SETUP_PX(10), icy - SETUP_PX(10), SETUP_PX(20), SETUP_PX(20) },
                                SDL_GetTicks(), SETUP_WHITE);
    else if (have) CL_SetupIcon(LUI_ICON_PLAY, icx, icy, SETUP_PX(11.5f), SETUP_WHITE);

    CL_LauncherButton(LN_SETTINGS, "", SB_ON | SB_BIG | SB_DARK | SB_JOIN_L);
    CL_SetupIcon(LUI_ICON_SLIDERS, ln.rects[LN_SETTINGS].x + ph * 0.5f,
                 play + ph * 0.5f + ln.press[LN_SETTINGS] * SETUP_PX(1), SETUP_PX(18), SETUP_WHITE);
    if (ln.page && ln.hover == LN_SETTINGS) CL_SetupTip(&ln.rects[LN_SETTINGS], "Settings", true);
    CL_LauncherDrawUpdate(x, upd, w);
}

/* A glass action pill with an optional leading geometric icon; returns its right edge. */
static float CL_LauncherPillIcon(int item, cstring_t label, float x, float y, uint32_t state, bool has_icon,
                                 launcherIcon_t icon, bool icon_right) {
    float const pad = SETUP_PX(16), iw = has_icon ? SETUP_PX(20) : 0;
    float const lw = CL_SetupWidth(look.heading, label), w = lw + 2 * pad + iw, h = SETUP_PX(36);
    ln.rects[item] = (rect_t){ x, y, w, h };
    CL_LauncherButton(item, "", state);
    bool const on = state & SB_ON;
    color32_t const tc = !on ? SETUP_OFF : CL_SetupMix((color32_t){ 220, 225, 234, 255 }, SETUP_WHITE, ln.anim[item]);
    float const ty = y + (h - SETUP_PX(14)) * 0.5f - SETUP_PX(1) + ln.press[item] * SETUP_PX(1);
    float const tx = has_icon && !icon_right ? x + pad + iw : x + pad;
    CL_SetupText(&(setupText_t){ look.heading, label, tx, ty, lw + SETUP_PX(4), tc, FONT_JUSTIFYLEFT });
    if (has_icon) {
        float const icx = icon_right ? x + w - pad - SETUP_PX(5) : x + pad + SETUP_PX(6);
        CL_SetupIcon(icon, icx, y + h * 0.5f + ln.press[item] * SETUP_PX(1), SETUP_PX(12), tc);
    }
    return x + w;
}

/* The right stage over the live 3D scene: atmospheric vignette scrims, a sleek translucent top bar with Editor and
 * Change Folder pills, and the install status readout on the right. */
static void CL_LauncherDrawPage(float W) {
    float const x = LN_ART_W + LN_M, y = LN_BAR_H + SETUP_PX(16), right = W - LN_M;
    bool const have = ln.install.roc;
    char line[256], path[MAX_PATHLEN];
    float end = x;

    CL_SetupStageScrim(LN_ART_W, LN_BAR_H, LN_HEADER_H, W);
    if (ln.editor)
        end = CL_LauncherPillIcon(LN_EDITOR, "Editor", x, y, ln.install.roc ? SB_ON : 0, true, LUI_ICON_EDITOR, false) +
              SETUP_PX(10);
    else ln.rects[LN_EDITOR] = (rect_t){ 0 };
    end = CL_LauncherPillIcon(LN_CHANGE, "Change Folder", end, y, SB_ON, true, LUI_ICON_FOLDER, false) + SETUP_PX(24);

    if (have) WC3Data_Describe(&ln.install, line, sizeof(line));
    cstring_t const desc = have ? line : "No Warcraft III folder chosen";
    float const desc_w = CL_SetupWidth(look.body, desc);
    color32_t const pip = !have ? SETUP_RED : ln.install.problem[0] ? SETUP_YELLOW : LN_OK_DOT;
    if (right - desc_w - SETUP_PX(14) > end)
        CL_SetupIcon(LUI_ICON_PIP, right - desc_w - SETUP_PX(12), y + SETUP_PX(9), SETUP_PX(5), pip);
    CL_SetupText(&(setupText_t){ look.body, desc, end, y + SETUP_PX(1), right - end, have ? SETUP_WHITE : SETUP_RED,
                                 FONT_JUSTIFYRIGHT, false, true });
    if (have)
        CL_SetupText(&(setupText_t){ look.small, CL_SetupFit(look.small, ln.install.path, right - end, path, sizeof(path)),
                                     end, y + SETUP_PX(20), right - end, SETUP_GREY, FONT_JUSTIFYRIGHT });
}

/* A text drawn, or only measured when the news card is laid out before it is drawn; its height either way. */
static float CL_LauncherPut(bool draw, setupText_t const *t) {
    return draw ? CL_SetupText(t) : CL_SetupMeasure(t->font, t->text, t->w);
}

/* What's New: release tag badge, display headline with drop shadow, accent-pipped entries, and Release Notes pill. */
static float CL_LauncherNews(float x, float y, float w, float end, bool draw) {
    updNews_t news;
    updateStatus_t status;
    char line[256];
    float const top = y, bw = w - SETUP_PX(20);
    bool const have = CL_UpdateNews(&news);
    color32_t const accent = CL_SkinLiveAccent();
    if (!have) {
        CL_UpdateStatus(&status);
        if (status.looking) snprintf(line, sizeof(line), "Looking for the newest release...");
        else if (status.skipped[0]) snprintf(line, sizeof(line), "Release notes are not looked up at this start (%s). "
                                                                 "Every release's notes are on GitHub.", status.skipped);
        else snprintf(line, sizeof(line), "The newest release could not be read. Every release's notes are on GitHub.");
        y = CL_SetupBadge("WHAT'S NEW", x, y, draw);
        y += CL_LauncherPut(draw, &(setupText_t){ look.body, line, x, y, w, LN_NEWS_TEXT, FONT_JUSTIFYLEFT, true });
    } else {
        /* %.30s: tag is char[32] with its 'v' skipped; -O2's fortify cannot bound tag + 1 by itself */
        snprintf(line, sizeof(line), "OPEN WORK WORK %.30s", news.tag + 1);
        y = CL_SetupBadge(line, x, y, draw);
        if (news.title[0])
            y += SETUP_PX(14) + CL_LauncherPut(draw, &(setupText_t){ look.title, news.title, x, y, w, SETUP_WHITE,
                                                                     FONT_JUSTIFYLEFT, true, true });
        else if (!news.num_entries) /* update.json from before 0.3.0 carries no news */
            y += CL_LauncherPut(draw, &(setupText_t){ look.body, "This release's notes are on GitHub.", x, y, w,
                                                      LN_NEWS_TEXT, FONT_JUSTIFYLEFT, true });
        for (uint32_t i = 0; i < news.num_entries; i++) {
            float const h = CL_SetupMeasure(look.body, news.entries[i], bw);
            if (y + h > end - (i + 1 < news.num_entries ? SETUP_PX(24) : 0)) { /* keep a line for what did not fit */
                snprintf(line, sizeof(line), "and %u more in the release notes", (unsigned)(news.num_entries - i));
                y += SETUP_PX(10) + CL_LauncherPut(draw, &(setupText_t){ look.small, line, x + SETUP_PX(20), y, bw,
                                                                         SETUP_GREY, FONT_JUSTIFYLEFT });
                break;
            }
            if (draw) CL_SetupIcon(LUI_ICON_PIP, x + SETUP_PX(5), y + SETUP_PX(9), SETUP_PX(4.5f), accent);
            y += SETUP_PX(10) + CL_LauncherPut(draw, &(setupText_t){ look.body, news.entries[i], x + SETUP_PX(20), y, bw,
                                                                     LN_NEWS_TEXT, FONT_JUSTIFYLEFT, true });
        }
    }
    y += SETUP_PX(22);
    if (draw) CL_LauncherPillIcon(LN_NOTES, have ? "Release Notes" : "All Releases", x, y, SB_ON, true, LUI_ICON_LINK, true);
    return y + SETUP_PX(36) - top;
}

/* The featured What's New glass card: edition artwork framed inside the obsidian glass card with seamless dissolve. */
static void CL_LauncherDrawNews(float W) {
    float const x = LN_ART_W + LN_M, y = LN_BAR_H + LN_HEADER_H + SETUP_PX(24), cw = W - LN_ART_W - 2 * LN_M;
    float const pad = SETUP_PX(28), art_h = SETUP_PX(LN_ART_H);
    bool const art = CL_SkinHasArt();
    float const body_y = art ? y + art_h - SETUP_PX(20) : y + pad;
    float const w = MIN(cw - 2 * pad, SETUP_PX(680)), end = 0.6f - LN_M - pad - SETUP_PX(56);
    float const content = CL_LauncherNews(x + pad, body_y, w, end, false) + pad + (body_y - y);
    rect_t const card = { x, y, cw, MIN(0.6f - LN_M - y, MAX(SETUP_PX(210), content)) };

    CL_SetupPanel(&card, PANEL_CARD);
    CL_SetupCardArt(&card, art_h);
    CL_LauncherNews(x + pad, body_y, w, end, true);
}

static void CL_LauncherDrawSettings(float W) {
    rect_t const dialog = { W / 2 - 0.24f, 0.13f, 0.48f, 0.32f };
    float const x = dialog.x + 0.036f, w = dialog.w - 0.072f, row_h = 0.040f;
    float y = dialog.y + 0.036f;
    color32_t const accent = CL_SkinLiveAccent();
    char value[64];

    CL_SetupPanel(&dialog, PANEL_DIALOG);
    y += CL_SetupText(&(setupText_t){ look.title, "Settings", dialog.x, y, dialog.w, SETUP_WHITE, FONT_JUSTIFYCENTER,
                                      false, true }) + 0.016f;
    CL_SetupFill(x, y - 0.006f, w, look.px, (color32_t){ 255, 255, 255, 18 });
    for (int r = 0; r < LS_DONE; r++) {
        rect_t const rect = { x, y + r * row_h, w, row_h - 0.006f };
        bool const on = r == LS_DIRECT ? !Cvar_Integer("cl_launcher", 1) : Cvar_Integer("cl_launcher_music", 1);
        ln.srects[r] = rect;
        CL_SetupRoundFill(&rect, SETUP_PX(5),
                          CL_SetupMix((color32_t){ 22, 25, 33, 185 }, (color32_t){ 34, 39, 51, 225 }, ln.sanim[r]));
        if (ln.sfocus == r) CL_SetupHighlight(&rect, true);
        else CL_SetupRoundFrame(&rect, SETUP_PX(5), look.px, (color32_t){ 255, 255, 255, (uint8_t)(16 + 24 * ln.sanim[r]) });
        CL_LauncherSettingValue(r, value, sizeof(value));
        CL_SetupText(&(setupText_t){ look.body, launcher_setting_names[r], rect.x + SETUP_PX(14),
                                     rect.y + (rect.h - SETUP_PX(14)) * 0.5f, rect.w * 0.58f,
                                     ln.sfocus == r || ln.shover == r ? SETUP_WHITE : (color32_t){ 214, 220, 232, 255 },
                                     FONT_JUSTIFYLEFT });
        CL_SetupText(&(setupText_t){ look.small, value, rect.x, rect.y + (rect.h - SETUP_PX(13)) * 0.5f,
                                     rect.w - SETUP_PX(58), on ? SETUP_WHITE : SETUP_GREY, FONT_JUSTIFYRIGHT });
        CL_SetupToggle(rect.x + rect.w - SETUP_PX(48), rect.y + (rect.h - SETUP_PX(20)) * 0.5f, on, accent);
    }
    CL_SetupText(&(setupText_t){ look.small, "With Start the game directly on, the next start opens the main menu at "
                                 "once; -launcher shows this page again. The game's display (window or borderless) is "
                                 "in its Options, Video.",
                                 x, y + LS_DONE * row_h + 0.012f, w, SETUP_GREY, FONT_JUSTIFYLEFT, true });
    ln.srects[LS_DONE] = (rect_t){ dialog.x + (dialog.w - 0.14f) / 2, dialog.y + dialog.h - 0.062f, 0.14f, 0.032f };
    CL_SetupButtonEx(&ln.srects[LS_DONE], launcher_setting_names[LS_DONE],
                     SB_ON | SB_ACCENT | (ln.sfocus == LS_DONE ? SB_FOCUS : 0) | (ln.shover == LS_DONE ? SB_HOVER : 0),
                     ln.sanim[LS_DONE], 0.0f);
}

static void CL_LauncherDraw(void) {
    float W;
    if (!CL_SetupLayout(re.GetWindowSize())) return;
    W = look.wf;
    ln.page = !ln.chooser && !ln.settings;
    CL_LauncherTickAnim();
    CL_SetupBackground(W, 0.6f);
    float const trans = CL_SkinTransition();
    if (trans > 0.01f) CL_SetupFill(0, 0, W, 0.6f, (color32_t){ 11, 13, 17, (uint8_t)(145 * trans) });
    CL_LauncherDrawGame();
    CL_LauncherDrawPage(W);
    CL_LauncherDrawNews(W);
    if (ln.modal_a > 0.01f) CL_SetupFill(0, 0, W, 0.6f, (color32_t){ 5, 7, 11, (uint8_t)(175 * ln.modal_a) });
    if (!CL_SetupDrawPage(W) && ln.settings) CL_LauncherDrawSettings(W);
    CL_LauncherDrawBar(W); /* last: the title bar stays lit over a dialog's dimming */
    CL_SkinCursor(ln.mx, ln.my, ln.inside); /* over everything */
}

/* ------------------------------------------------------------------------------------------------ input */

static int CL_LauncherHit(rect_t const *rects, int count, float x, float y) {
    for (int i = 0; i < count; i++)
        if (CL_SetupInside(&rects[i], x, y)) return i;
    return -1;
}

static void CL_LauncherMove(int dir) {
    int const item = launcher_moves[ln.focus][dir], next = launcher_moves[item][dir];
    ln.focus = CL_LauncherShown(item) ? item : CL_LauncherShown(next) ? next : ln.focus;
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
        case SDLK_ESCAPE: break; /* backs out of a dialog only: the page is closed with its close button */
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
        case SDL_CONTROLLER_BUTTON_B: CL_LauncherFinish(); break;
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
        CL_LauncherFinish();
        return;
    case SDL_DROPFILE:
        CL_LauncherUseFolder(event->drop.file);
        SDL_free(event->drop.file);
        return;
    case SDL_WINDOWEVENT:
        re.WindowChanged(); /* a resized window: the renderer reads its new drawable at the next frame */
        switch (event->window.event) {
        case SDL_WINDOWEVENT_FOCUS_LOST: ln.idle = true; break;
        case SDL_WINDOWEVENT_LEAVE: ln.inside = false; break;
        case SDL_WINDOWEVENT_FOCUS_GAINED: ln.idle = false; break;
        case SDL_WINDOWEVENT_MINIMIZED: ln.hidden = true; break;
        case SDL_WINDOWEVENT_RESTORED:
        case SDL_WINDOWEVENT_SHOWN:
        case SDL_WINDOWEVENT_EXPOSED: ln.hidden = false; break;
        default: break;
        }
        return;
    case SDL_KEYDOWN:
        ln.keys = true;
        break;
    case SDL_CONTROLLERDEVICEADDED:
        if (SDL_GameControllerOpen(event->cdevice.which)) look.have_controller = true;
        return;
    case SDL_CONTROLLERBUTTONDOWN:
        look.have_controller = true;
        break;
    case SDL_MOUSEMOTION:
        ln.whover = CL_LauncherHit(ln.wrects, NUM_WC, event->motion.x * look.px, event->motion.y * look.px);
        ln.mx = event->motion.x * look.px, ln.my = event->motion.y * look.px, ln.inside = true;
        break;
    case SDL_MOUSEBUTTONDOWN: /* the window's own controls answer over any dialog */
        ln.keys = false;
        switch (event->button.button == SDL_BUTTON_LEFT ? CL_LauncherHit(ln.wrects, NUM_WC, event->button.x * look.px,
                                                                         event->button.y * look.px) : -1) {
        case WC_CLOSE: CL_LauncherFinish(); return;
        case WC_MAXIMIZE:
            re.SetWindowState(re.GetWindowState() == WINDOW_MAXIMIZED ? WINDOW_NORMAL : WINDOW_MAXIMIZED);
            return;
        case WC_MINIMIZE: re.SetWindowState(WINDOW_MINIMIZED); return;
        default: break;
        }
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
static void CL_LauncherQuit_f(void) { if (launcher_active) CL_LauncherFinish(); }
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

size2_t CL_LauncherWindowSize(size2_t area, bool fill) {
    uint32_t h = MAX(LN_WINDOW_H, area.height / 2), w = h * 16 / 9;
    if (fill) return area;
    if (w * 10 > area.width * 9) w = area.width * 9 / 10, h = w * 9 / 16;
    if (h * 10 > area.height * 9) h = area.height * 9 / 10, w = h * 16 / 9;
    return (size2_t){ w, h };
}

/* The launcher's own window: a plain one (VID_WINDOWED), whatever the game's display is (borderless at the desktop's
 * size by default), sized for the screen's free area by CL_LauncherWindowSize. Before 2026-12-08 the resize applied
 * the game's display, so with Borderless the launcher took the whole screen. */
static void CL_LauncherWindow(void) {
    SDL_Rect area;
    CL_InitRenderer(VID_WINDOWED);
    if (SDL_GetDisplayUsableBounds(0, &area)) {
        fprintf(stderr, "CL_Launcher: the screen's size is unknown (%s): the window keeps vid_mode's\n", SDL_GetError());
        return;
    }
    size2_t const size = CL_LauncherWindowSize((size2_t){ (uint32_t)area.w, (uint32_t)area.h }, CL_SetupGameMode());
    re.SetWindowSize(size.width, size.height, VID_WINDOWED);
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
    launcher_active = true;
    ln.focus = LN_PLAY, ln.hover = ln.shover = ln.whover = -1;
    CL_LauncherWindow();
    ln.app_icon = re.LoadTexture("open-work-work-icon.png");
    SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER);
    SDL_EventState(SDL_DROPFILE, SDL_ENABLE);
    for (int i = 0; i < SDL_NumJoysticks(); i++)
        if (SDL_IsGameController(i) && SDL_GameControllerOpen(i)) look.have_controller = true;
    CL_UpdateInit(); /* the start's look runs while the player reads the page */
    if (install) CL_LauncherSetInstall(install);
    if (install && args->edition) ln.tft = install->tft && Cvar_Integer("fs_expansion", 0), CL_SkinEdition(ln.tft);
    if (!install || args->setup) CL_SetupOpen(problem, install != NULL), ln.chooser = true;
    if (args->editor && !ln.editor)
        snprintf(ln.notice, sizeof(ln.notice), "This copy has no editor: its module (libeditor) is not beside the "
                                               "program.");
    fprintf(stderr, "CL_Launcher: %s\n", install ? install->path : "no Warcraft III folder yet");
}

/* The hand over a control the mouse can press (the page's, the settings', the window's own), the arrow elsewhere. */
static void CL_LauncherCursor(void) {
    bool const over = ln.whover >= 0 || (ln.page && ln.hover >= 0) || (ln.settings && ln.shover >= 0);
    if (over == ln.over) return;
    if (!ln.hand) ln.hand = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_HAND);
    ln.over = over;
    SDL_SetCursor(over && ln.hand ? ln.hand : SDL_GetDefaultCursor());
}

static void CL_LauncherFrame(void) {
    SDL_Event event;
    wc3Data_t chosen;
    setupState_t state;
    while (SDL_PollEvent(&event)) CL_LauncherEvent(&event);
    CL_ReapProcesses(); /* a game or an editor it started that ended */
    Com_RunCommandFile();
    state = CL_SetupState(&chosen);
    ln.chooser = state == SETUP_OPEN;
    if (state == SETUP_CHOSEN) CL_LauncherSetInstall(&chosen);
    if (state == SETUP_QUIT) CL_LauncherFinish();
    if (Com_ParentGone(SDL_GetTicks())) CL_LauncherFinish(); /* a hidden run that stopped here (sys_parent.c) */
    CL_LauncherCursor();
    CL_SkinFrame(!ln.idle && !ln.hidden); /* the start sound, the music behind the game it started or not */
    if (!ln.hidden) {
        re.BeginFrame();
        CL_LauncherDraw();
        if (CL_ScreenshotReady()) re.Screenshot();
        re.EndFrame();
    }
    /* Behind the game it started, or minimised, the launcher idles: it should not take frames from the game. */
    SDL_Delay(ln.idle || ln.hidden ? LN_IDLE_MS : LN_FRAME_MS);
}

/* The launcher's window closes: the install and the edition it shows are kept for the next start, written at once
 * when they changed. The game and the editor it started go on in their own processes. */
static launchResult_t CL_LauncherEnd(void) {
    bool const moved = ln.install.roc && strcmp(Cvar_String("data", ""), ln.install.path);
    launcher_active = false;
    if (ln.hand) SDL_SetCursor(SDL_GetDefaultCursor()), SDL_FreeCursor(ln.hand), ln.hand = NULL;
    CL_SetupClose();
    CL_SkinUnload();
    if (ln.install.roc) Cvar_Set("data", ln.install.path);
    CL_UpdateShutdown();
    if (moved || ln.dirty) Cmd_ExecuteString("writeconfig");
    fprintf(stderr, "CL_Launcher: closed %s\n", ln.install.path);
    return LAUNCH_QUIT;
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
    Cvar_GetD("cl_launcher_music", "1", CVAR_ARCHIVE, "the launcher's music (the edition's main-menu theme): 1=on, 0=off");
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
    bool const editor = args.editor && ln.editor; /* -editor goes past it like -play, to the editor */
    if (usable && (editor || (!args.launcher && !args.setup && !args.editor &&
                              (args.direct || !Cvar_Integer("cl_launcher", 1))))) {
        /* Past the launcher without -tft/-roc or -data: the edition it remembers. -data starts keep Reign of Chaos. */
        if (!args.edition && !args.data)
            Cvar_Set("fs_expansion", probe.tft && Cvar_Integer("cl_launcher_expansion", 1) ? "1" : "0");
        return editor ? LAUNCH_EDITOR : LAUNCH_PLAY;
    }
    CL_LauncherBegin(usable ? &probe : NULL, problem, &args);
    while (!ln.done) CL_LauncherFrame();
    return CL_LauncherEnd();
}
