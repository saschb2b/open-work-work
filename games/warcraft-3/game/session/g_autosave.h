#ifndef WC3_SESSION_AUTOSAVE_H
#define WC3_SESSION_AUTOSAVE_H

#include "server/game.h"

/* A solo game saves itself (session/g_autosave.c, docs/games/warcraft-3/automatic-saves.md). */

/* At the end of every frame: saves when an automatic save is due and nothing disturbs. */
void G_RunAutosave(void);

/* Whether the save being written now is the game's own. */
bool G_AutosaveRuns(void);

/* The server's word about such a save. False: a player's own save or a load, which the map and the player hear of. */
bool G_AutosaveCheckpoint(gameCheckpointPhase_t phase);

#endif
