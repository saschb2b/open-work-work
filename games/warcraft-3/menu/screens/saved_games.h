#ifndef MENU_SAVED_GAMES_H
#define MENU_SAVED_GAMES_H

/* The Load Saved Game panel (saved_games.c), which the Single Player screen (single_player.c) shows in place of its
 * main panel. Its commands are declared with the screen's own in menu_screen.h. */

#include "../menu_dialog.h"

/* Makes the panel below `menu`, its buttons as copies of `button`, or finds the one of an earlier visit there. `dialog`
 * is the screen's: DialogWar3.fdf has a single dialog frame, which every UI_DialogWar3Init takes from the last. */
void SavedGames_Create(frameDef_t *menu, frameDef_t const *button, uiDialogWar3_t *dialog);
bool SavedGames_Made(void);
void SavedGames_Show(bool show); /* reads the saves again as it shows them */
bool SavedGames_Scroll(float fdf_x, float fdf_y, int delta);
void SavedGames_Key(int key);
bool SavedGames_NameSafe(cstring_t name); /* a name the user's folders take; the profiles' names pass it too */

#endif
