/* hud_menu_options.h — where the buttons of the in-game Options pages lead (hud_menu.c). */
#ifndef hud_menu_options_h
#define hud_menu_options_h

#include "hud_local.h"

/* A page button's action, the page's name after it: begins the client's edit of its settings and opens the page. */
#define MENU_OPTIONS_PAGE_COMMAND UI_WINDOW_CVAR_TX_BEGIN_COMMAND_PREFIX "wc3_menu_options_"

void UI_WireGameMenuOptions(EscMenuOptionsPanel_t *options);

#endif
