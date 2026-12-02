/*
 * cl_setup.c - the launcher's Warcraft III install chooser, and the look both launcher pages draw with
 * (docs/first-run-setup.md).
 *
 * The chooser finds the player's Warcraft III files without a terminal: installs found in the usual places are
 * listed; a folder can also be chosen with the system's folder picker, the game's own folder browser, or dropped onto
 * the window. The launcher page (cl_launcher.c) opens it at the first start, when the remembered folder is gone, and
 * from its Change button, and takes the chosen install from CL_SetupState. Mouse, keyboard and game controller (Steam
 * Deck included) all work.
 */

#include <sys/stat.h>

#include "client.h"
#include "client/cl_launcher.h"

#ifdef _WIN32
#define COBJMACROS
#include <windows.h>
#include <shobjidl.h>
#undef DrawText /* windows.h names DrawTextA so; the renderer's re.DrawText is meant */
#endif

#define SETUP_MAX_ROWS 5

enum { BUTTON_PLAY, BUTTON_BROWSE, BUTTON_RESCAN, BUTTON_QUIT, NUM_BUTTONS };

static struct {
    wc3Data_t found[WC3DATA_MAX_FOUND];
    uint32_t count;
    int row;              /* selected install (-1: none) */
    int focus;            /* 0..rows-1: an install row, rows+n: button n */
    char notice[512];
    bool notice_error;
    bool active;          /* the chooser has the window */
    bool can_back;        /* the launcher has an install to go back to: Back instead of Quit */
    setupState_t done;    /* SETUP_CHOSEN or SETUP_QUIT once the player decided */
    wc3Data_t chosen;
    rect_t row_rects[SETUP_MAX_ROWS], button_rects[NUM_BUTTONS];
    int hover;
} setup;

launcherLook_t look;

/* ------------------------------------------------------------------------------------------------ look */
/* The launcher wears Warcraft III's own glue-screen art whenever an install can lend it: the animated main-menu scene
 * behind, the Battle.net dialog box, the list-box frame, the glue buttons and their highlights, and Friz Quadrata,
 * all read from the player's MPQs (mounted for the launcher only, then closed again). With nothing found there is no
 * art to borrow, so the same layout is drawn in plain dark-and-yellow shapes with the bundled Noto Sans. Sizes are FDF
 * units (screen height 0.6), as in the game's own menus. */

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
    bool wc3;                          /* the art below came from an install */
    bool tft;                          /* that install has The Frozen Throne */
    handle_t archives[3];              /* War3.mpq, War3x.mpq, War3Patch.mpq mounted for the launcher */
    texture_t *background[NUM_PANELS], *edge[NUM_PANELS];
    texture_t *focus, *hover;          /* StandardButtonFocusHighlightTemplate, ...MouseOverHighlightTemplate */
    model_t *menu;                     /* the main menu's 3D scene (GlueSpriteLayerBackground) */
    uint32_t menu_time;
    char expansion[8];                 /* fs_expansion before the launcher: The Frozen Throne art needs it on */
} skin;

/* StandardTemplates.fdf text colours */
color32_t const SETUP_YELLOW = { 252, 211, 18, 255 }, SETUP_WHITE = { 255, 255, 255, 255 };
color32_t const SETUP_GREY = { 178, 178, 178, 255 }, SETUP_OFF = { 128, 128, 128, 255 };
color32_t const SETUP_RED = { 255, 84, 64, 255 };
static color32_t const SETUP_SHADOW = { 0, 0, 0, 230 };

#ifndef _WIN32
static bool CL_BrowseDraw(float W);
static void CL_BrowseOpen(cstring_t dir);
#endif

/* Layout is in FDF units over the whole window (height 0.6, width look.wf). Shapes are drawn in that scene, as the
 * game's menus are, so the glue borders tile exactly as in-game. Text switches to a scene of one unit per 2000 window
 * pixels, where glyphs bake at their on-screen size and stay sharp from 720p to 4K. */
