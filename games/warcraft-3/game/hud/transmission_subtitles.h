#ifndef WC3_TRANSMISSION_SUBTITLES_H
#define WC3_TRANSMISSION_SUBTITLES_H

#include "g_local.h"

/* Who gets the subtitle of a gameplay scene (UI_ShowTransmissionText). The Subtitles option is one machine's own: a
 * co-op guest who turned it off took the host's subtitles too (#3303). */
typedef struct {
    uint32_t hidden; /* the machines (G_ClientViewBit) whose Subtitles option is off */
    uint32_t forced; /* the players whose map overrides it for the scenes that follow (ForceCinematicSubtitles) */
} transmissionSubtitles_t;

void UI_ForceSubtitles(uint32_t player, bool force);
void UI_HideSubtitles(gameClient_t const *client, bool hide); /* "userinfo cl_subtitles <0|1>" */

#endif
