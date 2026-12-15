#include "g_local.h"
#include "audio/sound_handle.h"
#include "jass/jass.h"

enum { WC3_VOLUME_GROUP_UI = 4, WC3_VOLUME_GROUP_MUSIC = 5 };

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

void G_VolumeGroupWriteUI(gameClient_t *client) {
    edict_t *recipient = G_AudioRecipientEntity(client);
    if (!recipient) return;

    gi.Write(PF_BYTE, &(int32_t){ svc_sound_bus_gain });
    gi.Write(PF_BYTE, &(int32_t){ S_BUS_INTERFACE });
    gi.Write(PF_BYTE, &(int32_t){ UINT8_MAX - client->volume_groups.ui_loss });
    gi.unicast(recipient);
}

static void G_VolumeGroupUpdateClient(gameClient_t *client, void *context) {
    volumeGroupChange_t const *change = context;
    if (change->group == WC3_VOLUME_GROUP_MUSIC) {
        client->volume_groups.music_loss = 1.0f - change->scale;
        G_MusicSyncVolume(client);
    } else {
        float const gain = G_JassSoundGainForVolume(lroundf(127 * change->scale));
        client->volume_groups.ui_loss = UINT8_MAX - lroundf(UINT8_MAX * gain);
        G_VolumeGroupWriteUI(client);
    }
}

void G_VolumeGroupSetVolume(int32_t group, float scale) {
    if ((group != WC3_VOLUME_GROUP_MUSIC && group != WC3_VOLUME_GROUP_UI) || !isfinite(scale)) return;
    volumeGroupChange_t change = { group, MAX(0.0f, MIN(scale, 1.0f)) };
    G_AudioForRecipients(G_VolumeGroupUpdateClient, &change);
}

static void G_VolumeGroupResetClient(gameClient_t *client, void *context) {
    client->volume_groups = (wc3VolumeGroups_t){0};
    G_MusicSyncVolume(client);
    G_VolumeGroupWriteUI(client);
}

void G_VolumeGroupReset(void) {
    G_AudioForRecipients(G_VolumeGroupResetClient, NULL);
}