void CL_SceneFDF(void) { re.SetUIScene(&(rect_t){ 0, 0, look.wf, 0.6f }); }
static void CL_SceneText(void) { re.SetUIScene(&(rect_t){ 0, 0, look.wf * look.k, 0.6f * look.k }); }
static float CL_FX(float fdf) { return look.ox + fdf; } /* x on the centred 0.8 x 0.6 canvas */

/* The menu art of an install: its archives are opened for the launcher only. The first install that lends it keeps
 * it until the launcher ends; source is the install in use, or the best one found. */
void CL_SkinLoad(wc3Data_t const *source) {
    static cstring_t const names[3] = { "War3.mpq", "War3x.mpq", "War3Patch.mpq" };

    if (skin.wc3 || !source || !source->roc) return;
    for (int i = 0; i < 3; i++) {
        PATHSTR path;
        if ((i == 1 && !source->tft) || (i == 2 && !source->old_patch)) continue;
        if (FS_IsArchiveMounted(names[i])) continue; /* already the game's; not ours to close */
        if (WC3Data_ArchivePath(source->path, names[i], path, sizeof(path))) skin.archives[i] = FS_AddArchive(path);
    }
    if (!skin.archives[0] && !FS_IsArchiveMounted("War3.mpq")) return;
    /* The file system hides War3x.mpq content unless The Frozen Throne is the active edition. */
    snprintf(skin.expansion, sizeof(skin.expansion), "%s", Cvar_String("fs_expansion", "0"));
    skin.tft = source->tft;
    if (source->tft) Cvar_Set("fs_expansion", "1");
    for (int p = 0; p < NUM_PANELS; p++) {
        skin.background[p] = re.LoadTexture(setup_panel_art[p].background);
        skin.edge[p] = re.LoadTexture(setup_panel_art[p].edge);
    }
    skin.focus = re.LoadTexture("UI\\Widgets\\Glues\\GlueScreen-Button-KeyboardHighlight.blp");
    skin.hover = re.LoadTexture("UI\\Widgets\\BattleNet\\bnet-button01-highlight-mouse.blp");
    skin.wc3 = true;
    CL_SkinEdition(source->tft);
    look.font_height = 0; /* reload the fonts as Friz Quadrata */
}

/* The edition's own main-menu scene behind the launcher, as the game shows it: MainMenu3D_exp for The Frozen Throne,
 * MainMenu3D for Reign of Chaos. fs_expansion follows, since War3x.mpq hides the Reign of Chaos scene's files. */
void CL_SkinEdition(bool tft) {
    if (!skin.wc3) return;
    tft = tft && skin.tft;
    Cvar_Set("fs_expansion", tft ? "1" : "0");
    skin.menu = re.LoadModel(tft ? "UI\\Glues\\MainMenu\\MainMenu3D_exp\\MainMenu3D_exp.mdx"
                                 : "UI\\Glues\\MainMenu\\MainMenu3D\\MainMenu3D.mdx");
    skin.menu_time = 0;
}

void CL_SkinUnload(void) {
    for (int i = 0; i < 3; i++) FS_RemoveArchive(skin.archives[i]);
    if (skin.wc3) Cvar_Set("fs_expansion", skin.expansion);
    memset(&skin, 0, sizeof(skin));
}

static font_t *CL_SetupFont(cstring_t noto, float fdf_size, uint32_t window_height) {
    /* A font size is half its height in window pixels (glyphs bake at 2 px per font unit). */
    uint32_t const size = (uint32_t)MAX(8.0f, fdf_size / 0.6f * window_height / 2);
    return re.LoadFont(skin.wc3 ? "Fonts\\FRIZQT__.TTF" : noto, size);
}

