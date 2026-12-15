#ifndef AUDIO_VOLUME_GROUPS_H
#define AUDIO_VOLUME_GROUPS_H

#include "server/game.h"

/* Zero-initialized losses give full gain to both groups. */
typedef struct {
    float music_loss;
    uint8_t ui_loss;
} wc3VolumeGroups_t;

void G_AudioForRecipients(void (*callback)(gameClient_t *client, void *context), void *context);
edict_t *G_AudioRecipientEntity(gameClient_t *client);
void G_MusicSyncVolume(gameClient_t *client);
void G_VolumeGroupWriteUI(gameClient_t *client);
void G_VolumeGroupSetVolume(int32_t group, float scale);
void G_VolumeGroupReset(void);

#endif
