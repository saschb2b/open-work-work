#ifndef OPTIONS_CONTROLS_H
#define OPTIONS_CONTROLS_H

/* Every setting of the Options pages, once for both screens: the main menu's (menu/screens/options_controls.c) and the
 * in-game Esc dialog's (game/hud/hud_menu_options.c, hud_menu_gameplay.c). One table, so the two offer the same
 * settings, call them the same and set the same cvars the same way. common/options_pages.h says which page a setting
 * stands on; docs/design/patterns/options-pages.md has the rules and what a new one needs. */

#include "common/shared.h"

#define OPTIONS_SCROLL_SLOW 200.0f // world units per second at a scroll slider's Slow end
#define OPTIONS_SCROLL_FAST 2600.0f // at its Fast end; config.cfg's 1400 sits in the middle
#define OPTIONS_GAMMA_DARK 0.5f // r_gamma at the slider's Dark end; the renderer's lowest (R_POST_GAMMA_MIN)
#define OPTIONS_GAMMA_BRIGHT 2.2f // r_gamma at the Bright end; lifts night maps' shadows without washing out the sky

/* The control a setting has, which follows from how many states it has, and how that control maps to its cvar. */
typedef enum {
    OPT_CHECK,   /* two states, a checkbox: ticked is 1 (or its second item), and its words say what a tick gets */
    OPT_UNCHECK, /* a checkbox whose tick is 0: retail's "Disable Mouse Scroll" over cl_camera_edge_scroll */
    OPT_SPEED,   /* a slider from OPTIONS_SCROLL_SLOW to OPTIONS_SCROLL_FAST */
    OPT_GAMMA,   /* a slider from OPTIONS_GAMMA_DARK to OPTIONS_GAMMA_BRIGHT, 1 at its notch (OptionsGammaNotch) */
    OPT_VOLUME,  /* a slider from 0 to 1 */
    OPT_CHOICE,  /* three or more named choices, a pop-up */
} optionsControlKind_t;

/* One entry of a pop-up: its words (a GlobalStrings key or plain text) and the value its cvar takes. */
typedef struct {
    cstring_t text;
    int32_t value;
} optionsMenuItem_t;

/* One setting. Each cvar applies at once: the client, the mixer and the renderer read it every frame. */
typedef struct optionsControl_s {
    cstring_t cvar;
    optionsControlKind_t kind;
    float fallback;                 /* what a new player has: share/config.cfg's value, else what the cvar is registered with */
    cstring_t label;                /* a GlobalStrings key or plain text; NULL where the retail frame has its own words */
    optionsMenuItem_t const *items; /* a pop-up's, from the top; NULL where the screen lists them itself. A checkbox's two
                                     * values where they are not 0 and 1: without a tick, then with one */
    uint32_t count;
} optionsControl_t;

/* What a checkbox puts into its cvar, and whether it is ticked at a value of it: at one between its two, set at the
 * console, it follows the nearer, as the in-game dialog's does (CL_WindowApplyCvarBindings). */
static inline int32_t OptionsCheck_Value(optionsControl_t const *control, bool ticked) {
    return control->items ? control->items[ticked].value : ticked == (control->kind == OPT_CHECK);
}
static inline bool OptionsCheck_Ticked(optionsControl_t const *control, float value) {
    if (!control->items) return (value != 0) == (control->kind == OPT_CHECK);
    return value * 2 >= control->items[false].value + control->items[true].value;
}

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
static optionsMenuItem_t const opt_scale[] = {
    { "100%", 100 },
    { "90%", 90 },
    { "80%", 80 },
    { "75%", 75 },
    { "67%", 67 },
    { "50%", 50 },
};
static optionsMenuItem_t const opt_dynamics[] = { /* s_dynamics: soundRange_t */
    { "Wide", 0 },
    { "Normal", 1 },
    { "Night", 2 },
};
static optionsMenuItem_t const opt_selection[] = { /* a checkbox: the two selections that have a layout in the panel */
    { "12", 12 },
    { "24", 24 },
};
static optionsMenuItem_t const opt_bar_colors[] = { /* r_health_bar_colors: wc3HealthBars_t */
    { "By life left", 0 },
    { "By side", 1 },
    { "Blue and orange", 2 },
};
static optionsMenuItem_t const opt_chat_from[] = { /* cl_chat_from: chatFrom_t (player/chat_squelch.h) */
    { "ALL", 0 },
    { "ALLIED_ONLY", 1 },
    { "NONE", 2 },
};

