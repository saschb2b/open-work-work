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
static cstring_t const setup_button_labels[NUM_BUTTONS] = { "Play", "Choose Folder...", "Search Again", "Quit" };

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
    float px;             /* FDF units per window pixel */
    float k;              /* text-scene units per FDF unit */
    float wf, ox;         /* window width in FDF units; left edge of the centred 0.8-wide canvas */
    rect_t row_rects[SETUP_MAX_ROWS], button_rects[NUM_BUTTONS];
    int hover;
    bool have_controller;
} setup;

/* ------------------------------------------------------------------------------------------------ look */
/* The setup wears Warcraft III's own glue-screen art whenever a found install can lend it: the animated main-menu
 * scene behind, the Battle.net dialog box, the list-box frame, the glue buttons and their highlights, and Friz
 * Quadrata, all read from the player's MPQs (mounted for the setup only, then closed again). With nothing found there is no art
 * to borrow, so the same layout is drawn in plain dark-and-gold shapes with the bundled Noto Sans. Sizes are FDF units
 * (screen height 0.6), as in the game's own menus. */

enum { PANEL_DIALOG, PANEL_BOX, PANEL_BUTTON, PANEL_BUTTON_OFF, PANEL_BUTTON_DOWN, NUM_PANELS };

static struct {
    cstring_t background, edge;
    float corner, tile, inset;
} const setup_panel_art[NUM_PANELS] = {
    /* DialogWar3.fdf "DialogBackdrop" */
    { "UI\\Widgets\\BattleNet\\bnet-dialoguebox-background.blp", "UI\\Widgets\\BattleNet\\bnet-dialoguebox-border.blp",
      0.064f, 0.128f, 0.01f },
    /* ListBoxWar3.fdf: StandardEditBoxBackdropTemplate */
    { "UI\\Widgets\\BattleNet\\bnet-inputbox-back.blp", "UI\\Widgets\\BattleNet\\bnet-inputbox-border.blp", 0.032f,
      0.064f, 0.004f },
    /* StandardButtonBackdropTemplate and its disabled and pushed variants */
    { "UI\\Widgets\\Glues\\GlueScreen-Button1-BackdropBackground.blp",
      "UI\\Widgets\\Glues\\GlueScreen-Button1-BackdropBorder.blp", 0.016f, 0.032f, 0.004f },
    { "UI\\Widgets\\Glues\\GlueScreen-Button1-BackdropBackground-Disabled.blp",
      "UI\\Widgets\\Glues\\GlueScreen-Button1-BackdropBorder-Disabled.blp", 0.016f, 0.032f, 0.004f },
    { "UI\\Widgets\\Glues\\GlueScreen-Button1-BackdropBackground.blp",
      "UI\\Widgets\\Glues\\GlueScreen-Button1-BackdropBorder-Down.blp", 0.016f, 0.032f, 0.004f },
};

static struct {
    bool wc3;                          /* the art below came from a found install */
    handle_t archives[3];              /* War3.mpq, War3x.mpq, War3Patch.mpq mounted for the setup */
    texture_t *background[NUM_PANELS], *edge[NUM_PANELS];
    texture_t *focus, *hover;          /* StandardButtonFocusHighlightTemplate, ...MouseOverHighlightTemplate */
    model_t *menu;                     /* the main menu's 3D scene (GlueSpriteLayerBackground) */
    uint32_t menu_time;
    char expansion[8];                 /* fs_expansion before the setup: The Frozen Throne art needs it on */
} skin;

/* StandardTemplates.fdf text colours */
static color32_t const SETUP_GOLD = { 252, 211, 18, 255 }, SETUP_WHITE = { 255, 255, 255, 255 };
static color32_t const SETUP_GREY = { 178, 178, 178, 255 }, SETUP_OFF = { 128, 128, 128, 255 };
static color32_t const SETUP_RED = { 255, 84, 64, 255 }, SETUP_SHADOW = { 0, 0, 0, 230 };

#ifndef _WIN32
static bool CL_BrowseDraw(float W);
static void CL_BrowseOpen(cstring_t dir);
#endif

/* Layout is in FDF units over the whole window (height 0.6, width setup.wf). Shapes are drawn in that scene, as the
 * game's menus are, so the glue borders tile exactly as in-game. Text switches to a scene of one unit per 2000 window
 * pixels, where glyphs bake at their on-screen size and stay sharp from 720p to 4K. */
static void CL_SceneFDF(void) { re.SetUIScene(&(rect_t){ 0, 0, setup.wf, 0.6f }); }
static void CL_SceneText(void) { re.SetUIScene(&(rect_t){ 0, 0, setup.wf * setup.k, 0.6f * setup.k }); }
static float CL_FX(float fdf) { return setup.ox + fdf; } /* x on the centred 0.8 x 0.6 canvas */

