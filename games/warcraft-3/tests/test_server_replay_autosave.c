/* test_server_replay_autosave.c — Automatically Save Replays (sv_replay_autosave, server/sv_replay.c): when a
 * recorded game ends, LastReplay.owr gets a copy named by the game's date and map, which the next game does not
 * replace; with the option off there is none. A small game runs through the real server frame as in test_server_replay.c. */
#include <string.h>
#include <time.h>

#include "test.h"
#include "common/shared.h"
#include "../../../common/net.h"
#include "server/server.h"

void test_client_stubs_clear_cvars(void);

#define SRA_EDICTS 3 // edicts of the test game: 0 world, 1 the player, 2 a unit
#define SRA_TICKS 30 // server frames run: three seconds of game

static edict_t sra_edicts[SRA_EDICTS];
static gameClient_t sra_player;
static struct game_export sra_ge;

static void sra_hook(NETSOURCE netsrc, int length, void const *data, netadr_t to) {
    (void)netsrc, (void)length, (void)data, (void)to;
}
static void sra_run_frame(void) { sra_edicts[2].s.origin.x += 1.0f; }
static bool sra_can_see(uint32_t player, edict_t const *ent) { (void)player, (void)ent; return true; }
static void sra_customize(uint32_t player, edict_t const *ent, entityState_t *state) {
    (void)player, (void)ent, (void)state;
}
static uint32_t sra_datagram(edict_t *ent, uint8_t *data, uint32_t size) {
    (void)ent, (void)size;
    data[0] = data[1] = 0;
    return 2;
}
static cstring_t sra_theme(cstring_t s) { return s; }

/* Record one game of SRA_TICKS frames on "Maps\(2)Autosave.w3m" and end it as SV_Map does. */
static void sra_record_game(void) {
    memset(&sv, 0, sizeof(sv)); memset(&svs, 0, sizeof(svs));
    memset(sra_edicts, 0, sizeof(sra_edicts)); memset(&sra_player, 0, sizeof(sra_player));
    SZ_Init(&sv.multicast, sv.multicast_buf, sizeof(sv.multicast_buf));
    sra_ge = (struct game_export){ .max_clients = 1, .max_edicts = SRA_EDICTS, .edict_size = sizeof(edict_t),
                                   .edicts = sra_edicts, .num_edicts = SRA_EDICTS, .RunFrame = sra_run_frame,
                                   .CanSeeEntity = sra_can_see, .CustomizeEntity = sra_customize,
                                   .WriteClientDatagram = sra_datagram, .GetThemeValue = sra_theme };
    ge = &sra_ge;
    FOR_LOOP(i, SRA_EDICTS) sra_edicts[i] = (edict_t){ .inuse = i > 0, .s = { .number = i, .model = i > 1 ? 2 : 0 } };
    sra_edicts[1].client = &sra_player;
    svs.initialized = true, svs.num_clients = 1;
    svs.num_client_entities = MAX_PACKET_ENTITIES * 4;
    svs.client_entities = MemAlloc(sizeof(entityState_t) * svs.num_client_entities);
    strlcpy(sv.configstrings[CS_WORLD], "Maps\\(2)Autosave.w3m", sizeof(sv.configstrings[CS_WORLD]));
    sv.state = ss_game, sv.loading_released = true;
    client_t *cl = &svs.clients[0];
    *cl = (client_t){ .state = cs_spawned, .lastframe = (uint32_t)-1, .edict = &sra_edicts[1], .name = "Tester" };
    cl->netchan.remote_address.type = NA_LOOPBACK;
    SZ_Init(&cl->netchan.message, cl->netchan.message_buf, MAX_MSGLEN);
    NET_SetPacketHook(sra_hook);
    SV_ReplayArm();
    FOR_LOOP(t, SRA_TICKS) SV_Frame(FRAMETIME);
    T_ASSERT(SV_ReplayRecording());
    SV_ReplayStop();
    NET_SetPacketHook(NULL);
    SAFE_DELETE(svs.client_entities, MemFree);
    memset(&sv, 0, sizeof(sv)); memset(&svs, 0, sizeof(svs));
}

/* The whole file, or NULL; *size its bytes. */
static uint8_t *sra_read(cstring_t path, long *size) {
    FILE *f = fopen(path, "rb");
    uint8_t *data = NULL;
    if (!f) return NULL;
    fseek(f, 0, SEEK_END), *size = ftell(f), fseek(f, 0, SEEK_SET);
    if (*size > 0 && (data = malloc((size_t)*size)) && fread(data, 1, (size_t)*size, f) != (size_t)*size)
        free(data), data = NULL;
    fclose(f);
    return data;
}

/* The replay folder's path for a file name. */
static cstring_t sra_path(cstring_t name) {
    static PATHSTR path;
    PATHSTR dir;
    FS_UserPath(BZ_REPLAY_DIR, dir, sizeof(dir));
    T_ASSERT(snprintf(path, sizeof(path), "%s/%s", dir, name) < (int)sizeof(path));
    return path;
}

TEST(server_replay_autosave, a_finished_game_is_copied_under_its_date_and_map) {
    replayHeader_t hdr;
    char stamp[32], name[96];
    long last_size = 0, copy_size = 0;
    uint8_t *last, *copy;
    test_client_stubs_clear_cvars();
    Cvar_Set("sv_replay_autosave", "1");
    sra_record_game();
    T_ASSERT(Replay_ReadHeader(sra_path(BZ_REPLAY_LAST), &hdr));
    time_t const date = (time_t)hdr.date;
    strftime(stamp, sizeof(stamp), "%Y-%m-%d %H.%M.%S", localtime(&date));
    snprintf(name, sizeof(name), "%s (2)Autosave%s", stamp, BZ_REPLAY_EXTENSION);
    last = sra_read(sra_path(BZ_REPLAY_LAST), &last_size);
    copy = sra_read(sra_path(name), &copy_size);
    T_NOT_NULL(last);
    T_NOT_NULL(copy);
    T_EQ(copy_size, last_size);
    T_ASSERT(last && copy && !memcmp(last, copy, (size_t)last_size));
    free(last), free(copy);
    remove(sra_path(name));
    test_client_stubs_clear_cvars();
}

TEST(server_replay_autosave, off_keeps_only_the_last_replay) {
    replayHeader_t hdr;
    char stamp[32], name[96];
    long size = 0;
    test_client_stubs_clear_cvars();
    sra_record_game();
    T_ASSERT(Replay_ReadHeader(sra_path(BZ_REPLAY_LAST), &hdr));
    time_t const date = (time_t)hdr.date;
    strftime(stamp, sizeof(stamp), "%Y-%m-%d %H.%M.%S", localtime(&date));
    snprintf(name, sizeof(name), "%s (2)Autosave%s", stamp, BZ_REPLAY_EXTENSION);
    T_NULL(sra_read(sra_path(name), &size));
}
