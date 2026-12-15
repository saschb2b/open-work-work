#include "g_local.h"
#include "audio/sound_handle.h"
#include "jass/jass.h"

enum { WC3_VOLUME_GROUP_UI = 4, WC3_VOLUME_GROUP_MUSIC = 5, WC3_VOLUME_GROUP_AMBIENT = 6 };

typedef struct {
    int32_t group;
    float scale;
} volumeGroupChange_t;

void G_AudioForRecipients(void (*callback)(gameClient_t *client, void *context), void *context) {
    if (currentplayer) {
        gameClient_t *client = PLAYER_CLIENT(currentplayer);
        if (client) callback(client, context);
        return;
    }
    FOR_LOOP(i, game.max_clients) callback(game.clients + i, context);
}

edict_t *G_AudioRecipientEntity(gameClient_t *client) {
    if (!client || !client->connected) return NULL;
    return G_GetPlayerEntityByNumber(client->ps.number);
}

static void G_VolumeGroupWriteBus(gameClient_t *client, soundBus_t bus, uint8_t loss) {
    edict_t *recipient = G_AudioRecipientEntity(client);
    if (!recipient) return;

    gi.Write(PF_BYTE, &(int32_t){ svc_sound_bus_gain });
    gi.Write(PF_BYTE, &(int32_t){ bus });
    gi.Write(PF_BYTE, &(int32_t){ UINT8_MAX - loss });
    gi.unicast(recipient);
}

void G_VolumeGroupSyncClient(gameClient_t *client) {
    G_VolumeGroupWriteBus(client, S_BUS_INTERFACE, client->volume_groups.ui_loss);
    G_VolumeGroupWriteBus(client, S_BUS_AMBIENT, client->volume_groups.ambient_loss);
}

/* The live Sleep snore measures roughly -22, -12 and -6 dB at 0.25, 0.50 and 0.75. */
static uint8_t G_AmbientGroupLoss(float scale) {
    static uint8_t const gain[] = { 0, 21, 64, 128, UINT8_MAX };
    float const step = scale * 4;
    unsigned const lower = MIN((unsigned)step, 3u);
    return UINT8_MAX - lroundf(gain[lower] + (step - lower) * (gain[lower + 1] - gain[lower]));
}

static void G_VolumeGroupUpdateClient(gameClient_t *client, void *context) {
    volumeGroupChange_t const *change = context;
    if (change->group == WC3_VOLUME_GROUP_MUSIC) {
        client->volume_groups.music_loss = 1.0f - change->scale;
        G_MusicSyncVolume(client);
    } else if (change->group == WC3_VOLUME_GROUP_AMBIENT) {
        client->volume_groups.ambient_loss = G_AmbientGroupLoss(change->scale);
        G_VolumeGroupWriteBus(client, S_BUS_AMBIENT, client->volume_groups.ambient_loss);
    } else {
        float const gain = G_JassSoundGainForVolume(lroundf(127 * change->scale));
        client->volume_groups.ui_loss = UINT8_MAX - lroundf(UINT8_MAX * gain);
        G_VolumeGroupWriteBus(client, S_BUS_INTERFACE, client->volume_groups.ui_loss);
    }
}

void G_VolumeGroupSetVolume(int32_t group, float scale) {
    if (group < WC3_VOLUME_GROUP_UI || group > WC3_VOLUME_GROUP_AMBIENT || !isfinite(scale)) return;
    volumeGroupChange_t change = { group, MAX(0.0f, MIN(scale, 1.0f)) };
    G_AudioForRecipients(G_VolumeGroupUpdateClient, &change);
}

static void G_VolumeGroupResetClient(gameClient_t *client, void *context) {
    client->volume_groups = (wc3VolumeGroups_t){0};
    G_MusicSyncVolume(client);
    G_VolumeGroupSyncClient(client);
}

void G_VolumeGroupReset(void) {
    G_AudioForRecipients(G_VolumeGroupResetClient, NULL);
}
