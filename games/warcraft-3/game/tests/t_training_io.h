#ifndef T_TRAINING_IO_H
#define T_TRAINING_IO_H

#include "../g_local.h"

/* SP_TrainUnit refreshes the portrait and command card. The test world has no server message buffer. */
static void training_ignore_write(pfWriteType_t type, void const *data) { (void)type; (void)data; }
static void training_ignore_unicast(edict_t *client) { (void)client; }

static struct game_import training_mute_hud(void) {
    struct game_import saved = gi;
    gi.Write = training_ignore_write;
    gi.unicast = training_ignore_unicast;
    return saved;
}

#endif
