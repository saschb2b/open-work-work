#ifndef VIDEO_OPTIONS_H
#define VIDEO_OPTIONS_H

/* The Video, Graphics and Gameplay popup rows both Options screens offer: the main menu's
 * (menu/screens/options_graphics.c, options_menu.c) and the in-game Esc dialog's (game/hud/hud_menu_video.c,
 * hud_menu.c). One table, so the two never offer different settings (docs/video-and-graphics-options.md). */

#include "common/stb_fdf.h"

#define OPTIONS_GAMMA_DARK 0.5f // r_gamma at the slider's Dark end; the renderer's lowest (R_POST_GAMMA_MIN)
#define OPTIONS_GAMMA_BRIGHT 2.2f // r_gamma at the Bright end; lifts night maps' shadows without washing out the sky

/* One popup entry: the text shown (a GlobalStrings key or plain text) and the value its cvar takes. */
typedef struct {
    cstring_t text;
    int32_t value;
} optionsMenuItem_t;

/* One row: what it says and the cvar it sets. Each cvar applies at once (the renderer and the main loop read it every
 * frame), as the retail popups' cvars do. */
typedef struct optionsRow_s {
    cstring_t label;
    cstring_t cvar;
    optionsMenuItem_t const *items;
    uint32_t count;
    uint32_t fallback;              /* item shown when the cvar holds none of the values */
} optionsRow_t;

static optionsMenuItem_t const opt_fps[] = {
    { "30", 30 },
    { "60", 60 },
    { "64", 64 },
    { "120", 120 },
    { "144", 144 },
    { "165", 165 },
    { "240", 240 },
    { "Unlimited", 0 },
};
static optionsMenuItem_t const opt_fps_display[] = {
    { "OFF", 0 },
    { "Simple", 1 },
    { "MEDIUM", 2 },
    { "Full", 3 },
};
static optionsMenuItem_t const opt_toggle[] = {
    { "OFF", 0 },
    { "ON", 1 },
};
static optionsMenuItem_t const opt_hdr[] = {
    { "OFF", 0 },
    { "On (restart)", 1 },
};
static optionsMenuItem_t const opt_scale[] = {
    { "100%", 100 },
    { "90%", 90 },
    { "80%", 80 },
    { "75%", 75 },
    { "67%", 67 },
    { "50%", 50 },
};
static optionsMenuItem_t const opt_upscale[] = {
    { "Bilinear", 0 },
    { "FSR 1", 1 },
};
static optionsMenuItem_t const opt_quality[] = {
    { "LOW", 0 },
    { "MEDIUM", 1 },
    { "HIGH", 2 },
};
static optionsMenuItem_t const opt_shadows[] = { /* r_unit_shadows: the renderer's shadowMode_t */
    { "OFF", 0 },
    { "Classic", 1 },
    { "Real-time", 2 },
};
static optionsMenuItem_t const opt_lighting[] = { /* r_lighting and r_water: lightingMode_t, waterMode_t */
    { "Classic", 0 },
    { "Enhanced", 1 },
};
static optionsMenuItem_t const opt_hud_layout[] = { /* ui_hud_mode */
    { "Classic", 0 },
    { "Modern", 1 },
};
static optionsMenuItem_t const opt_player_colors[] = { /* r_player_colors: wc3PlayerColors_t */
    { "Classic", 0 },
    { "Reforged", 1 },
};
static optionsMenuItem_t const opt_ally_plans[] = { /* cl_ally_plans: the game's allyPlans_t (player/ally_plans.h) */
    { "OFF", 0 },
    { "Cursors", 1 },
    { "All", 2 },
};
static optionsMenuItem_t const opt_aa[] = {
    { "OFF", 0 },
    { "FXAA", 1 },
};
static optionsMenuItem_t const opt_aniso[] = {
    { "OFF", 1 },
    { "2x", 2 },
    { "4x", 4 },
    { "8x", 8 },
    { "16x", 16 },
};
static optionsMenuItem_t const opt_sharpen[] = {
    { "OFF", 0 },
    { "LOW", 25 },
    { "MEDIUM", 50 },
    { "HIGH", 100 },
};

