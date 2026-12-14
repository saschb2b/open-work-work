#ifdef BZ_TESTS
/*
 * Preload with a per-player string (issue #1402). Every machine runs the script and writes its own file, so 1.29.2's
 * file on the host holds the host's line only: a probe's Preload("local=" + I2S(GetPlayerId(GetLocalPlayer()))) wrote
 * one line, local=0. Ours ran the native once per player lane and wrote all 28 lines into the host's file. Save-code
 * maps build their codes this way.
 */
#include "test.h"
#include "../g_local.h"
#include "t_utils.h"

static uint32_t pl_host; // the client slot the stub treats as the server's own (loopback) client
static bool pl_client_local(edict_t *ent) { return ent && ent->client == game.clients + pl_host; }

static bool pl_storage(gameStorageKind_t kind, gameStorageAccess_t access, cstring_t name, string_t out, uint32_t size) {
    char rel[MAX_PATHLEN];
    (void)kind;
    snprintf(rel, sizeof(rel), "plane-%s", name);
    return access == GAME_STORAGE_WRITE && snprintf(out, size, "%s", Test_TempPath(rel)) < (int)size;
}

TEST(wc3_preload_lanes, a_per_player_line_reaches_only_the_hosts_file) {
    __typeof__(gi.ClientIsLocal) old_local = gi.ClientIsLocal;
    __typeof__(gi.StoragePath) old_storage = gi.StoragePath;
    player_t *saved = currentplayer;
    char want[256], text[4096];
    FOR_LOOP(h, 2) {
        FILE *f;
        size_t n = 0;
        reset_entities(); setup_test_world(); level.time = 1000;
        currentplayer = NULL;
        pl_host = h ? 2 : 0, gi.ClientIsLocal = pl_client_local, gi.StoragePath = pl_storage;
        T_ASSERT(run_test_jass(
            "function main takes nothing returns nothing\n"
            "  call PreloadGenClear()\n"
            "  call PreloadGenStart()\n"
            "  call Preload(\"local=\" + I2S(GetPlayerId(GetLocalPlayer())))\n"
            "  call Preload(\"shared\")\n"
            "  call PreloadGenEnd(\"lanes.txt\")\n"
            "endfunction\n"));
        if ((f = fopen(Test_TempPath("plane-lanes.txt"), "rb"))) n = fread(text, 1, sizeof(text) - 1, f), fclose(f);
        text[n] = '\0';
        remove(Test_TempPath("plane-lanes.txt"));
        snprintf(want, sizeof(want), "\tcall Preload( \"local=%u\" )\r\n\tcall Preload( \"shared\" )\r\n\tcall PreloadEnd(",
                 game.clients[pl_host].ps.number);
        if (!strstr(text, want))
            printf("host slot %u wrote:\n%s\n", pl_host, text);
        T_ASSERT(strstr(text, want) != NULL);
    }
    gi.ClientIsLocal = old_local, gi.StoragePath = old_storage, currentplayer = saved;
    G_PreloadReset();
}
#endif
