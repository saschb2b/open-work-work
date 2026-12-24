/* camera_prefs.c: the camera distance of a player's Options, which its client tells before begin and on each change.
 * Every machine keeps its own (core/machine.h): the second one of a co-op player set the host's as well, and never
 * started at its own, because the first to begin had used up the one start of their player (#3303). */
#include "player/camera_prefs.h"
#include "core/machine.h"
#include "common/ui_constants.h"

void G_SetCameraPreference(gameClient_t const *client, inputCmd_t const *cmd) {
    float const distance = cmd->camera_preference.default_distance, most = cmd->camera_preference.maximum_distance;
    if (!isfinite(distance) || distance < 0.0f || !isfinite(most) || most < 0.0f) return;
    clientCameraPreference_t *preference = &level.camera_preferences[G_ClientMachine(client)];
    preference->default_distance = distance, preference->maximum_distance = most;
    preference->valid = true;
}

/* A machine left. The player's own camera stays where it was for the one that comes back; a co-op guest's begins again
 * as a copy of the host's, so it starts at its own distance once more. */
void G_ForgetCameraPreference(uint32_t machine) {
    clientCameraPreference_t *preference = &level.camera_preferences[machine];
    if (machine < MAX_PLAYERS) preference->valid = false;
    else *preference = (clientCameraPreference_t){ 0 };
}

/* Resolve the gameplay/reset distance from this machine's preference and the active map's W3I force-zoom policy. */
float G_MachineCameraDistance(uint32_t machine) {
    clientCameraPreference_t const *preference = &level.camera_preferences[machine];
    gameCameraZoomPolicy_t policy;
    float const distance = preference->valid ? preference->default_distance : WC3_CAMERA_DEFAULT_DISTANCE;
    float const most = preference->valid ? preference->maximum_distance : WC3_CAMERA_MAX_DISTANCE;
    return CL_GameCameraZoomPolicy(&policy, distance, most) ? policy.default_distance : WC3_CAMERA_DEFAULT_DISTANCE;
}

float G_ClientCameraDefaultDistance(gameClient_t const *client) { return G_MachineCameraDistance(G_ClientMachine(client)); }

/* What the client's zoomdefault asks for, by the same way, for a key the game decides about (F5, G_HeroKeyZooms). */
void G_ResetCameraZoom(edict_t *ent) {
    globals.ClientInput(ent, &(inputCmd_t){ .action = BZ_INPUT_VIEW,
        .view = { ent->client->camera.state.viewangles, G_ClientCameraDefaultDistance(ent->client) } });
}

/* main() ran while the map loaded, before this: a distance it gave the camera stays, as in 1.29.2, where the player's
 * default used to replace it, and a timed change it began keeps running, where this used to end it (#3006). */
void G_ApplyClientCameraPreference(gameClient_t *client) {
    clientCameraPreference_t *preference = &level.camera_preferences[G_ClientMachine(client)];
    if (preference->initialized) return;
    preference->initialized = true;
    if (!preference->valid || level.camera_preferences[client->ps.number].scripted) return;
    float const distance = G_ClientCameraDefaultDistance(client);
    client->camera.state.target_distance = client->camera.old_state.target_distance = distance;
    client->ps.distance = distance;
}

/* Whether the camera's distance is the script's own, which the player's default must not replace when their client
 * begins after main() (#3006). A script speaks to the player, so every machine takes its distance, and after a reset
 * each machine its own. */
void G_CameraDistanceScripted(gameClient_t const *client, bool scripted) {
    level.camera_preferences[client->ps.number].scripted = scripted;
    G_SpreadCameraDistance(client, scripted);
}
