/*
 * cl_setup.c - the first-run setup: find the player's Warcraft III files without a terminal
 * (docs/first-run-setup.md).
 *
 * It runs before any game data is mounted, so it draws with the renderer's plain 2D calls and the bundled Noto Sans
 * (share/fonts), never with Warcraft III's own art. Installs found in the usual places are listed; a folder can also
 * be chosen with the system's folder picker or dropped onto the window. Mouse, keyboard and game controller (Steam
 * Deck included) all work. The renderer it brings up is the one the game then keeps (CL_Init skips its own re.Init).
 */

#include "client.h"
#include "common/wc3data.h"

#ifdef _WIN32
#define COBJMACROS
#include <windows.h>
#include <shobjidl.h>
#endif

#define SETUP_MAX_ROWS 5

enum { BUTTON_PLAY, BUTTON_BROWSE, BUTTON_RESCAN, BUTTON_QUIT, NUM_BUTTONS };
static cstring_t const setup_button_labels[NUM_BUTTONS] = { "Play", "Choose folder...", "Search again", "Quit" };

static struct {
    wc3Data_t found[WC3DATA_MAX_FOUND];
    uint32_t count;
    int row;              /* selected install (-1: none) */
    int focus;            /* 0..rows-1: an install row, rows+n: button n */
    char notice[512];
    bool notice_error;
    bool done, quit;
    PATHSTR chosen;
    bool chosen_tft;
    font_t *title, *heading, *body, *small;
    uint32_t font_height; /* window height the fonts were made for */
    float px;             /* scene units per window pixel */
    rect_t row_rects[SETUP_MAX_ROWS], button_rects[NUM_BUTTONS];
    int hover;
    bool have_controller;
} setup;

/* ------------------------------------------------------------------------------------------------ drawing */

static color32_t const SETUP_BG_TOP = { 12, 16, 30, 255 }, SETUP_BG_BOTTOM = { 4, 6, 12, 255 };
static color32_t const SETUP_CARD = { 22, 28, 46, 235 }, SETUP_ROW = { 34, 42, 66, 255 }, SETUP_ROW_ON = { 58, 70, 110, 255 };
static color32_t const SETUP_GOLD = { 236, 190, 92, 255 }, SETUP_TEXT = { 236, 238, 245, 255 };
static color32_t const SETUP_DIM = { 150, 158, 180, 255 }, SETUP_RED = { 255, 128, 112, 255 }, SETUP_GREEN = { 130, 220, 150, 255 };

/* Fonts are baked at the size they appear on screen, so text stays sharp from 720p to 4K. */
static void CL_SetupFonts(size2_t window) {
    uint32_t h = (uint32_t)window.height;
    if (setup.font_height == h && setup.body) return;
    setup.font_height = h;
    setup.title = re.LoadFont("fonts/NotoSans-Bold.ttf", (uint32_t)MAX(12.0f, h * 0.046f / 2));
    setup.heading = re.LoadFont("fonts/NotoSans-Bold.ttf", (uint32_t)MAX(10.0f, h * 0.026f / 2));
    setup.body = re.LoadFont("fonts/NotoSans-Regular.ttf", (uint32_t)MAX(9.0f, h * 0.022f / 2));
    setup.small = re.LoadFont("fonts/NotoSans-Regular.ttf", (uint32_t)MAX(9.0f, h * 0.017f / 2));
}

static float CL_SetupText(font_t const *font, cstring_t text, float x, float y, float w, color32_t color,
                          uiFontJustificationH_t align, bool wrap) {
    drawText_t draw = { .font = font, .text = text, .rect = { x, y, w, 1.0f }, .color = color, .textWidth = w,
                        .halign = align, .valign = FONT_JUSTIFYTOP, .flags = wrap ? DRAW_WORD_WRAP : 0 };
    vec2_t size;
    if (!font || !text) return 0;
    size = re.GetTextSize(&draw);
    draw.rect.h = size.y;
    re.DrawText(&draw);
    return size.y;
}

