#ifndef api_map_text_h
#define api_map_text_h

#include "g_local.h"
#include "jass/jass.h"

/* A text argument of a native that takes the code of a map's text for the text. 44 natives of 1.29.2 do so
 * (docs/games/warcraft-3/trigger-strings.md lists them). The others, SubString, StringHash and StoreString among them,
 * get what the script wrote (jass_checkstring). Several natives here kept the code and left it to the HUD, so a player's
 * name in a joined line, a chat command and GetLocalizedString had the code (issue #3472). */
static inline cstring_t api_checkmaptext(jass_t *j, int index) { return G_LevelString(jass_checkstring(j, index)); }

#endif