/* The window's measures for this frame, and fonts made for its height; false while it has no size. */
bool CL_SetupLayout(size2_t window) {
    uint32_t const h = (uint32_t)window.height;
    if (window.width <= 0 || window.height <= 0) return false;
    look.px = 0.6f / window.height;          /* FDF units per window pixel, for the mouse */
    look.k = window.height / 2000.0f / 0.6f; /* text scene units per FDF unit */
    look.wf = 0.6f * window.width / window.height;
    look.ox = (look.wf - 0.8f) / 2;
    if (look.font_height != h || !look.body) {
        look.font_height = h;
        look.big = CL_SetupFont("fonts/NotoSans-Bold.ttf", 0.028f, h);
        look.title = CL_SetupFont("fonts/NotoSans-Bold.ttf", 0.019f, h);
        look.heading = CL_SetupFont("fonts/NotoSans-Bold.ttf", 0.0135f, h);
        look.body = CL_SetupFont("fonts/NotoSans-Regular.ttf", 0.0125f, h);
        look.small = CL_SetupFont("fonts/NotoSans-Regular.ttf", 0.0108f, h);
    }
    CL_SceneFDF();
    return true;
}

static drawText_t CL_SetupDrawText(setupText_t const *t) {
    float const k = look.k;
    return (drawText_t){ .font = t->font, .text = t->text, .rect = { t->x * k, t->y * k, t->w * k, 1.0f },
                         .color = t->color, .textWidth = t->w * k, .halign = t->align, .valign = FONT_JUSTIFYTOP,
                         .flags = t->wrap ? DRAW_WORD_WRAP : 0 };
}

/* Text with the glue screens' drop shadow; returns its height. */
float CL_SetupText(setupText_t const *t) {
    float const k = look.k;
    drawText_t draw = CL_SetupDrawText(t);
    vec2_t size;
    if (!t->font || !t->text) return 0;
    CL_SceneText();
    size = re.GetTextSize(&draw);
    draw.rect = (rect_t){ (t->x + 0.001f) * k, (t->y + 0.001f) * k, t->w * k, size.y };
    draw.color = SETUP_SHADOW;
    re.DrawText(&draw);
    draw.rect.x = t->x * k;
    draw.rect.y = t->y * k;
    draw.color = t->color;
    re.DrawText(&draw);
    CL_SceneFDF();
    return size.y / k;
}

/* The height a wrapped paragraph would take, without drawing it: the news list stops before the panel's end. */
float CL_SetupMeasure(font_t const *font, cstring_t text, float w) {
    drawText_t const draw = CL_SetupDrawText(&(setupText_t){ font, text, 0, 0, w, SETUP_WHITE, FONT_JUSTIFYLEFT, true });
    float height;
    if (!font || !text) return 0;
    CL_SceneText();
    height = re.GetTextSize(&draw).y / look.k;
    CL_SceneFDF();
    return height;
}

/* Shorten a path from the middle ("/home/me/.../Warcraft III") until it fits `w`; the ends say the most. */
cstring_t CL_SetupFit(font_t const *font, cstring_t text, float w, string_t out, size_t out_size) {
    size_t length = strlen(text), cut = 0;
    if (!font || length >= out_size) return text;
    for (;;) {
        drawText_t measure = { .font = font, .text = out, .textWidth = 1e6f, .rect = { 0, 0, 1e6f, 1 } };
        size_t const keep = length - cut, head = keep / 2, tail = keep - head;
        if (cut) snprintf(out, out_size, "%.*s...%s", (int)head, text, text + length - tail);
        else snprintf(out, out_size, "%s", text);
        if (re.GetTextSize(&measure).x <= w * look.k || keep < 8) return out;
        cut += 2;
    }
}

void CL_SetupFill(float x, float y, float w, float h, color32_t color) {
    re.DrawFill(&(rect_t){ x, y, w, h }, color);
}

static void CL_SetupFrame(rect_t const *r, float t, color32_t color) {
    CL_SetupFill(r->x, r->y, r->w, t, color);
    CL_SetupFill(r->x, r->y + r->h - t, r->w, t, color);
    CL_SetupFill(r->x, r->y, t, r->h, color);
    CL_SetupFill(r->x + r->w - t, r->y, t, r->h, color);
}