#define OPT_ROW(LABEL, CVAR, ITEMS, FALLBACK) { LABEL, CVAR, ITEMS, sizeof(ITEMS) / sizeof(*ITEMS), FALLBACK }

/* Video: the display settings below Gamma (and the main menu's Display row). The in-game popup column hangs from the
 * first label's right edge, so that label is no longer than retail's "Particles:" (hud_menu_video.c). */
static optionsRow_t const video_rows[] = {
    OPT_ROW("FPS Limit:", "com_maxfps", opt_fps, 2),
    OPT_ROW("Vertical Sync:", "r_vsync", opt_toggle, 0),
#ifndef __ANDROID__ /* Android's Display row is its render scale (options_menu.c) */
    OPT_ROW("Render Scale:", "r_render_scale", opt_scale, 0),
#endif
    OPT_ROW("Upscaling:", "r_upscale", opt_upscale, 0),
    OPT_ROW("FPS Display:", "scr_showfps", opt_fps_display, 0),
    OPT_ROW("HDR:", "r_hdr", opt_hdr, 0),
};
/* Graphics: the image settings. */
static optionsRow_t const graphics_rows[] = {
    OPT_ROW("Particles:", "r_particles", opt_quality, 2),
    OPT_ROW("Unit Shadows:", "r_unit_shadows", opt_shadows, 1),
    OPT_ROW("Lighting:", "r_lighting", opt_lighting, 0),
    OPT_ROW("Water:", "r_water", opt_lighting, 0), /* r_water: the renderer's waterMode_t, the same two choices */
    OPT_ROW("Anti-aliasing:", "r_fxaa", opt_aa, 0),
    OPT_ROW("Texture Filter:", "r_anisotropy", opt_aniso, 0), /* longer ran into the in-game popup column */
    OPT_ROW("Sharpening:", "r_sharpen", opt_sharpen, 0),
};

/* Interface: the client's own presentation choices, on a page of their own in both Options screens (issue #1214;
 * options_graphics.c, hud_menu_video.c). At most seven rows, one per copied Video slot; labels no longer than
 * "Deny Indicator:", since the popup column hangs from the hidden Display label's right edge. */
static optionsRow_t const gameplay_rows[] = {
    OPT_ROW("HUD Layout:", "ui_hud_mode", opt_hud_layout, 0),
    OPT_ROW("Player Colors:", "r_player_colors", opt_player_colors, 0), /* each player's own palette (issue #490) */
    OPT_ROW("Game Timer:", "cl_game_timer", opt_toggle, 0), /* the elapsed game time under the clock (issue #564) */
    OPT_ROW("Deny Indicator:", "cl_deny_indicator", opt_toggle, 0), /* "Denied" over a unit its own side killed (#566) */
    OPT_ROW("Mine Workers:", "cl_mine_workers", opt_toggle, 0), /* the worker count over a gold mine (issue #565) */
    OPT_ROW("Quick Cast:", "cl_quick_cast", opt_toggle, 0), /* a spell's hotkey casts at the cursor (issue #569) */
    OPT_ROW("Ally Plans:", "cl_ally_plans", opt_ally_plans, 0), /* what allies are about to do (ally-plans.md) */
};

#define VIDEO_ROW_COUNT (sizeof(video_rows) / sizeof(*video_rows)) // rows; the Video page's popups below Gamma
#define GRAPHICS_ROW_COUNT (sizeof(graphics_rows) / sizeof(*graphics_rows)) // rows; the Graphics page's popups
#define GAMEPLAY_ROW_COUNT (sizeof(gameplay_rows) / sizeof(*gameplay_rows)) // rows; the Gameplay page's popups

/* Where a gamma slider's "1.0" notch sits, as a share of its travel: both Options FDFs hang the notch (GammaNotch)
 * that far along the slider (GammaSlider). Half way when the frames say nothing usable. */
static inline float OptionsGammaNotch(frameDef_t const *notch, frameDef_t const *slider) {
    framePoint_t const *at = notch ? &notch->Points.x[FPP_MIN] : NULL;
    float const share = at && at->used && slider && slider->Width > 0 ? at->offset / slider->Width : 0;
    return share > 0 && share < 1 ? share : 0.5f;
}

#endif
