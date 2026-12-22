#ifndef OPTIONS_CONTROLS_H
#define OPTIONS_CONTROLS_H

/* The Gameplay, Sound and Multiplayer pages' checkboxes and scroll sliders both Options screens offer: the main menu's
 * (menu/screens/options_gameplay_sound.c) and the in-game Esc dialog's (game/hud/hud_menu_gameplay.c, hud_menu_sound.c,
 * hud_menu_video.c). One table, so the two set the same cvars the same way (docs/gameplay-and-sound-options.md). */

#include "common/shared.h"

#define OPTIONS_SCROLL_SLOW 200.0f // world units per second at a scroll slider's Slow end
#define OPTIONS_SCROLL_FAST 2600.0f // at its Fast end; config.cfg's 1400 sits in the middle

/* How a control maps to its cvar. */
typedef enum {
    OPT_CHECK,   /* checked is 1 */
    OPT_UNCHECK, /* checked is 0: "Disable Mouse Scroll" over cl_camera_edge_scroll */
    OPT_SPEED,   /* slider from OPTIONS_SCROLL_SLOW to OPTIONS_SCROLL_FAST */
} optionsControlKind_t;

/* One control: its cvar and the value shown while the cvar is unset. label is the GlobalStrings key or text of a row
 * whose retail frame says something else or that the in-game dialog copies; NULL where the FDF's own text stays. */
typedef struct optionsControl_s {
    cstring_t cvar;
    optionsControlKind_t kind;
    float fallback;
    cstring_t label;
} optionsControl_t;

/* The rows, as the main menu lists them. */
typedef enum {
    OPTC_MOUSE_SCROLL,
    OPTC_EDGE_SCROLL,
    OPTC_KEY_SCROLL,
    OPTC_TOOLTIPS,
    OPTC_SUBGROUP_ORDER,
    OPTC_FORMATION_TOGGLE,
    OPTC_CUSTOM_KEYS,
    OPTC_HEALTH_BARS,
    OPTC_AUTOSAVE_REPLAYS,
    OPTC_SUBTITLES,
    OPTC_RESPONSES,
    OPTC_MONO,
    OPTC_BACKGROUND,
    OPTC_ALLY_CURSORS,
    OPTC_ALLY_ORDERS,
    OPTC_ALLY_SELECTIONS,
    OPTC_SHARE_PLANS,
    OPTC_COUNT
} optionsControlId_t;

static optionsControl_t const options_controls[OPTC_COUNT] = {
    [OPTC_MOUSE_SCROLL] = { "cl_camera_mouse_scroll_speed", OPT_SPEED, 1400, NULL },
    [OPTC_EDGE_SCROLL] = { "cl_camera_edge_scroll", OPT_UNCHECK, 1, NULL },
    [OPTC_KEY_SCROLL] = { "cl_camera_scroll_speed", OPT_SPEED, 1400, NULL },
    [OPTC_TOOLTIPS] = { "cl_enhanced_tooltips", OPT_CHECK, 1, NULL }, /* off: tooltips without their detail */
    [OPTC_SUBGROUP_ORDER] = { "cl_subgroup_order", OPT_CHECK, 0, NULL }, /* Ctrl orders only the Tab subgroup */
    [OPTC_FORMATION_TOGGLE] = { "cl_formation_toggle", OPT_CHECK, 1, NULL }, /* Alt flips formation for an order */
    [OPTC_CUSTOM_KEYS] = { "cl_custom_keys", OPT_CHECK, 0, NULL }, /* read at map load: read-only in a game */
    [OPTC_HEALTH_BARS] = { "cl_entity_overlay_default", OPT_CHECK, 0, NULL },
    [OPTC_AUTOSAVE_REPLAYS] = { "sv_replay_autosave", OPT_CHECK, 0, "AUTOSAVE_REPLAY" },
    [OPTC_SUBTITLES] = { "cl_subtitles", OPT_CHECK, 1, NULL },
    [OPTC_RESPONSES] = { "s_responses", OPT_CHECK, 1, NULL },
    [OPTC_MONO] = { "s_mono", OPT_CHECK, 0, "Mono Audio" },                    /* on retail's Environmental Effects box */
    [OPTC_BACKGROUND] = { "s_background", OPT_CHECK, 1, "Sound in Background" }, /* on 3D Positional Audio's */
    /* The Multiplayer page's (common/multiplayer_options.h, docs/games/warcraft-3/ally-plans.md) */
    [OPTC_ALLY_CURSORS] = { "cl_ally_cursors", OPT_CHECK, 1, "Their cursors" },
    [OPTC_ALLY_ORDERS] = { "cl_ally_orders", OPT_CHECK, 1, "Their next orders and buildings" },
    [OPTC_ALLY_SELECTIONS] = { "cl_ally_selections", OPT_CHECK, 1, "What they have selected" },
    [OPTC_SHARE_PLANS] = { "cl_share_plans", OPT_CHECK, 1, "My cursor, orders and selections" },
};

#endif
