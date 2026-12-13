#ifdef BZ_TESTS
/*
 * t_minimap_fog_seeall.c - under iseedeadpeople 1.29.2's minimap draws no fog, also after a script's FogEnable(true)
 * brings the fog back on the main view (issue #761, probe ide2.j in docs/games/warcraft-3/chat-cheats.md). The game
 * says so with RDF_NOMINIMAPFOG on the player's view, each frame from the cheat, so a load keeps it; the cheat off
 * fogs the minimap again.
 */
#include "test.h"
#include "../g_local.h"

void setup_test_world(void);
void reset_entities(void);
bool run_test_jass(cstring_t src);
bool WriteGame(cstring_t filename);
bool ReadGame(cstring_t filename);

static void mfs_say(cstring_t text) {
    G_ClientCommand(G_GetPlayerEntityByNumber(0), 2, (cstring_t[]){ "say", text });
    globals.RunFrame();
}

static uint32_t mfs_flags(void) { return game.clients[0].ps.rdflags; }

TEST(wc3_minimap_fog_seeall, the_cheat_keeps_the_minimap_clear_of_a_scripts_fog) {
    cstring_t filename = Test_TempPath("wc3-minimap-fog-seeall.sav");
    reset_entities();
    setup_test_world();
    G_FowInit();
    G_FowConnectPlayer(0);
    game.clients[0].ps.rdflags &= ~(RDF_NOFOG | RDF_NOFOGMASK);
    game.clients[0].chat_cheats = 0;
    T_ASSERT(run_test_jass("function fog_on takes nothing returns nothing\n  call FogEnable(true)\n"
                           "  call FogMaskEnable(true)\nendfunction\nfunction main takes nothing returns nothing\nendfunction\n"));
    level.started = level.scriptsStarted = true;
    globals.RunFrame();
    T_ASSERT(!(mfs_flags() & RDF_NOMINIMAPFOG));
    mfs_say("iseedeadpeople");
    T_ASSERT(mfs_flags() & RDF_NOMINIMAPFOG);
    jass_callbyname(level.vm, "fog_on", false);
    globals.RunFrame();
    T_ASSERT(!(mfs_flags() & RDF_NOFOG)); /* the main view is fogged again */
    T_ASSERT(mfs_flags() & RDF_NOMINIMAPFOG); /* the minimap is not */

    T_ASSERT(WriteGame(filename));
    game.clients[0].ps.rdflags &= ~RDF_NOMINIMAPFOG;
    T_ASSERT(ReadGame(filename));
    globals.RunFrame();
    T_ASSERT(mfs_flags() & RDF_NOMINIMAPFOG);
    remove(filename);

    mfs_say("iseedeadpeople");
    T_ASSERT(!(mfs_flags() & RDF_NOMINIMAPFOG));
    G_FowShutdown();
    reset_entities();
    game.clients[0].ps.rdflags &= ~(RDF_NOFOG | RDF_NOFOGMASK);
    game.clients[0].chat_cheats = 0;
    level.started = level.scriptsStarted = false;
}
#endif
