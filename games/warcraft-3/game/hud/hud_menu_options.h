/* hud_menu_options.h — where the buttons of the in-game Options pages lead (hud_menu.c). */
#ifndef hud_menu_options_h
#define hud_menu_options_h

#include "hud_local.h"

/* A page button's action, the page's name after it: begins the client's edit of its settings and opens the page. */
#define MENU_OPTIONS_PAGE_COMMAND UI_WINDOW_CVAR_TX_BEGIN_COMMAND_PREFIX "wc3_menu_options_"

void UI_WireGameMenuOptions(EscMenuOptionsPanel_t *options);
void UI_GameMenuMultiplayerCommand(edict_t *ent, uint32_t argc, cstring_t argv[]); /* wc3_menu_options_multiplayer */
float UI_GameMenuPageListGrow(EscMenuOptionsPanel_t const *options); /* hud_menu_video.c: FDF units */

#endif
