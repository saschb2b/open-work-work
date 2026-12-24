#ifndef PLAYER_CAMERA_PREFS_H
#define PLAYER_CAMERA_PREFS_H

/* The camera distance of a player's Options: where the camera starts and what a reset gives back, for each machine
 * (player/camera_prefs.c). */
#include "g_local.h"

void G_SetCameraPreference(gameClient_t const *client, inputCmd_t const *cmd); /* BZ_INPUT_CAMERA_PREFERENCE */
void G_ForgetCameraPreference(uint32_t machine);
float G_MachineCameraDistance(uint32_t machine);
float G_ClientCameraDefaultDistance(gameClient_t const *client);
void G_ResetCameraZoom(edict_t *ent);
void G_ApplyClientCameraPreference(gameClient_t *client);
void G_CameraDistanceScripted(gameClient_t const *client, bool scripted);

#endif