static void CL_SetupFill(float x, float y, float w, float h, color32_t color) {
    re.DrawFill(&(rect_t){ x, y, w, h }, color);
}

static bool CL_SetupInside(rect_t const *r, float x, float y) {
    return x >= r->x && y >= r->y && x < r->x + r->w && y < r->y + r->h;
}

static int CL_SetupRows(void) {
    return (int)MIN(setup.count, SETUP_MAX_ROWS);
}

static bool CL_SetupCanPlay(void) {
    return setup.row >= 0 && setup.row < (int)setup.count && setup.found[setup.row].roc;
}

static void CL_SetupDraw(void) {
    size2_t const window = re.GetWindowSize();
    float const px = setup.px = 1.0f / 2000.0f; /* glyphs bake at 2 px per font unit; 1000 font units per scene unit */
    float const W = window.width * px, H = window.height * px, u = H / 100.0f;
    float const card_w = MIN(W * 0.92f, 150 * u), card_x = (W - card_w) / 2, pad = 4 * u;
    float y, inner = card_w - 2 * pad;
    char line[256];

    CL_SetupFonts(window);
    re.SetUIScene(&(rect_t){ 0, 0, W, H });
    for (int band = 0; band < 32; band++) {
        float t = band / 31.0f;
        color32_t c = { (uint8_t)(SETUP_BG_TOP.r + (SETUP_BG_BOTTOM.r - SETUP_BG_TOP.r) * t),
                        (uint8_t)(SETUP_BG_TOP.g + (SETUP_BG_BOTTOM.g - SETUP_BG_TOP.g) * t),
                        (uint8_t)(SETUP_BG_TOP.b + (SETUP_BG_BOTTOM.b - SETUP_BG_TOP.b) * t), 255 };
        CL_SetupFill(0, H * band / 32.0f, W, H / 32.0f + px, c);
    }

    y = 7 * u;
    y += CL_SetupText(setup.title, "Open Work Work", 0, y, W, SETUP_GOLD, FONT_JUSTIFYCENTER, false);
    y += 1.2f * u;
    y += CL_SetupText(setup.body, "Warcraft III, played with your own copy of the game.", 0, y, W, SETUP_DIM,
                      FONT_JUSTIFYCENTER, false);
    y += 5 * u;

    CL_SetupFill(card_x, y, card_w, H - y - 12 * u, SETUP_CARD);
    CL_SetupFill(card_x, y, card_w, 0.35f * u, SETUP_GOLD);
    y += pad;
    if (setup.count) {
        y += CL_SetupText(setup.heading, setup.count == 1 ? "Warcraft III found on this computer"
                                                            : "Warcraft III found on this computer: pick one",
                          card_x + pad, y, inner, SETUP_TEXT, FONT_JUSTIFYLEFT, false);
        y += 2.2f * u;
        for (int i = 0; i < CL_SetupRows(); i++) {
            wc3Data_t const *data = &setup.found[i];
            bool const on = setup.row == i, focused = setup.focus == i;
            float const row_h = 11.5f * u;
            rect_t const rect = { card_x + pad, y, inner, row_h };
            setup.row_rects[i] = rect;
            CL_SetupFill(rect.x, rect.y, rect.w, rect.h, on || setup.hover == i ? SETUP_ROW_ON : SETUP_ROW);
            if (focused) CL_SetupFill(rect.x, rect.y, 0.6f * u, rect.h, SETUP_GOLD);
            WC3Data_Describe(data, line, sizeof(line));
            CL_SetupText(setup.body, line, rect.x + 2.5f * u, rect.y + 1.6f * u, rect.w - 26 * u,
                         data->roc ? SETUP_TEXT : SETUP_DIM, FONT_JUSTIFYLEFT, false);
            CL_SetupText(setup.small, data->path, rect.x + 2.5f * u, rect.y + 6.2f * u, rect.w - 5 * u, SETUP_DIM,
                         FONT_JUSTIFYLEFT, false);
            CL_SetupText(setup.small, data->roc ? data->where : "cannot play", rect.x, rect.y + 1.9f * u,
                         rect.w - 2.5f * u, data->roc ? SETUP_GREEN : SETUP_RED, FONT_JUSTIFYRIGHT, false);
            y += row_h + 1.5f * u;
        }
        if (setup.count > SETUP_MAX_ROWS) {
            snprintf(line, sizeof(line), "and %u more", (unsigned)(setup.count - SETUP_MAX_ROWS));
            y += CL_SetupText(setup.small, line, card_x + pad, y, inner, SETUP_DIM, FONT_JUSTIFYLEFT, false);
        }
    } else {
        y += CL_SetupText(setup.heading, "We couldn't find Warcraft III on this computer", card_x + pad, y, inner,
                          SETUP_TEXT, FONT_JUSTIFYLEFT, false);
        y += 2.5f * u;
        y += CL_SetupText(setup.body,
                          "Open Work Work needs the classic game files: the folder that contains War3.mpq "
                          "(and War3x.mpq for The Frozen Throne).", card_x + pad, y, inner, SETUP_TEXT,
                          FONT_JUSTIFYLEFT, true);
        y += 2.5f * u;
        y += CL_SetupText(setup.small,
                          "From Battle.net: install Warcraft III and choose the classic (Legacy) game, usually in "
                          "\"Warcraft III (Legacy)\".   From the CDs: copy the folder of your installed game.   "
                          "Steam Deck: put the folder on the SD card or in your home folder, then search again.",
                          card_x + pad, y, inner, SETUP_DIM, FONT_JUSTIFYLEFT, true);
    }
    if (setup.notice[0]) {
        y += 2.5f * u;
        CL_SetupText(setup.body, setup.notice, card_x + pad, y, inner, setup.notice_error ? SETUP_RED : SETUP_GREEN,
                     FONT_JUSTIFYLEFT, true);
    }

    /* Buttons along the bottom of the card. */
    {
        float const bh = 7 * u, gap = 2 * u, bw = (inner - gap * (NUM_BUTTONS - 1)) / NUM_BUTTONS, by = H - 12 * u - pad - bh;
        for (int b = 0; b < NUM_BUTTONS; b++) {
            rect_t const rect = { card_x + pad + b * (bw + gap), by, bw, bh };
            bool const enabled = b != BUTTON_PLAY || CL_SetupCanPlay();
            bool const focused = setup.focus == CL_SetupRows() + b, hovered = setup.hover == CL_SetupRows() + b;
            color32_t fill = b == BUTTON_PLAY && enabled ? (color32_t){ 160, 112, 32, 255 } : SETUP_ROW;
            if (hovered || focused) fill = b == BUTTON_PLAY && enabled ? SETUP_GOLD : SETUP_ROW_ON;
            setup.button_rects[b] = rect;
            CL_SetupFill(rect.x, rect.y, rect.w, rect.h, fill);
            if (focused) CL_SetupFill(rect.x, rect.y + rect.h - 0.5f * u, rect.w, 0.5f * u, SETUP_TEXT);
            CL_SetupText(setup.heading, setup_button_labels[b], rect.x, rect.y + 1.6f * u, rect.w,
                         enabled ? SETUP_TEXT : SETUP_DIM, FONT_JUSTIFYCENTER, false);
        }
    }
    CL_SetupText(setup.small,
                 setup.have_controller ? "A  Select     X  Choose folder     Y  Search again     B  Quit"
                                       : "Enter  Select     Arrows  Move     Drop a folder on this window to use it",
                 0, H - 7 * u, W, SETUP_DIM, FONT_JUSTIFYCENTER, false);
}

