/* test_server_replay_finish.c — a game that shows its score screen finishes its replay (SV_ReplayFinish, the game's
 * FinishReplay, issue #843): what the players were sent until then, the score screen's message still queued
 * included, ends the replay and LastReplay.owr is complete while the score screen shows, so its Save Replay button and
 * panel, sent after, are not in it and a replay's own score screen offers OK only, as 1.29.2's does. */
#include <string.h>

#include "test.h"
#include "common/shared.h"
#include "../../../common/net.h"
#include "server/server.h"

void test_client_stubs_clear_cvars(void);

#define SRF_EDICTS 2 // edicts of the test game: 0 world, 1 the player
#define SRF_TICKS 20 // server frames run before the score screen: two seconds of game

static edict_t srf_edicts[SRF_EDICTS];
static gameClient_t srf_player;
static struct game_export srf_ge;
static uint8_t const srf_score[] = { svc_window, 0x5c, 0x0e, 0x5c }; /* stands for the score screen's window */
static uint8_t const srf_offer[] = { svc_window, 0x5a, 0x7e, 0x5a }; /* stands for its Save Replay button */

static void srf_hook(NETSOURCE netsrc, int length, void const *data, netadr_t to) {
    (void)netsrc, (void)length, (void)data, (void)to;
}
static void srf_run_frame(void) {}
static bool srf_can_see(uint32_t player, edict_t const *ent) { (void)player, (void)ent; return true; }
static void srf_customize(uint32_t player, edict_t const *ent, entityState_t *state) {
    (void)player, (void)ent, (void)state;
}
static uint32_t srf_datagram(edict_t *ent, uint8_t *data, uint32_t size) {
    (void)ent, (void)size;
    data[0] = data[1] = 0;
    return 2;
}
static cstring_t srf_theme(cstring_t s) { return s; }
static void srf_write_state(edict_t *ent) { (void)ent; } /* a STATE holds no state of the test game's own */

/* One player's game on "Maps\(2)Finish.w3m", recorded for SRF_TICKS frames through the real server frame. */
static client_t *srf_start_game(void) {
    memset(&sv, 0, sizeof(sv)); memset(&svs, 0, sizeof(svs));
    memset(srf_edicts, 0, sizeof(srf_edicts)); memset(&srf_player, 0, sizeof(srf_player));
    SZ_Init(&sv.multicast, sv.multicast_buf, sizeof(sv.multicast_buf));
    srf_ge = (struct game_export){ .max_clients = 1, .max_edicts = SRF_EDICTS, .edict_size = sizeof(edict_t),
                                   .edicts = srf_edicts, .num_edicts = SRF_EDICTS, .RunFrame = srf_run_frame,
                                   .CanSeeEntity = srf_can_see, .CustomizeEntity = srf_customize,
                                   .WriteClientDatagram = srf_datagram, .GetThemeValue = srf_theme,
                                   .WritePlayerState = srf_write_state };
    ge = &srf_ge;
    FOR_LOOP(i, SRF_EDICTS) srf_edicts[i] = (edict_t){ .inuse = i > 0, .s = { .number = i } };
    srf_edicts[1].client = &srf_player;
    svs.initialized = true, svs.num_clients = 1;
    svs.num_client_entities = MAX_PACKET_ENTITIES * 4;
    svs.client_entities = MemAlloc(sizeof(entityState_t) * svs.num_client_entities);
    strlcpy(sv.configstrings[CS_WORLD], "Maps\\(2)Finish.w3m", sizeof(sv.configstrings[CS_WORLD]));
    sv.state = ss_game, sv.loading_released = true;
    client_t *cl = &svs.clients[0];
    *cl = (client_t){ .state = cs_spawned, .lastframe = (uint32_t)-1, .edict = &srf_edicts[1], .name = "Tester" };
    cl->netchan.remote_address.type = NA_LOOPBACK;
    SZ_Init(&cl->netchan.message, cl->netchan.message_buf, MAX_MSGLEN);
    NET_SetPacketHook(srf_hook);
    SV_ReplayArm();
    FOR_LOOP(t, SRF_TICKS) SV_Frame(FRAMETIME);
    return cl;
}

static void srf_end_game(void) {
    SV_ReplayStop();
    NET_SetPacketHook(NULL);
    SAFE_DELETE(svs.client_entities, MemFree);
    memset(&sv, 0, sizeof(sv)); memset(&svs, 0, sizeof(svs));
}

static cstring_t srf_last_path(void) {
    static PATHSTR path;
    PATHSTR dir;
    FS_UserPath(BZ_REPLAY_DIR, dir, sizeof(dir));
    T_ASSERT(snprintf(path, sizeof(path), "%s/%s", dir, BZ_REPLAY_LAST) < (int)sizeof(path));
    return path;
}

/* Whether one of the replay's event records holds `bytes`. */
static bool srf_recorded(replay_t const *rp, uint8_t const *bytes, uint32_t size) {
    FOR_EACH_ARRAY(replayEntry_t, e, rp->entries) {
        uint8_t const *data = rp->data + e->offset;
        if (e->type != REPLAY_REC_EVENTS) continue;
        for (uint32_t at = 0; at + size <= e->size; at++)
            if (!memcmp(data + at, bytes, size)) return true;
    }
    return false;
}

TEST(server_replay_finish, the_score_screen_ends_the_replay_and_what_follows_is_not_in_it) {
    replay_t rp = { 0 };
    test_client_stubs_clear_cvars();
    remove(srf_last_path());
    client_t *cl = srf_start_game();
    T_ASSERT(SV_ReplayRecording());
    /* The score screen's window is queued for the player when the game finishes its replay. */
    SZ_Write(Netchan_Reliable(&cl->netchan), srf_score, sizeof(srf_score));
    T_ASSERT(SV_ReplayFinish());
    T_ASSERT(!SV_ReplayRecording());
    T_ASSERT(Replay_Load(&rp, srf_last_path()));
    T_ASSERT(rp.header.flags & REPLAY_FLAG_COMPLETE);
    T_ASSERT(srf_recorded(&rp, srf_score, sizeof(srf_score)));
    Replay_Free(&rp);
    /* What the game sends after, Save Replay among it, goes to the player but not into the replay. */
    SZ_Write(Netchan_Reliable(&cl->netchan), srf_offer, sizeof(srf_offer));
    FOR_LOOP(t, 3) SV_Frame(FRAMETIME);
    T_ASSERT(SV_ReplayFinish()); /* asked again, it is still this game's replay */
    T_ASSERT(Replay_Load(&rp, srf_last_path()));
    T_ASSERT(srf_recorded(&rp, srf_score, sizeof(srf_score)));
    T_ASSERT(!srf_recorded(&rp, srf_offer, sizeof(srf_offer)));
    Replay_Free(&rp);
    srf_end_game();
    test_client_stubs_clear_cvars();
}

/* With sv_replay 0 nothing records, so the game has no replay to offer. */
TEST(server_replay_finish, a_game_not_recorded_has_no_replay) {
    test_client_stubs_clear_cvars();
    Cvar_Set("sv_replay", "0");
    srf_start_game();
    T_ASSERT(!SV_ReplayRecording());
    T_ASSERT(!SV_ReplayFinish());
    srf_end_game();
    test_client_stubs_clear_cvars();
}
