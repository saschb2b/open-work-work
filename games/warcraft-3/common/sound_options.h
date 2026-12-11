#ifndef SOUND_OPTIONS_H
#define SOUND_OPTIONS_H

/* The Sound rows both Options screens offer: the main menu's (menu/screens/options_sound.c) and the in-game Esc
 * dialog's (game/hud/hud_menu_sound.c). One table, so the two never offer different settings
 * (docs/gameplay-and-sound-options.md). Each cvar applies at once: the client hands the mix over every frame
 * (client/cl_sound.c). */

#include "video_options.h"

/* One volume slider: what it says and its 0..1 cvar. */
typedef struct {
    cstring_t label;
    cstring_t cvar;
} soundVolumeRow_t;

static soundVolumeRow_t const sound_volumes[] = {
    { "Master:", "s_mastervolume" }, /* short: the in-game slider column starts a fixed step from the label */
    { "Music:", "s_musicvolume" },
    { "Sound Effects:", "s_volume" },
    { "Voice:", "s_voicevolume" },
    { "Ambience:", "s_ambientvolume" },
    { "Interface:", "s_uivolume" },
};

#define SOUND_VOLUME_COUNT (sizeof(sound_volumes) / sizeof(*sound_volumes)) // rows; the volume sliders, top down

static optionsMenuItem_t const opt_dynamics[] = { /* s_dynamics: soundRange_t */
    { "Wide", 0 },
    { "Normal", 1 },
    { "Night", 2 },
};

static optionsRow_t const sound_mode_row = OPT_ROW("Audio Mode:", "s_dynamics", opt_dynamics, 0);

#endif