/* ------------------------------------------------------------------------------------------------ actions */

static void CL_SetupNotice(bool error, cstring_t format, ...) {
    va_list args;
    va_start(args, format);
    vsnprintf(setup.notice, sizeof(setup.notice), format, args);
    va_end(args);
    setup.notice_error = error;
}

static void CL_SetupScan(void) {
    setup.count = WC3Data_Find(setup.found, WC3DATA_MAX_FOUND);
    setup.row = setup.count && setup.found[0].roc ? 0 : -1;
    setup.focus = setup.row >= 0 ? 0 : CL_SetupRows() + BUTTON_BROWSE;
}

/* A folder the player chose (dialog or drop): play it, or explain exactly what is wrong with it. */
static void CL_SetupUseFolder(cstring_t path) {
    wc3Data_t data;
    PATHSTR dir;

    snprintf(dir, sizeof(dir), "%s", path);
    if (!WC3Data_Probe(dir, &data) && !data.reforged) {
        /* A dropped War3.mpq (or any file in the folder) stands for its folder. */
        string_t slash = strrchr(dir, '/');
#ifdef _WIN32
        string_t back = strrchr(dir, '\\');
        if (!slash || (back && back > slash)) slash = back;
#endif
        if (slash) {
            *slash = '\0';
            WC3Data_Probe(dir, &data);
        }
    }
    if (data.roc) {
        snprintf(setup.chosen, sizeof(setup.chosen), "%s", data.path);
        setup.chosen_tft = data.tft;
        setup.done = true;
        return;
    }
    if (data.reforged)
        CL_SetupNotice(true, "That is Warcraft III: Reforged. Open Work Work needs the classic files: in Battle.net, "
                             "install the classic (Legacy) version, then choose the folder with War3.mpq.");
    else
        CL_SetupNotice(true, "There is no War3.mpq in %s. Choose the folder that contains War3.mpq, usually "
                             "\"Warcraft III\" or \"Warcraft III (Legacy)\".", path);
}