/* The settings, page by page as the player meets them. */
typedef enum {
    /* Gameplay: retail's own page */
    OPTC_MOUSE_SCROLL,
    OPTC_EDGE_SCROLL,
    OPTC_KEY_SCROLL,
    OPTC_TOOLTIPS,
    OPTC_SUBGROUP_ORDER,
    OPTC_FORMATION_TOGGLE,
    OPTC_CUSTOM_KEYS,
    OPTC_HEALTH_BARS,
    OPTC_AUTOSAVE_REPLAYS,
    /* Interface */
    OPTC_GAME_TIMER,
    OPTC_MINE_WORKERS,
    OPTC_DENY_INDICATOR,
    OPTC_MODERN_HUD,
    OPTC_REFORGED_COLORS,
    OPTC_HEALTH_BAR_COLORS,
    OPTC_SELECT_24,
    OPTC_BOX_ARMY,
    OPTC_QUICK_CAST,
    OPTC_AUTOCAST_ON,
    /* Multiplayer (docs/games/warcraft-3/ally-plans.md) */
    OPTC_ALLY_CURSORS,
    OPTC_ALLY_ORDERS,
    OPTC_ALLY_SELECTIONS,
    OPTC_SHARE_PLANS,
    OPTC_CHAT_FROM, /* docs/games/warcraft-3/chat.md */
    OPTC_MUTED_PLAYERS,
    OPTC_HOST_TRANSFER, /* docs/architecture/host-migration.md */
    /* Video */
    OPTC_GAMMA, /* retail's own row, as the Gameplay page's are */
    OPTC_FPS_LIMIT,
    OPTC_FPS_DISPLAY,
    OPTC_VSYNC,
    OPTC_HDR,
    /* Image Quality */
    OPTC_PARTICLES,
    OPTC_UNIT_SHADOWS,
    OPTC_TEXTURE_FILTER,
    OPTC_SHARPENING,
    OPTC_RENDER_SCALE,
    OPTC_UPSCALING,
    OPTC_LIGHTING,
    OPTC_WATER,
    OPTC_REFORGED,
    OPTC_ANTI_ALIASING,
    /* Reforged Graphics: reforgedGroup_t, in its order */
    OPTC_REFORGED_ENVIRONMENT,
    OPTC_REFORGED_UNITS,
    OPTC_REFORGED_HEROES,
    OPTC_REFORGED_BUILDINGS,
    OPTC_REFORGED_ICONS,
    OPTC_REFORGED_EFFECTS,
    /* Sound */
    OPTC_MASTER_VOLUME,
    OPTC_MUSIC_VOLUME,
    OPTC_EFFECTS_VOLUME,
    OPTC_VOICE_VOLUME,
    OPTC_AMBIENT_VOLUME,
    OPTC_INTERFACE_VOLUME,
    OPTC_OUTPUT_DEVICE,
    OPTC_AUDIO_MODE,
    OPTC_MONO,
    OPTC_BACKGROUND,
    OPTC_SUBTITLES,
    OPTC_RESPONSES,
    OPTC_COUNT
} optionsControlId_t;

#define OPT_POPUP(CVAR, FALLBACK, LABEL, ITEMS) { CVAR, OPT_CHOICE, FALLBACK, LABEL, ITEMS, sizeof(ITEMS) / sizeof(*ITEMS) }

