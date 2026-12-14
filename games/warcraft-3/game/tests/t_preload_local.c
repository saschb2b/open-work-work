/*
 * t_preload_local.c -- a Preload file holds only its own machine's lines. A probe line built from GetLocalPlayer() in
 * the shared context ran Preload once per player lane, and every lane's string reached the one record the host
 * writes: 28 lines, local=0 to local=27, where 1.29.2's file on the machine has one (#1402). Save-code maps write
 * their codes from a GetLocalPlayer() branch, so a guest's branch must not write the host's file either.
 */
#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"

bool run_test_jass(cstring_t src);
void setup_test_world(void);

static uint32_t pl_host; // the client slot the stub treats as the server's own (loopback) client
static bool pl_client_local(edict_t *ent) { return ent && ent->client == game.clients + pl_host; }

/* The host's CustomMapData folder: one temp file per name. */
static bool pl_storage(gameStorageKind_t kind, gameStorageAccess_t access, cstring_t name, string_t out, uint32_t size) {
    char rel[MAX_PATHLEN];
    snprintf(rel, sizeof(rel), "plocal-%s", name);
    return kind == GAME_STORAGE_MAP_DATA && access == GAME_STORAGE_WRITE && snprintf(out, size, "%s", Test_TempPath(rel)) < (int)size;
}

/* The whole file PreloadGenEnd wrote for name, or "" when it wrote none; the file is removed. */
static cstring_t pl_read(cstring_t name, string_t out, uint32_t size) {
    char rel[MAX_PATHLEN];
    FILE *f;
    size_t n = 0;
    snprintf(rel, sizeof(rel), "plocal-%s", name);
    if ((f = fopen(Test_TempPath(rel), "rb"))) n = fread(out, 1, size - 1, f), fclose(f), remove(Test_TempPath(rel));
    out[n] = '\0';
    return out;
}

static cstring_t const pl_script =
    "function main takes nothing returns nothing\n"
    "  call PreloadGenClear()\n"
    "  call PreloadGenStart()\n"
    "  call Preload(\"PR A local=\" + I2S(GetPlayerId(GetLocalPlayer())))\n"
    "  call PreloadGenEnd(\"lanes.txt\")\n"
    "  if GetLocalPlayer() == Player(%u) then\n"
    "    call PreloadGenClear()\n"
    "    call Preload(\"guest code\")\n"
    "    call PreloadGenEnd(\"guest.txt\")\n"
    "  endif\n"
    "endfunction\n";

TEST(wc3_preload_local, a_machine_writes_only_its_own_lane) {
    __typeof__(gi.ClientIsLocal) old_local = gi.ClientIsLocal;
    __typeof__(gi.StoragePath) storage = gi.StoragePath;
    player_t *saved = currentplayer;
    char src[1024], text[4096], line[64];
    FOR_LOOP(h, 2) {
        setup_test_world();
        currentplayer = NULL, level.time = 1000;
        pl_host = h ? 2 : 0, gi.ClientIsLocal = pl_client_local, gi.StoragePath = pl_storage;
        snprintf(src, sizeof src, pl_script, game.clients[pl_host ? 0 : 2].ps.number);
        T_ASSERT(run_test_jass(src));
        snprintf(line, sizeof line, "\tcall Preload( \"PR A local=%u\" )\r\n", game.clients[pl_host].ps.number);
        cstring_t at = strstr(pl_read("lanes.txt", text, sizeof(text)), line);
        /* The host's line, and no other lane's before or after it. */
        T_ASSERT(at && strstr(text, "local=") == at + strlen("\tcall Preload( \"PR A ") && !strstr(at + strlen(line), "local="));
        T_STREQ(pl_read("guest.txt", text, sizeof(text)), ""); /* a guest's branch writes on the guest's machine */
    }
    gi.ClientIsLocal = old_local, gi.StoragePath = storage, currentplayer = saved;
}

#endif