/* One of the glue panels: the game's own 9-slice backdrop, or a dark-and-yellow stand-in without art. */
void CL_SetupPanel(rect_t const *r, int panel) {
    float const px = look.px;
    if (skin.wc3) {
        float const inset = setup_panel_art[panel].inset;
        re.DrawBackdrop(&(drawBackdrop_t){ .screen = *r, .bg = { skin.background[panel], SETUP_WHITE },
                                           .edge = { skin.edge[panel], SETUP_WHITE },
                                           .backgroundSize = setup_panel_art[panel].tile,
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
        bool const off = panel == PANEL_BUTTON_OFF, down = panel == PANEL_BUTTON_DOWN;
        CL_SetupFill(r->x, r->y, r->w, r->h * 0.5f, off ? (color32_t){ 34, 34, 34, 255 } : (color32_t){ 52, 38, 22, 255 });
        CL_SetupFill(r->x, r->y + r->h * 0.5f, r->w, r->h * 0.5f,
                     off ? (color32_t){ 24, 24, 24, 255 } : (color32_t){ 30, 22, 12, 255 });
        CL_SetupFrame(r, 2 * px, off ? (color32_t){ 80, 80, 80, 255 } : down ? SETUP_YELLOW : (color32_t){ 172, 134, 58, 255 });
        break;
    }
    }
}

/* Keyboard/controller focus (the glue screens' keyboard highlight) and mouse-over glow, drawn additively. */
void CL_SetupHighlight(rect_t const *r, bool focus) {
    texture_t const *texture = focus ? skin.focus : skin.hover;
    if (skin.wc3 && texture) {
        re.DrawImageEx(&(drawImage_t){ .texture = texture, .shader = SHADER_UI, .alphamode = BLEND_MODE_ADD,
                                       .screen = *r, .uv = { 0, 0, 1, 1 }, .color = SETUP_WHITE });
        return;
    }
    CL_SetupFill(r->x, r->y, r->w, r->h, focus ? (color32_t){ 255, 200, 60, 46 } : (color32_t){ 255, 255, 255, 22 });
    if (focus) CL_SetupFrame(r, look.px, SETUP_YELLOW);
}

/* A glue button in one of its states (SB_*). The chosen edition is the pushed button, framed in yellow. */
void CL_SetupButton(rect_t const *r, cstring_t label, uint32_t state) {
    bool const on = state & SB_ON, lit = state & (SB_FOCUS | SB_HOVER | SB_DOWN);
    font_t const *font = state & SB_BIG ? look.big : look.heading;
    float const fh = state & SB_BIG ? 0.028f : 0.0135f;
    CL_SetupPanel(r, !on ? PANEL_BUTTON_OFF : state & SB_DOWN ? PANEL_BUTTON_DOWN : PANEL_BUTTON);
    if (on && state & SB_DOWN) CL_SetupFrame(r, look.px * 2, SETUP_YELLOW);
    if (on && state & SB_HOVER) CL_SetupHighlight(r, false);
    if (state & SB_FOCUS) CL_SetupHighlight(r, true); /* even when disabled, so the controller never loses its place */
    CL_SetupText(&(setupText_t){ font, label, r->x, r->y + (r->h - fh) / 2 - 0.001f, r->w,
                                 !on ? SETUP_OFF : lit ? SETUP_WHITE : SETUP_YELLOW, FONT_JUSTIFYCENTER });
}

/* The main menu's animated 3D scene behind everything, as menu_glue_scene.c draws it; black without art. */
void CL_SetupBackground(float W, float H) {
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
}

bool CL_SetupInside(rect_t const *r, float x, float y) {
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
    rect_t const dialog = { CL_FX(0.07f), 0.03f, 0.66f, 0.515f };
    CL_SetupPanel(&dialog, PANEL_DIALOG);
    *y = dialog.y + 0.042f;
    *y += CL_SetupText(&(setupText_t){ look.title, title, dialog.x, *y, dialog.w, SETUP_YELLOW, FONT_JUSTIFYCENTER });
    *y += 0.008f;
    *y += CL_SetupText(&(setupText_t){ look.small, subtitle, dialog.x + 0.04f, *y, dialog.w - 0.08f, subtitle_color,
                                       FONT_JUSTIFYCENTER });
    *y += 0.012f;
    return dialog;
}

void CL_SetupFooter(float W, cstring_t controller, cstring_t keyboard) {
    CL_SetupText(&(setupText_t){ look.small, look.have_controller ? controller : keyboard, 0, 0.558f, W, SETUP_GREY,
                                 FONT_JUSTIFYCENTER });
}

/* The found installs, one row each: what it is, where, and whether it plays. */
static void CL_SetupDrawRows(rect_t const *box) {
    float const row_h = 0.05f;
    char line[256];
    for (int i = 0; i < CL_SetupRows(); i++) {
        wc3Data_t const *data = &setup.found[i];
        rect_t const rect = { box->x + 0.008f, box->y + 0.01f + i * row_h, box->w - 0.016f, row_h - 0.004f };
        bool const bad = !data->roc, warn = data->roc && data->problem[0];
        setup.row_rects[i] = rect;
        if (setup.row == i) CL_SetupFill(rect.x, rect.y, rect.w, rect.h, (color32_t){ 252, 211, 18, 26 });
        if (setup.hover == i) CL_SetupHighlight(&rect, false);
        if (setup.focus == i) CL_SetupHighlight(&rect, true);
        WC3Data_Describe(data, line, sizeof(line));
        CL_SetupText(&(setupText_t){ look.body, line, rect.x + 0.012f, rect.y + 0.007f, rect.w - 0.15f,
                                     bad ? SETUP_OFF : setup.row == i ? SETUP_YELLOW : SETUP_WHITE, FONT_JUSTIFYLEFT });
        CL_SetupText(&(setupText_t){ look.small, CL_SetupFit(look.small, data->path, rect.w - 0.024f, line,
                                                              sizeof(line)),
                                     rect.x + 0.012f, rect.y + 0.027f, rect.w - 0.024f, SETUP_GREY, FONT_JUSTIFYLEFT });
        /* Where it was found; yellow "check": it plays, but something is missing; red: it cannot play. */
        CL_SetupText(&(setupText_t){ look.small, bad ? "cannot play" : warn ? "check" : data->where, rect.x,
                                     rect.y + 0.008f, rect.w - 0.012f, bad ? SETUP_RED : warn ? SETUP_YELLOW : SETUP_GREY,
                                     FONT_JUSTIFYRIGHT });
    }
    if (setup.count > SETUP_MAX_ROWS) {
        snprintf(line, sizeof(line), "and %u more", (unsigned)(setup.count - SETUP_MAX_ROWS));
        CL_SetupText(&(setupText_t){ look.small, line, box->x, box->y + box->h - 0.022f, box->w - 0.012f, SETUP_GREY,
                                     FONT_JUSTIFYRIGHT });
    }
}

/* Nothing found: which folder is needed and where Battle.net, CD and Steam Deck players find it. */
static void CL_SetupDrawEmpty(rect_t const *box) {
    static cstring_t const steps[][2] = {
        { "Battle.net", "Install Warcraft III and choose the classic version. Its folder is usually "
                        "\"Warcraft III (Legacy)\"." },
        { "CD", "Install from the discs, or copy an installed Warcraft III folder to this computer." },
        { "Steam Deck", "Put that folder on the SD card or in Games in your home folder, then choose Search Again." },
    };
    float ty = box->y + 0.016f, tx = box->x + 0.016f, tw = box->w - 0.032f, label_w = 0.1f;
    ty += CL_SetupText(&(setupText_t){ look.body, "This game needs the folder that contains War3.mpq. War3x.mpq in it "
                                       "adds The Frozen Throne.", tx, ty, tw, SETUP_WHITE, FONT_JUSTIFYLEFT, true });
    ty += 0.014f;
    for (size_t i = 0; i < sizeof(steps) / sizeof(*steps); i++) {
        CL_SetupText(&(setupText_t){ look.heading, steps[i][0], tx, ty, label_w, SETUP_YELLOW, FONT_JUSTIFYLEFT });
        ty += CL_SetupText(&(setupText_t){ look.body, steps[i][1], tx + label_w, ty, tw - label_w, SETUP_WHITE,
                                           FONT_JUSTIFYLEFT, true });
        ty += 0.01f;
    }
}

/* The chooser on top of the launcher page, or its folder browser; false when it is closed. */
bool CL_SetupDrawPage(float W) {
    static cstring_t const labels[NUM_BUTTONS] = { "Select", "Choose Folder...", "Search Again", "Quit" };
    float const pad = 0.035f, bh = 0.031f, gap = 0.008f;
    float y, by, bw;
    rect_t dialog, box;

    if (!setup.active) return false;
#ifndef _WIN32
    if (CL_BrowseDraw(W)) return true;
#endif
    dialog = CL_SetupDialog(setup.count ? "Select Warcraft III" : "Warcraft III Not Found",
                            "Open Work Work plays your own copy of Warcraft III.", SETUP_GREY, &y);
    by = dialog.y + dialog.h - pad - bh;
    box = (rect_t){ dialog.x + pad, y, dialog.w - 2 * pad, by - 0.05f - y };
    CL_SetupPanel(&box, PANEL_BOX);
    if (setup.count) CL_SetupDrawRows(&box);
    else CL_SetupDrawEmpty(&box);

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
            color = data->roc ? SETUP_YELLOW : SETUP_RED;
        }
        if (text)
            CL_SetupText(&(setupText_t){ look.small, text, box.x, box.y + box.h + 0.008f, box.w, color,
                                         FONT_JUSTIFYLEFT, true });
    }
    bw = (box.w - gap * (NUM_BUTTONS - 1)) / NUM_BUTTONS;
    for (int b = 0; b < NUM_BUTTONS; b++) {
        rect_t const rect = { box.x + b * (bw + gap), by, bw, bh };
        setup.button_rects[b] = rect;
        CL_SetupButton(&rect, b == BUTTON_QUIT && setup.can_back ? "Back" : labels[b],
                       (b != BUTTON_PLAY || CL_SetupCanPlay() ? SB_ON : 0) |
                       (setup.focus == CL_SetupRows() + b ? SB_FOCUS : 0) |
                       (setup.hover == CL_SetupRows() + b ? SB_HOVER : 0));
    }
    CL_SetupFooter(W, setup.can_back ? "(A) Select     (X) Choose Folder     (Y) Search Again     (B) Back"
                                     : "(A) Select     (X) Choose Folder     (Y) Search Again     (B) Quit",
                   "Enter  Select     Arrows  Move     Drop a folder on this window to use it");
    return true;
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
    CL_SkinLoad(setup.row >= 0 ? &setup.found[0] : NULL); /* the best install lends its art */
}

