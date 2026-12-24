#ifndef PLAYER_SHORTCUTS_H
#define PLAYER_SHORTCUTS_H

/* The Hero buttons' roster and the runtime Hero and idle-worker shortcut click/cycle state (player/g_shortcuts.c,
 * docs/games/warcraft-3/unit-shortcuts.md). The click state is cleared on map load, save load and test resets. */

#include "g_local.h"

#define WC3_HERO_BUTTONS 7 // buttons; 1.29.2's column has seven places, a later Hero waits until one is free (#3046)
#define WC3_RESERVED_HERO_BUTTONS 3 // places; kept for own Heroes before the first allied one, 1.29.2's default (#3046)

void G_ResetUnitShortcutClicks(void);
bool G_SelectShortcutUnits(edict_t *clent, edict_t *const *units, uint32_t count, bool additive);
edict_t *G_GetNextIdleWorker(gameClient_t *client, uint32_t after);
int32_t G_CompareHeroShortcutOrder(edict_t const *, edict_t const *);
/* Fills the places from the top; NULL is an empty one, as between a lone own Hero and an ally's. */
void G_HeroShortcutRoster(gameClient_t *client, edict_t *places[WC3_HERO_BUTTONS]);
bool G_HeroKeyZooms(edict_t *clent, uint32_t argc, cstring_t argv[]); /* F5 without a fifth Hero: the key is spent */
/* A Hero's number and place, saved with him: when he is made, only ordered at an altar, and given to another player. */
void G_HeroShortcutJoins(edict_t *hero);
void G_HeroShortcutWaits(edict_t *hero);
void G_HeroShortcutChangesHands(edict_t *hero);
void G_SetReservedHeroButtons(int32_t player, int32_t places); /* SetReservedLocalHeroButtons; player < 0: all */

#endif