static void CL_SkinLoad(void) {
    static cstring_t const names[3] = { "War3.mpq", "War3x.mpq", "War3Patch.mpq" };
    wc3Data_t const *source = NULL;

    if (skin.wc3) return;
    for (uint32_t i = 0; i < setup.count && !source; i++)
        if (setup.found[i].roc) source = &setup.found[i];
    if (!source) return;
    for (int i = 0; i < 3; i++) {
        PATHSTR path;
        if ((i == 1 && !source->tft) || (i == 2 && !source->old_patch)) continue;
        if (FS_IsArchiveMounted(names[i])) continue; /* already the game's; not ours to close */
        if (WC3Data_ArchivePath(source->path, names[i], path, sizeof(path))) skin.archives[i] = FS_AddArchive(path);
    }
    if (!skin.archives[0] && !FS_IsArchiveMounted("War3.mpq")) return;
    /* The file system hides War3x.mpq content unless The Frozen Throne is the active edition. */
    snprintf(skin.expansion, sizeof(skin.expansion), "%s", Cvar_String("fs_expansion", "0"));
    if (source->tft) Cvar_Set("fs_expansion", "1");
    for (int p = 0; p < NUM_PANELS; p++) {
        skin.background[p] = re.LoadTexture(setup_panel_art[p].background);
        skin.edge[p] = re.LoadTexture(setup_panel_art[p].edge);
    }
    skin.focus = re.LoadTexture("UI\\Widgets\\Glues\\GlueScreen-Button-KeyboardHighlight.blp");
    skin.hover = re.LoadTexture("UI\\Widgets\\BattleNet\\bnet-button01-highlight-mouse.blp");
    skin.menu = re.LoadModel(source->tft ? "UI\\Glues\\MainMenu\\MainMenu3D_exp\\MainMenu3D_exp.mdx"
                                         : "UI\\Glues\\MainMenu\\MainMenu3D\\MainMenu3D.mdx");
    skin.wc3 = true;
    setup.font_height = 0; /* reload the fonts as Friz Quadrata */
}

static void CL_SkinUnload(void) {
    for (int i = 0; i < 3; i++) FS_RemoveArchive(skin.archives[i]);
    if (skin.wc3) Cvar_Set("fs_expansion", skin.expansion);
    memset(&skin, 0, sizeof(skin));
}

static font_t *CL_SetupFont(cstring_t noto, float fdf_size, uint32_t window_height) {
    /* A font size is half its height in window pixels (glyphs bake at 2 px per font unit). */
    uint32_t const size = (uint32_t)MAX(8.0f, fdf_size / 0.6f * window_height / 2);
    return re.LoadFont(skin.wc3 ? "Fonts\\FRIZQT__.TTF" : noto, size);
}

static void CL_SetupFonts(size2_t window) {
    uint32_t h = (uint32_t)window.height;
    if (setup.font_height == h && setup.body) return;
    setup.font_height = h;
    setup.title = CL_SetupFont("fonts/NotoSans-Bold.ttf", 0.019f, h);
    setup.heading = CL_SetupFont("fonts/NotoSans-Bold.ttf", 0.0135f, h);
    setup.body = CL_SetupFont("fonts/NotoSans-Regular.ttf", 0.0125f, h);
    setup.small = CL_SetupFont("fonts/NotoSans-Regular.ttf", 0.0108f, h);
}

/* Text with the glue screens' drop shadow; returns its height. */
static float CL_SetupText(font_t const *font, cstring_t text, float x, float y, float w, color32_t color,
                          uiFontJustificationH_t align, bool wrap) {
    float const k = setup.k;
    drawText_t draw = { .font = font, .text = text, .rect = { (x + 0.001f) * k, (y + 0.001f) * k, w * k, 1.0f },
                        .color = SETUP_SHADOW, .textWidth = w * k, .halign = align, .valign = FONT_JUSTIFYTOP,
                        .flags = wrap ? DRAW_WORD_WRAP : 0 };
    vec2_t size;
    if (!font || !text) return 0;
    CL_SceneText();
    size = re.GetTextSize(&draw);
    draw.rect.h = size.y;
    re.DrawText(&draw);
    draw.rect.x = x * k;
    draw.rect.y = y * k;
    draw.color = color;
    re.DrawText(&draw);
    CL_SceneFDF();
    return size.y / k;
}

/* Shorten a path from the middle ("/home/me/.../Warcraft III") until it fits `w`; the ends say the most. */
static cstring_t CL_SetupFit(font_t const *font, cstring_t text, float w, string_t out, size_t out_size) {
    size_t length = strlen(text), cut = 0;
    if (!font || length >= out_size) return text;
    for (;;) {
        drawText_t measure = { .font = font, .text = out, .textWidth = 1e6f, .rect = { 0, 0, 1e6f, 1 } };
        size_t const keep = length - cut, head = keep / 2, tail = keep - head;
        if (cut) snprintf(out, out_size, "%.*s...%s", (int)head, text, text + length - tail);
        else snprintf(out, out_size, "%s", text);
        if (re.GetTextSize(&measure).x <= w * setup.k || keep < 8) return out;
        cut += 2;
    }
}

