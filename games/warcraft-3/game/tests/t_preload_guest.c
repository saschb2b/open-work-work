/*
 * t_preload_guest.c -- a guest's save-code branch leaves the host's Preload file alone. Save-code maps write a code
 * per player under GetLocalPlayer(): PreloadGenClear, Preload, PreloadGenEnd. In 1.29.2 only that player's machine
 * writes it; ours ran the guest's PreloadGenClear and PreloadGenEnd on the host's record, which emptied it and wrote
 * the host's file under the guest's name (#1402, after Preload itself took only the host's lane).
 */
#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"

static uint32_t pgl_host; // the client slot the stub treats as the server's own (loopback) client
static bool pgl_client_local(edict_t *ent) { return ent && ent->client == game.clients + pgl_host; }

/* The host's CustomMapData folder: one temp file per name. */
static bool pgl_storage(gameStorageKind_t kind, gameStorageAccess_t access, cstring_t name, string_t out, uint32_t size) {
    char rel[MAX_PATHLEN];
    snprintf(rel, sizeof(rel), "pguest-%s", name);
    return kind == GAME_STORAGE_MAP_DATA && access == GAME_STORAGE_WRITE && snprintf(out, size, "%s", Test_TempPath(rel)) < (int)size;
}

/* The whole file PreloadGenEnd wrote for name, or "" when it wrote none; the file is removed. */
static cstring_t pgl_read(cstring_t name, string_t out, uint32_t size) {
    char rel[MAX_PATHLEN];
    FILE *f;
    size_t n = 0;
    snprintf(rel, sizeof(rel), "pguest-%s", name);
    if ((f = fopen(Test_TempPath(rel), "rb"))) n = fread(out, 1, size - 1, f), fclose(f), remove(Test_TempPath(rel));
    out[n] = '\0';
    return out;
}

static cstring_t const pgl_script =
    "function main takes nothing returns nothing\n"
    "  call Preload(\"host code\")\n"
    "  if GetLocalPlayer() == Player(%u) then\n"
    "    call PreloadGenClear()\n"
    "    call PreloadGenStart()\n"
    "    call Preload(\"guest code\")\n"
    "    call PreloadGenEnd(\"guest.txt\")\n"
    "  endif\n"
    "  call PreloadGenEnd(\"host.txt\")\n"
    "endfunction\n";

TEST(wc3_preload_guest, a_guests_branch_leaves_the_hosts_file_alone) {
    __typeof__(gi.ClientIsLocal) old_local = gi.ClientIsLocal;
    __typeof__(gi.StoragePath) storage = gi.StoragePath;
    player_t *saved = currentplayer;
    char src[1024], text[4096];
    FOR_LOOP(h, 2) {
        setup_test_world();
        currentplayer = NULL, level.time = 1000;
        pgl_host = h ? 2 : 0, gi.ClientIsLocal = pgl_client_local, gi.StoragePath = pgl_storage;
        snprintf(src, sizeof src, pgl_script, game.clients[pgl_host ? 0 : 2].ps.number);
        T_ASSERT(run_test_jass(src));
        T_STREQ(pgl_read("guest.txt", text, sizeof(text)), ""); /* written on the guest's machine, not here */
        T_ASSERT(strstr(pgl_read("host.txt", text, sizeof(text)), "\tcall Preload( \"host code\" )\r\n") != NULL);
    }
    gi.ClientIsLocal = old_local, gi.StoragePath = storage, currentplayer = saved;
}

#endif
