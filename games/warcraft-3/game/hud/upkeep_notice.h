#ifndef WC3_UPKEEP_NOTICE_H
#define WC3_UPKEEP_NOTICE_H

#include "g_local.h"

cstring_t UI_UpkeepLabel(uint32_t tier);
void UI_ResetUpkeepNotices(void);
void UI_QueueUpkeepNotice(uint32_t player);
void UI_UpdateUpkeepNotice(edict_t *ent);
void UI_WriteUpkeepNotice(gameClient_t const *client);
/* Where the notice this player has on screen ends, in FDF units down from the top, 0 without one: the game timer starts
 * there meanwhile (hud_game_timer.c). */
float UI_UpkeepNoticeBottom(gameClient_t const *client);
int32_t UI_UpkeepNoticeFont(void); /* by its number, which core/map_media.c takes before the game begins */

#endif