#ifdef _WIN32
static bool CL_SetupPickFolder(string_t out, size_t out_size) {
    IFileOpenDialog *dialog = NULL;
    IShellItem *item = NULL;
    PWSTR wide = NULL;
    DWORD options = 0;
    bool ok = false;
    HRESULT init = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);

    if (SUCCEEDED(CoCreateInstance(&CLSID_FileOpenDialog, NULL, CLSCTX_ALL, &IID_IFileOpenDialog, (void **)&dialog))) {
        IFileOpenDialog_GetOptions(dialog, &options);
        IFileOpenDialog_SetOptions(dialog, options | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM);
        IFileOpenDialog_SetTitle(dialog, L"Choose your Warcraft III folder (the one with War3.mpq)");
        if (SUCCEEDED(IFileOpenDialog_Show(dialog, NULL)) && SUCCEEDED(IFileOpenDialog_GetResult(dialog, &item)) &&
            SUCCEEDED(IShellItem_GetDisplayName(item, SIGDN_FILESYSPATH, &wide))) {
            ok = WideCharToMultiByte(CP_UTF8, 0, wide, -1, out, (int)out_size, NULL, NULL) > 0;
            CoTaskMemFree(wide);
        }
        if (item) IShellItem_Release(item);
        IFileOpenDialog_Release(dialog);
    }
    if (SUCCEEDED(init)) CoUninitialize();
    return ok;
}
#else
/* Desktop Linux and macOS: use whichever folder picker the desktop ships (portal-backed zenity/kdialog on most). */
static bool CL_SetupPickFolder(string_t out, size_t out_size) {
    static cstring_t const pickers[] = {
#ifdef __APPLE__
        "osascript -e 'POSIX path of (choose folder with prompt \"Choose your Warcraft III folder (the one with War3.mpq)\")' 2>/dev/null",
#endif
        "kdialog --title 'Choose your Warcraft III folder (the one with War3.mpq)' --getexistingdirectory \"$HOME\" 2>/dev/null",
        "zenity --file-selection --directory --title='Choose your Warcraft III folder (the one with War3.mpq)' 2>/dev/null",
        NULL
    };
    for (cstring_t const *picker = pickers; *picker; picker++) {
        char probe[64];
        FILE *pipe;
        size_t length;
        snprintf(probe, sizeof(probe), "command -v %.*s >/dev/null 2>&1", (int)strcspn(*picker, " "), *picker);
        if (system(probe) != 0) continue;
        if (!(pipe = popen(*picker, "r"))) continue;
        out[0] = '\0';
        if (!fgets(out, (int)out_size, pipe)) out[0] = '\0';
        pclose(pipe);
        length = strcspn(out, "\r\n");
        out[length] = '\0';
        while (length > 1 && out[length - 1] == '/') out[--length] = '\0';
        return out[0] != '\0';
    }
    CL_SetupNotice(true, "No folder picker is available on this system. Drop the Warcraft III folder onto this window, "
                         "or start the game with:  -data /path/to/Warcraft III");
    return false;
}
#endif

