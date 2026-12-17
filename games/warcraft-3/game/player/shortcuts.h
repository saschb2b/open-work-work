#ifndef PLAYER_SHORTCUTS_H
#define PLAYER_SHORTCUTS_H

/* Runtime Hero and idle-worker shortcut click/cycle state (player/g_shortcuts.c,
 * docs/games/warcraft-3/unit-shortcuts.md). Cleared on map load, save load and test resets. */

#include "g_local.h"

void G_ResetUnitShortcutClicks(void);

#endif