/* Open the chooser: a fresh search, and problem (the remembered folder moved) under the list. */
void CL_SetupOpen(cstring_t problem, bool can_back) {
    memset(&setup, 0, sizeof(setup));
    setup.active = true, setup.can_back = can_back, setup.hover = -1;
    CL_SetupScan();
    if (problem && *problem) CL_SetupNotice(true, "%s", problem);
    fprintf(stderr, "CL_SetupOpen: %u Warcraft III folder(s) found\n", (unsigned)setup.count);
}

/* The launcher closing over an open chooser (the window closed): it is not left open for a later launcher. */
void CL_SetupClose(void) { setup.active = false, setup.done = SETUP_CLOSED; }

/* The chooser's decision, once: SETUP_CHOSEN fills chosen and closes it. */
setupState_t CL_SetupState(wc3Data_t *chosen) {
    setupState_t const done = setup.done;
    if (done == SETUP_CHOSEN) *chosen = setup.chosen;
    if (done != SETUP_CLOSED) setup.active = false, setup.done = SETUP_CLOSED;
    return done != SETUP_CLOSED ? done : setup.active ? SETUP_OPEN : SETUP_CLOSED;
}

/* What a folder the player chose (picker, browser, drop) holds: its install, or false with what is wrong with it. */
bool CL_SetupProbeFolder(cstring_t path, wc3Data_t *out, string_t notice, size_t size) {
    PATHSTR dir;
    struct stat st;

    snprintf(dir, sizeof(dir), "%s", path);
    /* A dropped War3.mpq (or any file in the folder) stands for its folder. A folder stands only for itself: before,
     * any path fell back to its parent, so Maps dropped from inside an install was taken as the install. */
    if (!WC3Data_Probe(dir, out) && !out->reforged && !stat(dir, &st) && !S_ISDIR(st.st_mode)) {
        string_t slash = strrchr(dir, '/');
#ifdef _WIN32
        string_t back = strrchr(dir, '\\');
        if (!slash || (back && back > slash)) slash = back;
#endif
        if (slash) {
            *slash = '\0';
            WC3Data_Probe(dir, out);
        }
    }
    if (out->roc) return true;
    if (out->reforged)
        snprintf(notice, size, "That is Warcraft III: Reforged. Open Work Work needs the classic files: in Battle.net, "
                               "install the classic (Legacy) version, then choose the folder with War3.mpq.");
    else
        snprintf(notice, size, "There is no War3.mpq in %s. Choose the folder that contains War3.mpq, usually "
                               "\"Warcraft III\" or \"Warcraft III (Legacy)\".", path);
    return false;
}

