/*
 * cl_sound.c — the player's Sound options into the mixer (docs/gameplay-and-sound-options.md#the-mix).
 *
 * Every s_* cvar is read each frame and handed over whole, so a slider applies while it moves; the mixer ramps the
 * master so a change never clicks. The output device is reopened only when s_device names another one.
 */
#include "client.h"

/* The mixer's bus volumes from their cvars; s_sound unchecked silences the effects bus as retail's checkbox did. */
static void CL_SoundMix(soundMix_t *mix) {
    bool const away = !Cvar_Integer("s_background", 1) && !SDL_GetKeyboardFocus();
    *mix = (soundMix_t){
        .master = away ? 0 : Cvar_Value("s_mastervolume", 1),
        .bus = {
            [S_BUS_EFFECTS] = Cvar_Integer("s_sound", 1) ? Cvar_Value("s_volume", 1) : 0,
            [S_BUS_VOICE] = Cvar_Value("s_voicevolume", 1),
            [S_BUS_AMBIENT] = Cvar_Value("s_ambientvolume", 1),
            [S_BUS_INTERFACE] = Cvar_Value("s_uivolume", 1),
        },
        .range = (soundRange_t)Cvar_Integer("s_dynamics", S_RANGE_WIDE),
        .mono = Cvar_Integer("s_mono", 0) != 0,
    };
}

void CL_SoundFrame(void) {
    static char device[256]; /* the device the output is open on; "" the system's default */
    cstring_t const want = Cvar_String("s_device", "");
    soundMix_t mix;
    CL_SoundMix(&mix);
    S_SetMix(&mix);
    /* Silent speech is refused rather than played at zero, so a unit's portrait does not talk without a voice. */
    S_MuteSounds(Cvar_Integer("s_responses", 1) && mix.bus[S_BUS_VOICE] > 0 ? 0 : SOUND_RESPONSE);
    if (!want || !strcmp(want, device)) return;
    snprintf(device, sizeof(device), "%s", want);
    S_SetDevice(device);
}