static optionsControl_t const options_controls[OPTC_COUNT] = {
    [OPTC_MOUSE_SCROLL] = { "cl_camera_mouse_scroll_speed", OPT_SPEED, 1400, NULL },
    [OPTC_EDGE_SCROLL] = { "cl_camera_edge_scroll", OPT_UNCHECK, 1, NULL },
    [OPTC_KEY_SCROLL] = { "cl_camera_scroll_speed", OPT_SPEED, 1400, NULL },
    [OPTC_TOOLTIPS] = { "cl_enhanced_tooltips", OPT_CHECK, 1, NULL }, /* off: tooltips without their detail */
    [OPTC_SUBGROUP_ORDER] = { "cl_subgroup_order", OPT_CHECK, 0, NULL }, /* Ctrl orders only the Tab subgroup */
    [OPTC_FORMATION_TOGGLE] = { "cl_formation_toggle", OPT_CHECK, 1, NULL }, /* Alt flips formation for an order */
    [OPTC_CUSTOM_KEYS] = { "cl_custom_keys", OPT_CHECK, 0, NULL }, /* read at map load: read-only in a game */
    [OPTC_HEALTH_BARS] = { "cl_entity_overlay_default", OPT_CHECK, 0, NULL },
    [OPTC_AUTOSAVE_REPLAYS] = { "sv_replay_autosave", OPT_CHECK, 0, "AUTOSAVE_REPLAY" }, /* retail has it in the menu alone */

    [OPTC_GAME_TIMER] = { "cl_game_timer", OPT_CHECK, 1, "Elapsed game time" }, /* under the clock (issue #564) */
    [OPTC_MINE_WORKERS] = { "cl_mine_workers", OPT_CHECK, 1, "Worker count over gold mines" }, /* issue #565 */
    [OPTC_DENY_INDICATOR] = { "cl_deny_indicator", OPT_CHECK, 1, "\"Denied\" over denied units" }, /* issue #566 */
    [OPTC_MODERN_HUD] = { "ui_hud_mode", OPT_CHECK, 0, "Modern HUD" },
    [OPTC_REFORGED_COLORS] = { "r_player_colors", OPT_CHECK, 0, "Reforged Player Colors" }, /* wc3PlayerColors_t (issue #490) */
    [OPTC_HEALTH_BAR_COLORS] = OPT_POPUP("r_health_bar_colors", 0, "Health Bars:", opt_bar_colors), /* issue #2967 */
    [OPTC_SELECT_24] = { "cl_selection_limit", OPT_CHECK, 24, "Select up to 24 units", opt_selection, 2 }, /* off: 12 (issue #2966) */
    [OPTC_BOX_ARMY] = { "cl_box_army", OPT_CHECK, 0, "A drag box leaves workers out" }, /* issue #2965 */
    [OPTC_QUICK_CAST] = { "cl_quick_cast", OPT_CHECK, 0, "Spell hotkeys cast at the cursor" }, /* issue #569 */
    [OPTC_AUTOCAST_ON] = { "cl_autocast_on", OPT_CHECK, 0, "Auto-cast starts on" },

    [OPTC_ALLY_CURSORS] = { "cl_ally_cursors", OPT_CHECK, 1, "Their cursors" },
    [OPTC_ALLY_ORDERS] = { "cl_ally_orders", OPT_CHECK, 1, "Their next orders and buildings" },
    [OPTC_ALLY_SELECTIONS] = { "cl_ally_selections", OPT_CHECK, 1, "Their selections" },
    [OPTC_SHARE_PLANS] = { "cl_share_plans", OPT_CHECK, 1, "My cursor, orders and selections" },
    [OPTC_CHAT_FROM] = OPT_POPUP("cl_chat_from", 0, "Chat From:", opt_chat_from), /* issue #2970 */
    [OPTC_MUTED_PLAYERS] = { "cl_muted_players", OPT_CHOICE, 0, "Muted Players:" }, /* names; common/mute_list.h */
    [OPTC_HOST_TRANSFER] = { "sv_host_transfer", OPT_CHECK, 1, "Keep a LAN game going when its host leaves" }, /* issue #2936 */

    [OPTC_GAMMA] = { "r_gamma", OPT_GAMMA, 1, NULL },
    [OPTC_FPS_LIMIT] = OPT_POPUP("com_maxfps", 64, "FPS Limit:", opt_fps),
    [OPTC_FPS_DISPLAY] = OPT_POPUP("scr_showfps", 0, "FPS Display:", opt_fps_display),
    [OPTC_VSYNC] = { "r_vsync", OPT_CHECK, 0, "Vertical Sync" },
    [OPTC_HDR] = { "r_hdr", OPT_CHECK, 0, "HDR (after a restart)" },

    [OPTC_PARTICLES] = OPT_POPUP("r_particles", 2, "COLON_PARTICLES", opt_quality),
    [OPTC_UNIT_SHADOWS] = OPT_POPUP("r_unit_shadows", 1, "COLON_SHADOWS", opt_shadows),
    [OPTC_TEXTURE_FILTER] = OPT_POPUP("r_anisotropy", 1, "Texture Filter:", opt_aniso),
    [OPTC_SHARPENING] = OPT_POPUP("r_sharpen", 0, "Sharpening:", opt_sharpen),
    [OPTC_RENDER_SCALE] = OPT_POPUP("r_render_scale", 100, "Render Scale:", opt_scale),
    [OPTC_UPSCALING] = { "r_upscale", OPT_CHECK, 0, "FSR 1 Upscaling (below 100%)" }, /* of Render Scale, the row above */
    [OPTC_LIGHTING] = { "r_lighting", OPT_CHECK, 0, "Enhanced Lighting" }, /* the renderer's lightingMode_t */
    [OPTC_WATER] = { "r_water", OPT_CHECK, 0, "Enhanced Water" }, /* the renderer's waterMode_t */
    /* common/reforged_files.c: units and buildings of the player's own Reforged install */
    [OPTC_REFORGED] = { "fs_reforged", OPT_CHECK, 0, "Reforged Graphics (next map)" },
    [OPTC_ANTI_ALIASING] = { "r_fxaa", OPT_CHECK, 0, "Anti-aliasing (FXAA)" },

    [OPTC_REFORGED_ENVIRONMENT] = { "r_reforged_environment", OPT_CHECK, 1, "Environment" },
    [OPTC_REFORGED_UNITS] = { "r_reforged_units", OPT_CHECK, 1, "Units" },
    [OPTC_REFORGED_HEROES] = { "r_reforged_heroes", OPT_CHECK, 1, "Heroes" },
    [OPTC_REFORGED_BUILDINGS] = { "r_reforged_buildings", OPT_CHECK, 1, "Buildings" },
    [OPTC_REFORGED_ICONS] = { "r_reforged_icons", OPT_CHECK, 1, "Icons" }, /* and the HUD around them */
    [OPTC_REFORGED_EFFECTS] = { "r_reforged_effects", OPT_CHECK, 1, "Effects" },

    [OPTC_MASTER_VOLUME] = { "s_mastervolume", OPT_VOLUME, 1, "Master:" },
    [OPTC_MUSIC_VOLUME] = { "s_musicvolume", OPT_VOLUME, 0.18f, "Music:" }, /* client/cl_music.c registers this one */
    [OPTC_EFFECTS_VOLUME] = { "s_volume", OPT_VOLUME, 1, "Sound Effects:" },
    [OPTC_VOICE_VOLUME] = { "s_voicevolume", OPT_VOLUME, 1, "Voice:" },
    [OPTC_AMBIENT_VOLUME] = { "s_ambientvolume", OPT_VOLUME, 1, "Ambience:" },
    [OPTC_INTERFACE_VOLUME] = { "s_uivolume", OPT_VOLUME, 1, "Interface:" },
    [OPTC_OUTPUT_DEVICE] = { "s_device", OPT_CHOICE, 0, "Output Device:" }, /* a name, "" the system's default */
    [OPTC_AUDIO_MODE] = OPT_POPUP("s_dynamics", 0, "Audio Mode:", opt_dynamics),
    [OPTC_MONO] = { "s_mono", OPT_CHECK, 0, "Mono Audio" },
    [OPTC_BACKGROUND] = { "s_background", OPT_CHECK, 1, "Sound in Background" },
    [OPTC_SUBTITLES] = { "cl_subtitles", OPT_CHECK, 1, "SUBTITLES" },
    [OPTC_RESPONSES] = { "s_responses", OPT_CHECK, 1, "UNIT_SOUNDS" },
};

#endif