/* A folder chosen in the chooser: take it, or explain exactly what is wrong with it. */
void CL_SetupUseFolder(cstring_t path) {
    wc3Data_t data;
    if (CL_SetupProbeFolder(path, &data, setup.notice, sizeof(setup.notice))) {
        setup.chosen = data;
        setup.done = SETUP_CHOSEN;
        return;
    }
    setup.notice_error = true;
}

/* B, Escape and the last button: back to the launcher page, or Quit when there is no install to go back to. */
static void CL_SetupBack(void) {
    if (setup.can_back) setup.active = false;
    else setup.done = SETUP_QUIT;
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

bool CL_SetupGameMode(void) { return false; }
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

/* Game Mode (gamescope) gets the game's own browser: a system dialog there is unusable without a keyboard. It also
 * keeps the launcher's Editor button hidden: the editor wants the mouse and keyboard of Desktop Mode. */
bool CL_SetupGameMode(void) {
    cstring_t desktop = getenv("XDG_CURRENT_DESKTOP");
    return (desktop && strstr(desktop, "gamescope")) || getenv("SteamGamepadUI") || getenv("GAMESCOPE_WAYLAND_DISPLAY");
}
#endif


/* ------------------------------------------------------------------------------------------------ folder browser */
/* A folder browser drawn by the game itself: Steam Deck Game Mode has no usable system picker, and some desktops
 * have none. Controller first, no typing: A opens a folder, B goes up, Y uses the folder shown, X closes. */

#ifndef _WIN32
#include <dirent.h>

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
    dialog = CL_SetupDialog("Choose Warcraft III Folder", CL_SetupFit(look.small, browse.dir, 0.58f, shown, sizeof(shown)),
                            browse.here_ok ? SETUP_YELLOW : SETUP_GREY, &y);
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
        CL_SetupText(&(setupText_t){ look.body, item == 0 ? "..  (up one folder)" : browse.names[item - 1],
                                     rect.x + 0.012f, rect.y + 0.006f, rect.w - 0.16f,
                                     war3 ? SETUP_YELLOW : SETUP_WHITE, FONT_JUSTIFYLEFT });
        if (war3 || reforged)
            CL_SetupText(&(setupText_t){ look.small, war3 ? "Warcraft III" : "Reforged: cannot play", rect.x,
                                         rect.y + 0.007f, rect.w - 0.012f, war3 ? SETUP_YELLOW : SETUP_RED,
                                         FONT_JUSTIFYRIGHT });
    }
    CL_SetupText(&(setupText_t){ look.small, browse.here_ok ? "Warcraft III is in this folder: choose Use This Folder "
                                                              "to play it."
                                                            : "Open the folder that contains War3.mpq. Folders that "
                                                              "have it are marked Warcraft III.",
                                 box.x, box.y + box.h + 0.009f, box.w, browse.here_ok ? SETUP_YELLOW : SETUP_GREY,
                                 FONT_JUSTIFYLEFT });
    {
        float const gap = 0.008f, bw = (box.w - gap * (NUM_BROWSE_BUTTONS - 1)) / NUM_BROWSE_BUTTONS;
        for (int b = 0; b < NUM_BROWSE_BUTTONS; b++) {
            rect_t const rect = { box.x + b * (bw + gap), by, bw, bh };
            browse.buttons[b] = rect;
            CL_SetupButton(&rect, browse_labels[b], (b != BROWSE_USE || browse.here_ok ? SB_ON : 0) |
                                                    (browse.focus == buttons + b ? SB_FOCUS : 0));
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
        float const x = event->button.x * look.px, y = event->button.y * look.px;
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
#endif

static void CL_SetupActivate(int target) {
    int const rows = CL_SetupRows();
    PATHSTR picked;

    if (target >= 0 && target < rows) {
        setup.row = target;
        CL_SetupUseFolder(setup.found[target].path); /* explains a Reforged folder */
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
        CL_SetupBack();
        break;
    }
}

/* launcher_rescan: Search Again, as if pressed. */
void CL_SetupRescan(void) {
    if (setup.active) CL_SetupActivate(CL_SetupRows() + BUTTON_RESCAN);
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

/* The chooser's share of the window's events while it is open; false when it is closed. The launcher handles
 * quitting, drops and new controllers for both pages. */
bool CL_SetupEvent(SDL_Event const *event) {
    if (!setup.active) return false;
#ifndef _WIN32
    if (CL_BrowseEvent(event)) return true;
#endif
    switch (event->type) {
    case SDL_MOUSEMOTION:
        setup.hover = CL_SetupHit(event->motion.x * look.px, event->motion.y * look.px);
        break;
    case SDL_MOUSEBUTTONDOWN:
        if (event->button.button == SDL_BUTTON_LEFT) {
            int hit = CL_SetupHit(event->button.x * look.px, event->button.y * look.px);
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
        case SDLK_ESCAPE: CL_SetupBack(); break;
        default: break;
        }
        break;
    case SDL_CONTROLLERBUTTONDOWN:
        switch (event->cbutton.button) {
        case SDL_CONTROLLER_BUTTON_DPAD_UP: CL_SetupMove(0, -1); break;
        case SDL_CONTROLLER_BUTTON_DPAD_DOWN: CL_SetupMove(0, 1); break;
        case SDL_CONTROLLER_BUTTON_DPAD_LEFT: CL_SetupMove(-1, 0); break;
        case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: CL_SetupMove(1, 0); break;
        case SDL_CONTROLLER_BUTTON_A: CL_SetupActivate(setup.focus); break;
        case SDL_CONTROLLER_BUTTON_X: CL_SetupActivate(CL_SetupRows() + BUTTON_BROWSE); break;
        case SDL_CONTROLLER_BUTTON_Y: CL_SetupActivate(CL_SetupRows() + BUTTON_RESCAN); break;
        case SDL_CONTROLLER_BUTTON_B: CL_SetupBack(); break;
        default: break;
        }
        break;
    default:
        break;
    }
    return true;
}
