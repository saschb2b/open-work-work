/*
 * t_gamecache_host_sync.c -- the GetHost idiom: every machine stores its own player id + 1 into a game cache, syncs it
 * and reads it back, and 1.29.2 gives every machine the host's. Troll And Elves 9.0 VN picks its map chooser this
 * way; retail named the host (WorldEdit, Player 1), ours named "Player 28": every lane's store reached the one cache
 * and the last lane, Player(27)'s, won.
 */
#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"

void setup_test_world(void);
bool run_test_jass(cstring_t src);

static uint32_t gh_host; // the client slot the stub treats as the server's own (loopback) client
static bool gh_client_local(edict_t *ent) { return ent && ent->client == game.clients + gh_host; }

static cstring_t const gh_script =
    "globals\n"
    "  gamecache E = null\n"
    "endglobals\n"
    "function GetHost takes nothing returns player\n"
    "  call StoreInteger(E, \"missionKey\", \"key\", GetPlayerId(GetLocalPlayer()) + 1)\n"
    "  call TriggerSyncStart()\n"
    "  call SyncStoredInteger(E, \"missionKey\", \"key\")\n"
    "  call TriggerSyncReady()\n"
    "  return Player(GetStoredInteger(E, \"missionKey\", \"key\") - 1)\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    "  set E = InitGameCache(\"GetHost.w3v\")\n"
    "  call BJassAssert(GetPlayerId(GetHost()) == %u, \"the host's player id\")\n"
    "  call StoreInteger(E, \"m\", \"k\", 7)\n"
    "  call BJassAssert(GetStoredInteger(E, \"m\", \"k\") == 7, \"a store every machine makes lands\")\n"
    "endfunction\n";

TEST(wc3_gamecache_host_sync, every_machine_reads_the_hosts_stored_value) {
    __typeof__(gi.ClientIsLocal) old_local = gi.ClientIsLocal;
    player_t *saved = currentplayer;
    char src[1536];
    FOR_LOOP(h, 2) {
        setup_test_world();
        currentplayer = NULL;
        gh_host = h ? 2 : 0, gi.ClientIsLocal = gh_client_local;
        snprintf(src, sizeof src, gh_script, game.clients[gh_host].ps.number);
        T_ASSERT(run_test_jass(src));
    }
    gi.ClientIsLocal = old_local, currentplayer = saved;
}

#endif