static void CL_SetupFill(float x, float y, float w, float h, color32_t color) {
    re.DrawFill(&(rect_t){ x, y, w, h }, color);
}

static void CL_SetupFrame(rect_t const *r, float t, color32_t color) {
    CL_SetupFill(r->x, r->y, r->w, t, color);
    CL_SetupFill(r->x, r->y + r->h - t, r->w, t, color);
    CL_SetupFill(r->x, r->y, t, r->h, color);
    CL_SetupFill(r->x + r->w - t, r->y, t, r->h, color);
}

/* One of the glue panels: the game's own 9-slice backdrop, or a dark-and-gold stand-in without art. */
static void CL_SetupPanel(rect_t const *r, int panel) {
    float const px = setup.px;
    if (skin.wc3) {
        float const inset = (setup_panel_art[panel].inset);
        re.DrawBackdrop(&(drawBackdrop_t){ .screen = *r, .bg = { skin.background[panel], SETUP_WHITE },
                                           .edge = { skin.edge[panel], SETUP_WHITE },
                                           .backgroundSize = (setup_panel_art[panel].tile),
                                           .corner = { 0x1ff, setup_panel_art[panel].corner },
                                           .insets = { inset, inset, inset, inset }, .flags = DRAW_TILE });
        return;
    }
    switch (panel) {
    case PANEL_DIALOG: {
        rect_t inner = { r->x + 3 * px, r->y + 3 * px, r->w - 6 * px, r->h - 6 * px };
        CL_SetupFill(r->x, r->y, r->w, r->h, (color32_t){ 10, 9, 8, 240 });
        CL_SetupFrame(r, 3 * px, (color32_t){ 70, 54, 26, 255 });
        CL_SetupFrame(&inner, px, (color32_t){ 196, 152, 62, 255 });
        break;
    }
    case PANEL_BOX:
        CL_SetupFill(r->x, r->y, r->w, r->h, (color32_t){ 0, 0, 0, 190 });
        CL_SetupFrame(r, px, (color32_t){ 104, 86, 48, 255 });
        break;
    default: {
        bool const off = panel == PANEL_BUTTON_OFF;
        CL_SetupFill(r->x, r->y, r->w, r->h * 0.5f, off ? (color32_t){ 34, 34, 34, 255 } : (color32_t){ 52, 38, 22, 255 });
        CL_SetupFill(r->x, r->y + r->h * 0.5f, r->w, r->h * 0.5f,
                     off ? (color32_t){ 24, 24, 24, 255 } : (color32_t){ 30, 22, 12, 255 });
        CL_SetupFrame(r, 2 * px, off ? (color32_t){ 80, 80, 80, 255 } : (color32_t){ 172, 134, 58, 255 });
        break;
    }
    }
}

/* Keyboard/controller focus (the glue screens' keyboard highlight) and mouse-over glow, drawn additively. */
static void CL_SetupHighlight(rect_t const *r, bool focus) {
    texture_t const *texture = focus ? skin.focus : skin.hover;
    if (skin.wc3 && texture) {
        re.DrawImageEx(&(drawImage_t){ .texture = texture, .shader = SHADER_UI, .alphamode = BLEND_MODE_ADD,
                                       .screen = *r, .uv = { 0, 0, 1, 1 }, .color = SETUP_WHITE });
        return;
    }
    CL_SetupFill(r->x, r->y, r->w, r->h, focus ? (color32_t){ 255, 200, 60, 46 } : (color32_t){ 255, 255, 255, 22 });
    if (focus) CL_SetupFrame(r, setup.px, SETUP_GOLD);
}

static void CL_SetupButton(rect_t const *r, cstring_t label, bool enabled, bool focused, bool hovered) {
    CL_SetupPanel(r, enabled ? PANEL_BUTTON : PANEL_BUTTON_OFF);
    if (enabled && hovered) CL_SetupHighlight(r, false);
    if (focused) CL_SetupHighlight(r, true); /* even when disabled, so the controller never loses its place */
    CL_SetupText(setup.heading, label, r->x, r->y + (r->h - (0.0135f)) / 2 - (0.001f), r->w,
                 !enabled ? SETUP_OFF : focused || hovered ? SETUP_WHITE : SETUP_GOLD, FONT_JUSTIFYCENTER, false);
}

