/*
 * t_launch_misc.c - what a launched map's war3mapMisc.txt and war3mapSkin.txt gave the game, for
 * games/warcraft-3/tests/test_map_launch.c's launch of Maps/Launch-misc.w3m (docs/editor/gameplay-constants.md): the
 * map editor's Gameplay Constants and Game Interface write these files, and the game reads them before its own.
 */
#include "../g_local.h"

/* The decay time the game runs with (Misc's DecayTime, war3mapMisc.txt before Units\MiscGame.txt) and a key of the
 * map's [CustomSkin], NULL when the map's war3mapSkin.txt has none. */
void G_TestGameplayConstants(cstring_t key, float *decay, cstring_t *skin) {
    *decay = game.constants.decayTime;
    *skin = Stb_IniCacheFind(&game.config.map_skin, "CustomSkin", key);
}