static void CL_SetupActivate(int target) {
    int const rows = CL_SetupRows();
    PATHSTR picked;

    if (target >= 0 && target < rows) {
        setup.row = target;
        if (setup.found[target].roc) CL_SetupUseFolder(setup.found[target].path);
        else CL_SetupUseFolder(setup.found[target].path); /* explains the Reforged folder */
        return;
    }
    switch (target - rows) {
    case BUTTON_PLAY:
        if (CL_SetupCanPlay()) CL_SetupUseFolder(setup.found[setup.row].path);
        break;
    case BUTTON_BROWSE:
        if (CL_SetupPickFolder(picked, sizeof(picked))) CL_SetupUseFolder(picked);
        break;
    case BUTTON_RESCAN:
        CL_SetupScan();
        CL_SetupNotice(false, setup.count ? "Search finished." : "Still nothing found. Choose the folder yourself, "
                                                                  "or drop it onto this window.");
        break;
    case BUTTON_QUIT:
        setup.quit = true;
        break;
    }
}

static void CL_SetupMove(int dx, int dy) {
    int const rows = CL_SetupRows(), total = rows + NUM_BUTTONS;
    if (dy) {
        if (setup.focus < rows) setup.focus = setup.focus + dy < 0 ? 0 : setup.focus + dy;
        else if (dy < 0 && rows) setup.focus = rows - 1;
        if (setup.focus >= rows && dy > 0) setup.focus = rows + BUTTON_PLAY;
    }
    if (dx) {
        if (setup.focus < rows) setup.focus = rows + (dx > 0 ? BUTTON_BROWSE : BUTTON_PLAY);
        else setup.focus = rows + (setup.focus - rows + dx + NUM_BUTTONS) % NUM_BUTTONS;
    }
    setup.focus = MAX(0, MIN(total - 1, setup.focus));
    if (setup.focus < rows) setup.row = setup.focus;
}

static int CL_SetupHit(float x, float y) {
    for (int i = 0; i < CL_SetupRows(); i++)
        if (CL_SetupInside(&setup.row_rects[i], x, y)) return i;
    for (int b = 0; b < NUM_BUTTONS; b++)
        if (CL_SetupInside(&setup.button_rects[b], x, y)) return CL_SetupRows() + b;
    return -1;
}