/* The main menu's animated 3D scene behind everything, as menu_glue_scene.c draws it; black without art. */
static void CL_SetupBackground(float W, float H) {
    uint32_t const now = SDL_GetTicks();
    renderEntity_t entity = { .model = skin.menu, .scale = 1.0f, .number = MAX_GAME_ENTITIES - 2,
                              .instance_id = (uintptr_t)&skin,
                              .flags = RF_NO_SHADOW | RF_NO_FOGOFWAR | RF_PORTRAIT_LIGHTING };
    CL_SetupFill(0, 0, W, H, (color32_t){ 0, 0, 0, 255 });
    if (!skin.wc3 || !skin.menu || !re.SetEntityAnimFrame(skin.menu, "Stand", &entity)) return;
    re.RenderFrame(&(viewDef_t){ .viewport = { 0, 0, 1, 1 }, .num_entities = 1, .entities = &entity, .time = now,
                                 .deltaTime = skin.menu_time && now >= skin.menu_time ? now - skin.menu_time : 0,
                                 .rdflags = RDF_NOWORLDMODEL | RDF_NOFRUSTUMCULL | RDF_USE_ENTITY_CAMERA |
                                            RDF_ISOLATED_PARTICLES });
    skin.menu_time = now;
    CL_SceneFDF();
    CL_SetupFill(0, 0, W, H, (color32_t){ 0, 0, 0, 80 }); /* keep the dialog the brightest thing on screen */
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

/* The dialog shared by the install list and the folder browser; returns the frame. */
static rect_t CL_SetupDialog(cstring_t title, cstring_t subtitle, color32_t subtitle_color, float *y) {
    rect_t const dialog = { CL_FX(0.07f), (0.03f), (0.66f), (0.515f) };
    CL_SetupPanel(&dialog, PANEL_DIALOG);
    *y = dialog.y + (0.042f);
    *y += CL_SetupText(setup.title, title, dialog.x, *y, dialog.w, SETUP_GOLD, FONT_JUSTIFYCENTER, false);
    *y += (0.008f);
    *y += CL_SetupText(setup.small, subtitle, dialog.x + (0.04f), *y, dialog.w - (0.08f), subtitle_color,
                       FONT_JUSTIFYCENTER, false);
    *y += (0.012f);
    return dialog;
}

static void CL_SetupFooter(float W, cstring_t controller, cstring_t keyboard) {
    CL_SetupText(setup.small, setup.have_controller ? controller : keyboard, 0, (0.558f), W, SETUP_GREY,
                 FONT_JUSTIFYCENTER, false);
}

static void CL_SetupDraw(void) {
    size2_t const window = re.GetWindowSize();
    float const pad = 0.035f, row_h = 0.05f, bh = 0.031f;
    float W, y, by;
    rect_t dialog, box;
    char line[256];

    if (window.width <= 0 || window.height <= 0) return;
    setup.px = 0.6f / window.height;                    /* FDF units per window pixel, for the mouse */
    setup.k = window.height / 2000.0f / 0.6f;           /* text scene units per FDF unit */
    setup.wf = W = 0.6f * window.width / window.height;
    setup.ox = (W - 0.8f) / 2;
    CL_SetupFonts(window);
    CL_SceneFDF();
    CL_SetupBackground(W, 0.6f);
#ifndef _WIN32
    if (CL_BrowseDraw(W)) return;
#endif

    dialog = CL_SetupDialog(setup.count ? "Select Warcraft III" : "Warcraft III Not Found",
                            "Open Work Work plays your own copy of Warcraft III.", SETUP_GREY, &y);
    by = dialog.y + dialog.h - (pad) - (bh);
    box = (rect_t){ dialog.x + (pad), y, dialog.w - (2 * pad), by - (0.05f) - y };
    CL_SetupPanel(&box, PANEL_BOX);

    if (setup.count) {
        for (int i = 0; i < CL_SetupRows(); i++) {
            wc3Data_t const *data = &setup.found[i];
            rect_t const rect = { box.x + (0.008f), box.y + (0.01f) + i * (row_h), box.w - (0.016f),
                                  (row_h - 0.004f) };
            bool const bad = !data->roc, warn = data->roc && data->problem[0];
            setup.row_rects[i] = rect;
            if (setup.row == i) CL_SetupFill(rect.x, rect.y, rect.w, rect.h, (color32_t){ 252, 211, 18, 26 });
            if (setup.hover == i) CL_SetupHighlight(&rect, false);
            if (setup.focus == i) CL_SetupHighlight(&rect, true);
            WC3Data_Describe(data, line, sizeof(line));
            CL_SetupText(setup.body, line, rect.x + (0.012f), rect.y + (0.007f), rect.w - (0.15f),
                         bad ? SETUP_OFF : setup.row == i ? SETUP_GOLD : SETUP_WHITE, FONT_JUSTIFYLEFT, false);
            CL_SetupText(setup.small, CL_SetupFit(setup.small, data->path, rect.w - 0.024f, line, sizeof(line)),
                         rect.x + 0.012f, rect.y + 0.027f, rect.w - 0.024f, SETUP_GREY, FONT_JUSTIFYLEFT, false);
            /* Where it was found; gold "check": it plays, but something is missing; red: it cannot play. */
            CL_SetupText(setup.small, bad ? "cannot play" : warn ? "check" : data->where, rect.x, rect.y + (0.008f),
                         rect.w - (0.012f), bad ? SETUP_RED : warn ? SETUP_GOLD : SETUP_GREY, FONT_JUSTIFYRIGHT,
                         false);
        }
        if (setup.count > SETUP_MAX_ROWS) {
            snprintf(line, sizeof(line), "and %u more", (unsigned)(setup.count - SETUP_MAX_ROWS));
            CL_SetupText(setup.small, line, box.x, box.y + box.h - (0.022f), box.w - (0.012f), SETUP_GREY,
                         FONT_JUSTIFYRIGHT, false);
        }
    } else {
        static cstring_t const steps[][2] = {
            { "Battle.net", "Install Warcraft III and choose the classic version. Its folder is usually "
                            "\"Warcraft III (Legacy)\"." },
            { "CD", "Install from the discs, or copy an installed Warcraft III folder to this computer." },
            { "Steam Deck", "Put that folder on the SD card or in Games in your home folder, then choose "
                            "Search Again." },
        };
        float ty = box.y + (0.016f), tx = box.x + (0.016f), tw = box.w - (0.032f);
        ty += CL_SetupText(setup.body, "This game needs the folder that contains War3.mpq. War3x.mpq in it adds The "
                                       "Frozen Throne.", tx, ty, tw, SETUP_WHITE, FONT_JUSTIFYLEFT, true);
        ty += (0.014f);
        for (size_t i = 0; i < sizeof(steps) / sizeof(*steps); i++) {
            float const label_w = (0.1f);
            CL_SetupText(setup.heading, steps[i][0], tx, ty, label_w, SETUP_GOLD, FONT_JUSTIFYLEFT, false);
            ty += CL_SetupText(setup.body, steps[i][1], tx + label_w, ty, tw - label_w, SETUP_WHITE, FONT_JUSTIFYLEFT,
                               true);
            ty += (0.01f);
        }
    }

    /* Under the list: a message, or what is wrong with the focused install. */
    {
        cstring_t text = setup.notice[0] ? setup.notice : NULL;
        color32_t color = setup.notice_error ? SETUP_RED : SETUP_WHITE;
        if (!text && setup.focus >= 0 && setup.focus < CL_SetupRows()) {
            wc3Data_t const *data = &setup.found[setup.focus];
            text = data->problem[0] ? data->problem
                 : data->reforged   ? "This is Warcraft III: Reforged. Open Work Work needs the classic files: in "
                                      "Battle.net, install the classic version."
                                    : NULL;
            color = data->roc ? SETUP_GOLD : SETUP_RED;
        }
        if (text) CL_SetupText(setup.small, text, box.x, box.y + box.h + (0.008f), box.w, color, FONT_JUSTIFYLEFT,
                               true);
    }

    {
        float const gap = (0.008f), bw = (box.w - gap * (NUM_BUTTONS - 1)) / NUM_BUTTONS;
        for (int b = 0; b < NUM_BUTTONS; b++) {
            rect_t const rect = { box.x + b * (bw + gap), by, bw, (bh) };
            setup.button_rects[b] = rect;
            CL_SetupButton(&rect, setup_button_labels[b], b != BUTTON_PLAY || CL_SetupCanPlay(),
                           setup.focus == CL_SetupRows() + b, setup.hover == CL_SetupRows() + b);
        }
    }
    CL_SetupFooter(W, "(A) Select     (X) Choose Folder     (Y) Search Again     (B) Quit",
                   "Enter  Select     Arrows  Move     Drop a folder on this window to use it");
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
    CL_SkinLoad();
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
    /* No system picker installed: the game's own browser does the job. */
    CL_BrowseOpen(getenv("HOME"));
    return false;
}
#endif


/* ------------------------------------------------------------------------------------------------ folder browser */
/* A folder browser drawn by the game itself: Steam Deck Game Mode has no usable system picker, and some desktops
 * have none. Controller first, no typing: A opens a folder, B goes up, Y uses the folder shown, X closes. */

#ifndef _WIN32
#include <dirent.h>
#include <sys/stat.h>

#define BROWSE_MAX 256
#define BROWSE_ROWS 16 /* most rows ever shown; the list fits what the window leaves */
enum { BROWSE_USE, BROWSE_HOME, BROWSE_MEDIA, BROWSE_CLOSE, NUM_BROWSE_BUTTONS };
static cstring_t const browse_labels[NUM_BROWSE_BUTTONS] = { "Use This Folder", "Home", "SD Card / USB", "Back" };

static struct {
    bool active;
    PATHSTR dir;
    char names[BROWSE_MAX][96];
    bool war3[BROWSE_MAX], reforged[BROWSE_MAX];
    uint32_t count;
    int focus;   /* 0: "up one folder", 1..count: folders, count+1+n: button n */
    int scroll;
    bool here_ok;
    int visible; /* rows that fit, set when drawn */
    rect_t rows[BROWSE_ROWS], buttons[NUM_BROWSE_BUTTONS];
} browse;

static int CL_BrowseCompare(void const *a, void const *b) {
    return strcasecmp((char const *)a, (char const *)b);
}

static void CL_BrowseOpen(cstring_t dir) {
    DIR *d = opendir(dir && *dir ? dir : "/");
    struct dirent *entry;
    wc3Data_t probe;

    snprintf(browse.dir, sizeof(browse.dir), "%s", dir && *dir ? dir : "/");
    browse.count = 0;
    while (d && (entry = readdir(d)) && browse.count < BROWSE_MAX) {
        char full[MAX_PATHLEN + 128];
        size_t const length = strlen(entry->d_name);
        struct stat st;
        if (entry->d_name[0] == '.' || length >= sizeof(browse.names[0])) continue;
        if (snprintf(full, sizeof(full), "%s/%s", strcmp(browse.dir, "/") ? browse.dir : "", entry->d_name) >=
            (int)sizeof(full))
            continue;
        if (stat(full, &st) != 0 || !S_ISDIR(st.st_mode)) continue;
        memcpy(browse.names[browse.count++], entry->d_name, length + 1);
    }
    if (d) closedir(d);
    qsort(browse.names, browse.count, sizeof(browse.names[0]), CL_BrowseCompare);
    for (uint32_t i = 0; i < browse.count; i++) {
        char full[MAX_PATHLEN + 128];
        if (snprintf(full, sizeof(full), "%s/%s", strcmp(browse.dir, "/") ? browse.dir : "", browse.names[i]) >=
            (int)sizeof(full))
            full[0] = '\0';
        browse.war3[i] = full[0] && WC3Data_Probe(full, &probe);
        browse.reforged[i] = full[0] && !browse.war3[i] && probe.reforged;
    }
    browse.here_ok = WC3Data_Probe(browse.dir, &probe);
    browse.focus = browse.here_ok ? (int)browse.count + 1 + BROWSE_USE : (browse.count ? 1 : 0);
    browse.scroll = 0;
    browse.active = true;
}

static void CL_BrowseUp(void) {
    PATHSTR parent;
    string_t slash;
    snprintf(parent, sizeof(parent), "%s", browse.dir);
    slash = strrchr(parent, '/');
    if (!slash || slash == parent) snprintf(parent, sizeof(parent), "/");
    else *slash = '\0';
    CL_BrowseOpen(parent);
}

static void CL_BrowseActivate(int target) {
    int const buttons = (int)browse.count + 1;
    if (target == 0) {
        CL_BrowseUp();
    } else if (target <= (int)browse.count) {
        char next[MAX_PATHLEN + 128];
        if (snprintf(next, sizeof(next), "%s/%s", strcmp(browse.dir, "/") ? browse.dir : "",
                     browse.names[target - 1]) < MAX_PATHLEN)
            CL_BrowseOpen(next);
    } else switch (target - buttons) {
    case BROWSE_USE:
        if (browse.here_ok) {
            browse.active = false;
            CL_SetupUseFolder(browse.dir);
        }
        break;
    case BROWSE_HOME:
        CL_BrowseOpen(getenv("HOME"));
        break;
    case BROWSE_MEDIA: {
        /* /run/media/<user> holds the SD card and USB drives on SteamOS and most desktops. */
        char media[MAX_PATHLEN];
        cstring_t user = getenv("USER");
        snprintf(media, sizeof(media), "/run/media/%s", user ? user : "");
        CL_BrowseOpen(user && *user ? media : "/run/media");
        break;
    }
    case BROWSE_CLOSE:
        browse.active = false;
        break;
    }
}

static void CL_BrowseMove(int dx, int dy) {
    int const buttons = (int)browse.count + 1, total = buttons + NUM_BROWSE_BUTTONS;
    if (dy) {
        if (browse.focus >= buttons) {
            if (dy < 0) browse.focus = buttons - 1;
        } else if (dy > 0 && browse.focus == buttons - 1) {
            browse.focus = buttons + BROWSE_USE;
        } else {
            browse.focus = MAX(0, MIN(buttons - 1, browse.focus + dy));
        }
    }
    if (dx) {
        if (browse.focus < buttons) browse.focus = buttons + (dx > 0 ? BROWSE_HOME : BROWSE_USE);
        else browse.focus = buttons + (browse.focus - buttons + dx + NUM_BROWSE_BUTTONS) % NUM_BROWSE_BUTTONS;
    }
    browse.focus = MAX(0, MIN(total - 1, browse.focus));
}

static bool CL_BrowseDraw(float W) {
    int const buttons = (int)browse.count + 1;
    float const pad = 0.035f, row_h = 0.029f, bh = 0.031f;
    rect_t dialog, box;
    float y, by;
    char shown[MAX_PATHLEN];

    if (!browse.active) return false;
    dialog = CL_SetupDialog("Choose Warcraft III Folder",
                            CL_SetupFit(setup.small, browse.dir, 0.58f, shown, sizeof(shown)),
                            browse.here_ok ? SETUP_GOLD : SETUP_GREY, &y);
    by = dialog.y + dialog.h - pad - bh;
    box = (rect_t){ dialog.x + pad, y, dialog.w - 2 * pad, by - 0.04f - y };
    CL_SetupPanel(&box, PANEL_BOX);
    browse.visible = MAX(1, MIN(BROWSE_ROWS, (int)((box.h - 0.02f) / row_h)));
    if (browse.focus < buttons) { /* keep the focused folder in view */
        if (browse.focus < browse.scroll) browse.scroll = browse.focus;
        if (browse.focus >= browse.scroll + browse.visible) browse.scroll = browse.focus - browse.visible + 1;
    }
    for (int i = 0; i < BROWSE_ROWS; i++) {
        int const item = browse.scroll + i;
        rect_t const rect = { box.x + 0.008f, box.y + 0.01f + i * row_h, box.w - 0.016f, row_h - 0.002f };
        bool const war3 = item > 0 && browse.war3[item - 1], reforged = item > 0 && browse.reforged[item - 1];
        if (i >= browse.visible || item > (int)browse.count) {
            browse.rows[i] = (rect_t){ 0 };
            continue;
        }
        browse.rows[i] = rect;
        if (browse.focus == item) CL_SetupHighlight(&rect, true);
        CL_SetupText(setup.body, item == 0 ? "..  (up one folder)" : browse.names[item - 1], rect.x + 0.012f,
                     rect.y + 0.006f, rect.w - 0.16f, war3 ? SETUP_GOLD : SETUP_WHITE, FONT_JUSTIFYLEFT, false);
        if (war3 || reforged)
            CL_SetupText(setup.small, war3 ? "Warcraft III" : "Reforged: cannot play", rect.x, rect.y + 0.007f,
                         rect.w - 0.012f, war3 ? SETUP_GOLD : SETUP_RED, FONT_JUSTIFYRIGHT, false);
    }
    CL_SetupText(setup.small, browse.here_ok ? "Warcraft III is in this folder: choose Use This Folder to play it."
                                             : "Open the folder that contains War3.mpq. Folders that have it are "
                                               "marked Warcraft III.",
                 box.x, box.y + box.h + 0.009f, box.w, browse.here_ok ? SETUP_GOLD : SETUP_GREY, FONT_JUSTIFYLEFT,
                 false);
    {
        float const gap = 0.008f, bw = (box.w - gap * (NUM_BROWSE_BUTTONS - 1)) / NUM_BROWSE_BUTTONS;
        for (int b = 0; b < NUM_BROWSE_BUTTONS; b++) {
            rect_t const rect = { box.x + b * (bw + gap), by, bw, bh };
            browse.buttons[b] = rect;
            CL_SetupButton(&rect, browse_labels[b], b != BROWSE_USE || browse.here_ok, browse.focus == buttons + b,
                           false);
        }
    }
    CL_SetupFooter(W, "(A) Open     (B) Up One Folder     (Y) Use This Folder     (X) Back",
                   "Enter  Open     Backspace  Up one folder     Escape  Back");
    return true;
}

static bool CL_BrowseEvent(SDL_Event const *event) {
    int const buttons = (int)browse.count + 1;
    if (!browse.active) return false;
    switch (event->type) {
    case SDL_KEYDOWN:
        switch (event->key.keysym.sym) {
        case SDLK_UP: CL_BrowseMove(0, -1); break;
        case SDLK_DOWN: CL_BrowseMove(0, 1); break;
        case SDLK_LEFT: CL_BrowseMove(-1, 0); break;
        case SDLK_RIGHT: case SDLK_TAB: CL_BrowseMove(1, 0); break;
        case SDLK_RETURN: case SDLK_KP_ENTER: CL_BrowseActivate(browse.focus); break;
        case SDLK_BACKSPACE: CL_BrowseUp(); break;
        case SDLK_ESCAPE: browse.active = false; break;
        default: break;
        }
        return true;
    case SDL_CONTROLLERBUTTONDOWN:
        setup.have_controller = true;
        switch (event->cbutton.button) {
        case SDL_CONTROLLER_BUTTON_DPAD_UP: CL_BrowseMove(0, -1); break;
        case SDL_CONTROLLER_BUTTON_DPAD_DOWN: CL_BrowseMove(0, 1); break;
        case SDL_CONTROLLER_BUTTON_DPAD_LEFT: CL_BrowseMove(-1, 0); break;
        case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: CL_BrowseMove(1, 0); break;
        case SDL_CONTROLLER_BUTTON_A: CL_BrowseActivate(browse.focus); break;
        case SDL_CONTROLLER_BUTTON_B: CL_BrowseUp(); break;
        case SDL_CONTROLLER_BUTTON_Y: CL_BrowseActivate(buttons + BROWSE_USE); break;
        case SDL_CONTROLLER_BUTTON_X: browse.active = false; break;
        default: break;
        }
        return true;
    case SDL_MOUSEWHEEL:
        /* The wheel moves the selection; the list follows it. */
        browse.focus = MAX(0, MIN(buttons - 1, MIN(browse.focus, buttons - 1) - event->wheel.y));
        return true;
    case SDL_MOUSEBUTTONDOWN: {
        float const x = event->button.x * setup.px, y = event->button.y * setup.px;
        for (int i = 0; i < BROWSE_ROWS; i++)
            if (browse.rows[i].w > 0 && CL_SetupInside(&browse.rows[i], x, y)) CL_BrowseActivate(browse.scroll + i);
        for (int b = 0; b < NUM_BROWSE_BUTTONS; b++)
            if (CL_SetupInside(&browse.buttons[b], x, y)) CL_BrowseActivate(buttons + b);
        return true;
    }
    default:
        return false;
    }
}

/* Game Mode (gamescope) gets the game's own browser: a system dialog there is unusable without a keyboard. */
static bool CL_SetupGameMode(void) {
    cstring_t desktop = getenv("XDG_CURRENT_DESKTOP");
    return (desktop && strstr(desktop, "gamescope")) || getenv("SteamGamepadUI") || getenv("GAMESCOPE_WAYLAND_DISPLAY");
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
#ifndef _WIN32
        if (CL_SetupGameMode()) {
            CL_BrowseOpen(getenv("HOME"));
            break;
        }
#endif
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

/* The renderer came up for the setup before any game data was mounted, so its start-up assets (terrain tables, team
 * colours, selection circles) found nothing; those misses are not cached. Load them again now that the chosen folder
 * is mounted. */
void CL_FirstRunSetupMounted(void) {
    if (re.LoadAssets) re.LoadAssets();
}

/* Scripted control through com_cmdfile, for tests and agents: setup_pick <folder>, setup_rescan, setup_quit, and
 * setup_button <a|b|x|y|up|down|left|right>, which presses a controller button through SDL's own event queue. */
static bool setup_active;
static void CL_SetupPick_f(void) { if (setup_active) CL_SetupUseFolder(Cmd_ArgsFrom(1)); }
static void CL_SetupButton_f(void) {
    static struct { cstring_t name; SDL_GameControllerButton button; } const names[] = {
        { "a", SDL_CONTROLLER_BUTTON_A }, { "b", SDL_CONTROLLER_BUTTON_B }, { "x", SDL_CONTROLLER_BUTTON_X },
        { "y", SDL_CONTROLLER_BUTTON_Y }, { "up", SDL_CONTROLLER_BUTTON_DPAD_UP },
        { "down", SDL_CONTROLLER_BUTTON_DPAD_DOWN }, { "left", SDL_CONTROLLER_BUTTON_DPAD_LEFT },
        { "right", SDL_CONTROLLER_BUTTON_DPAD_RIGHT },
    };
    if (!setup_active) return;
    for (size_t i = 0; i < sizeof(names) / sizeof(*names); i++) {
        if (strcasecmp(Cmd_Argv(1), names[i].name)) continue;
        SDL_PushEvent(&(SDL_Event){ .cbutton = { .type = SDL_CONTROLLERBUTTONDOWN, .button = (uint8_t)names[i].button,
                                                 .state = SDL_PRESSED } });
        return;
    }
    fprintf(stderr, "setup_button: a, b, x, y, up, down, left or right\n");
}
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
        Cmd_AddCommand("setup_button", CL_SetupButton_f);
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
        while (SDL_PollEvent(&event)) {
#ifndef _WIN32
            if (CL_BrowseEvent(&event)) continue;
#endif
            CL_SetupEvent(&event);
        }
        Com_RunCommandFile();
        re.BeginFrame();
        CL_SetupDraw();
        if (CL_ScreenshotReady()) re.Screenshot();
        re.EndFrame();
        SDL_Delay(16);
    }
    setup_active = false;
    CL_SkinUnload(); /* the chosen folder is mounted properly next, by FS_AddDataDirectory */
    if (!setup.done) return false;
    snprintf(out, out_size, "%s", setup.chosen);
    if (tft) *tft = setup.chosen_tft;
    fprintf(stderr, "CL_FirstRunSetup: using %s\n", setup.chosen);
    return true;
}

