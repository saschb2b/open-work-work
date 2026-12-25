/* script/texttag.h - the text tags' clock, and a tag of the game's own (script/g_multiboard.c); core/g_main.c runs the
 * clock once a frame. */
#ifndef SCRIPT_TEXTTAG_H
#define SCRIPT_TEXTTAG_H

#include "g_local.h"

/* Ages every text tag by one frame and ends each that is not permanent once its age reaches its lifespan, as 1.29.2
 * does (docs/games/warcraft-3/multiboard-and-texttag.md#text-tag-lifetime). */
void G_RunTextTags(void);
/* G_SendTextTag's message to one client alone, whatever the others are shown (hud/hud_mine_workers.c). */
void G_UnicastTextTag(edict_t *ent, texttag_t const *tag, int32_t id, bool remove);
/* The font of a text over the ground by its height: a script's tag, and the texts of the game (hud/hud_resource_text.c). */
int32_t G_RisingTextFont(float height);

#endif