static void CL_SetupEvent(SDL_Event const *event) {
    switch (event->type) {
    case SDL_QUIT:
        setup.quit = true;
        break;
    case SDL_DROPFILE:
        CL_SetupUseFolder(event->drop.file);
        SDL_free(event->drop.file);
        break;
    case SDL_MOUSEMOTION:
        setup.hover = CL_SetupHit(event->motion.x * setup.px, event->motion.y * setup.px);
        break;
    case SDL_MOUSEBUTTONDOWN:
        if (event->button.button == SDL_BUTTON_LEFT) {
            int hit = CL_SetupHit(event->button.x * setup.px, event->button.y * setup.px);
            if (hit >= 0) {
                setup.focus = hit;
                CL_SetupActivate(hit);
            }
        }
        break;
    case SDL_KEYDOWN:
        switch (event->key.keysym.sym) {
        case SDLK_UP: CL_SetupMove(0, -1); break;
        case SDLK_DOWN: CL_SetupMove(0, 1); break;
        case SDLK_LEFT: CL_SetupMove(-1, 0); break;
        case SDLK_RIGHT: case SDLK_TAB: CL_SetupMove(1, 0); break;
        case SDLK_RETURN: case SDLK_KP_ENTER: case SDLK_SPACE: CL_SetupActivate(setup.focus); break;
        case SDLK_ESCAPE: setup.quit = true; break;
        default: break;
        }
        break;
    case SDL_CONTROLLERDEVICEADDED:
        if (SDL_GameControllerOpen(event->cdevice.which)) setup.have_controller = true;
        break;
    case SDL_CONTROLLERBUTTONDOWN:
        setup.have_controller = true;
        switch (event->cbutton.button) {
        case SDL_CONTROLLER_BUTTON_DPAD_UP: CL_SetupMove(0, -1); break;
        case SDL_CONTROLLER_BUTTON_DPAD_DOWN: CL_SetupMove(0, 1); break;
        case SDL_CONTROLLER_BUTTON_DPAD_LEFT: CL_SetupMove(-1, 0); break;
        case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: CL_SetupMove(1, 0); break;
        case SDL_CONTROLLER_BUTTON_A: CL_SetupActivate(setup.focus); break;
        case SDL_CONTROLLER_BUTTON_X: CL_SetupActivate(CL_SetupRows() + BUTTON_BROWSE); break;
        case SDL_CONTROLLER_BUTTON_Y: CL_SetupActivate(CL_SetupRows() + BUTTON_RESCAN); break;
        case SDL_CONTROLLER_BUTTON_B: setup.quit = true; break;
        default: break;
        }
        break;
    default:
        break;
    }
}

/* ------------------------------------------------------------------------------------------------ entry */

/* Scripted control through com_cmdfile, for tests and agents: setup_pick <folder>, setup_rescan, setup_quit. */
static bool setup_active;
static void CL_SetupPick_f(void) { if (setup_active) CL_SetupUseFolder(Cmd_ArgsFrom(1)); }
static void CL_SetupRescan_f(void) { if (setup_active) CL_SetupActivate(CL_SetupRows() + BUTTON_RESCAN); }
static void CL_SetupQuit_f(void) { if (setup_active) setup.quit = true; }

bool CL_FirstRunSetup(string_t out, size_t out_size, bool *tft, cstring_t problem) {
    memset(&setup, 0, sizeof(setup));
    setup.hover = -1;
    setup_active = true;
    if (!Cmd_Exists("setup_pick")) {
        Cmd_AddCommand("setup_pick", CL_SetupPick_f);
        Cmd_AddCommand("setup_rescan", CL_SetupRescan_f);
        Cmd_AddCommand("setup_quit", CL_SetupQuit_f);
    }
    if (!Cmd_Exists("screenshot")) Cmd_AddCommand("screenshot", CL_Screenshot_f);
    CL_InitRenderer();
    SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER);
    SDL_EventState(SDL_DROPFILE, SDL_ENABLE);
    for (int i = 0; i < SDL_NumJoysticks(); i++) {
        if (SDL_IsGameController(i) && SDL_GameControllerOpen(i)) setup.have_controller = true;
    }
    CL_SetupScan();
    if (problem && *problem) CL_SetupNotice(true, "%s", problem);
    fprintf(stderr, "CL_FirstRunSetup: %u Warcraft III folder(s) found\n", (unsigned)setup.count);
    while (!setup.done && !setup.quit) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) CL_SetupEvent(&event);
        Com_RunCommandFile();
        re.BeginFrame();
        CL_SetupDraw();
        if (CL_ScreenshotReady()) re.Screenshot();
        re.EndFrame();
        SDL_Delay(16);
    }
    setup_active = false;
    if (!setup.done) return false;
    snprintf(out, out_size, "%s", setup.chosen);
    if (tft) *tft = setup.chosen_tft;
    fprintf(stderr, "CL_FirstRunSetup: using %s\n", setup.chosen);
    return true;
}

