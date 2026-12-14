/*
 * ed_miniwin.h - the minimap window (ed_miniwin.c, docs/editor/minimap-window.md): the map's minimap in the window's
 * lower left corner with the view's outline on it; a press or a drag on it moves the camera. ed_we.c loads its title
 * with World Editor's strings, ed_ui.c draws it each frame.
 */
#ifndef ed_miniwin_h
#define ed_miniwin_h

#include "ed_local.h"

#define ED_MINI_SIDE 192.0f // pixels; the picture's side in the window, three quarters of war3mapMap.blp's 256: the
                            // editor's own, World Editor's window is sized by hand
#define ED_MINI_MIN 96.0f   // pixels; the smallest side the picture shrinks to in a short Left Dock, half of
                            // ED_MINI_SIDE: smaller, a press on it can no longer pick a place; below it the window folds

void Ed_LoadMiniWin(stbIniCache_t const *ini);
void Ed_MiniWindow(void);
/* The picture's side: ED_MINI_SIDE where the Left Dock holds it below the Outliner's ED_OUT_MIN_ROWS rows, less down
 * to ED_MINI_MIN where it does not, 0 below that (the window folds to its title). */
float Ed_MiniSide(void);
/* The window's height: its title, the picture and the window's insets, its title alone while folded; the Left Dock
 * gives the Outliner the rest. */
float Ed_MiniHeight(void);
/* The ground the viewport's four corners look at, as picture pixels (W3_MINIMAP_SIZE across): top left, top right,
 * bottom right, bottom left, x and y each. A corner that looks over the horizon takes the view's far plane. False
 * without a map or a playable area. */
bool Ed_MiniView(float pts[8]);
/* How often the picture was built since the editor started: once a map, and once more after each edit. */
uint32_t Ed_MiniBuilds(void);

#endif
