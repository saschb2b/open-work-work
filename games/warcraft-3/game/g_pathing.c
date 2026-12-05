#include "g_local.h"

#include "games/warcraft-3/common/w3_pathing.h"

/* A pathing texture as the game stores it; the decoder is shared with the map editor, which builds
 * war3map.wpm from the same files (w3_pathing.c). */
pathTex_t *LoadTGA(uint8_t const* mem, size_t size) { return W3_ReadPathTex(mem, size, gi.MemAlloc); }
