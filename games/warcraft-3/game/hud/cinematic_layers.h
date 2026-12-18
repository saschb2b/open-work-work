#ifndef WC3_HUD_CINEMATIC_LAYERS_H
#define WC3_HUD_CINEMATIC_LAYERS_H

#include "../g_local.h"

/* Layers hidden by ShowInterface(false) / CLIENT_UI_CINEMATIC (1.29.2 measured, #2771): gameplay HUD chrome,
 * hover, shortcuts, command errors and multiboards hide while CinematicPanel, messages (LAYER_MESSAGE), timer
 * dialogs, leaderboards and chat input stay visible. */
#define WC3_CINEMATIC_HIDDEN_UIFLAGS \
    (~((1u << LAYER_CINEMATIC) | (1u << LAYER_MESSAGE) | (1u << WC3_LAYER_TIMERDIALOG) | \
       (1u << WC3_LAYER_LEADERBOARD) | (1u << LAYER_CLIENT_MESSAGE))) // bitmask of hidden UILAYOUTLAYERs in cinematic mode

#endif
