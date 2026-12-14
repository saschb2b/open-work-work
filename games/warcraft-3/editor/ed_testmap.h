/*
 * ed_testmap.h - Test Map's options (ed_testmap.c, docs/editor/test-map-options.md): the slots' Control and Race,
 * Game Speed, Disable Fog of War and Disable Victory/Defeat, as World Editor 1.29.2's AI Editor Test Configuration
 * sets a test game, in a pop-over under the toolbar's arrow beside Test Map. Test Map passes them to the game as +set
 * arguments (games/warcraft-3/common/w3_testmap.h); left as they come up, Test Map plays as it always did.
 */
#ifndef ed_testmap_h
#define ed_testmap_h

#include "editor/edp.h"
#include "common/stb_slk.h"
#include "ed_prefs.h"

#define ED_TESTMAP_ARGS (15 + ED_PREFS_ARGS) // arguments the options add at most: their five +set switches of three
                                            // words each and the Preferences' (ed_prefs.h)

/* The options' +set arguments for the game, into out (ED_TESTMAP_ARGS room), pointing into the module's storage;
 * how many. The players' switch only once a slot was changed, the log's always. */
uint32_t Ed_TestMapArgs(cstring_t *out);
/* World Editor's strings of the pop-over (ed_we.c, with the rest). */
void Ed_LoadTestMap(stbIniCache_t const *strings);
/* The arrow beside Test Map in the toolbar's static row (one slot): opens and closes the pop-over. */
void Ed_TestMapButton(bool can);
/* The pop-over, under the arrow, while open: each frame after the toolbar. */
void Ed_TestMapFrame(void);
/* Whether the pop-over is open; Escape and a press outside it close it, which they then take (ed_escape.c). */
bool Ed_TestMapShown(void);
void Ed_TestMapClose(void);
/* Opens it: the arrow's click and the Command Palette's Test Map Options (ed_workspace.c). */
void Ed_TestMapOpen(void);

#endif
