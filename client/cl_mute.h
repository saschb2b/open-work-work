#ifndef CL_MUTE_H
#define CL_MUTE_H

/* client/cl_mute.c: the players muted for good, by name (docs/games/warcraft-3/chat.md#mute). */
#include "common/shared.h"

void CL_InitMute(void);
void CL_SendMutes(void);                /* who of the list plays, before begin */
bool CL_ChatMute(cstring_t text);       /* the chat line was "/mute NAME" or "/unmute NAME": nobody is sent it */
bool CL_MutedLobbyLine(cstring_t text); /* the lobby's chat line is a muted player's */

#endif
