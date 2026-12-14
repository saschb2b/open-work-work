/* test_server_replay_state.c — the replay's STATE records (issue #639, docs/architecture/replays.md). A game runs
 * through the real server frame (SV_Frame) with one playing client whose HUD changes all game long: layers, a window
 * opened and closed, another left open, the selection, a configstring set mid-game and fog sent as deltas. Seeked late,
 * the replay shows the HUD it shows when played up to that time, and the seek applies no event older than one
 * keyframe interval. */
#include <string.h>

#include "test.h"
#include "common/shared.h"
#include "../../../common/net.h"
#include "server/server.h"

void test_client_stubs_clear_cvars(void);

#define SRS_EDICTS 4         // edicts: 0 world, 1 the player, 2 a walker
#define SRS_TICKS 330        // server frames run: keyframes at 0.3, 10.3, 20.3 and 30.3 s of game time
#define SRS_WINDOW_SHUT 42   // window id opened at frame 30 and closed at frame 150
#define SRS_WINDOW_OPEN 43   // window id opened at frame 100 and left open
#define SRS_LATE CS_GENERAL  // configstring set at frames 50 and 200
#define SRS_FOG_ROWS 4       // rows of the test game's fog; a delta overwrites one, as WC3's rows (G_FowWriteRows)

/* What a client holds after parsing a stream, in the test game's messages: [svc_layout][layer][long value],
 * [svc_window][open][long id][long value if open], [svc_set_selection][long value], [svc_fogofwar][full][long row]
 * [long value] (every row is value when full, else that row). */
typedef struct {
    int32_t layer[MAX_LAYOUT_LAYERS], window[2], selection, fog[SRS_FOG_ROWS];
    uint32_t bad, full_fogs, frames, oldest; /* oldest: the earliest game time of a record visited after the signon */
    char late[32];
} srsWorld_t;

static edict_t srs_edicts[SRS_EDICTS];
static gameClient_t srs_player;
static struct game_export srs_ge;
static srsWorld_t srs_live;
static int32_t srs_fog[SRS_FOG_ROWS]; /* the test game's fog */

static void srs_parse(srsWorld_t *w, uint8_t const *data, uint32_t size) {
    sizeBuf_t msg = { .data = (uint8_t *)data, .maxsize = size, .cursize = size };
    uint32_t bits;
    int op, n, id;
    entityState_t s;
    player_t ps;
    while (msg.readcount < msg.cursize && (op = MSG_ReadByte(&msg)) > 0) {
        switch (op) {
        case svc_nop: break;
        case svc_console_print: MSG_ReadString2(&msg); break;
        case svc_configstring:
            n = MSG_ReadShort(&msg);
            if (n == SRS_LATE) snprintf(w->late, sizeof(w->late), "%s", MSG_ReadString2(&msg));
            else MSG_ReadString2(&msg);
            break;
        case svc_loading_screen:
            MSG_ReadLong(&msg), MSG_ReadLong(&msg), msg.readcount += (uint32_t)MSG_ReadLong(&msg);
            break;
        case svc_spawnbaseline:
            n = MSG_ReadEntityBits(&msg, &bits), s = (entityState_t){ 0 }, MSG_ReadDeltaEntity(&msg, &s, n, bits);
            break;
        case svc_layout: n = MSG_ReadByte(&msg), w->layer[n] = MSG_ReadLong(&msg); break;
        case svc_window:
            n = MSG_ReadByte(&msg) == UI_WINDOW_OPEN, id = MSG_ReadLong(&msg);
            w->window[id == SRS_WINDOW_OPEN] = n ? MSG_ReadLong(&msg) : 0;
            break;
        case svc_set_selection: w->selection = MSG_ReadLong(&msg); break;
        case svc_fogofwar:
            n = MSG_ReadByte(&msg), id = MSG_ReadLong(&msg), w->full_fogs += (uint32_t)n;
            if (n) FOR_LOOP(r, SRS_FOG_ROWS) w->fog[r] = MSG_ReadLong(&msg);
            else w->fog[id % SRS_FOG_ROWS] = MSG_ReadLong(&msg);
            break;
        case svc_frame:
            MSG_ReadLong(&msg), MSG_ReadLong(&msg), MSG_ReadLong(&msg), MSG_ReadShort(&msg), w->frames++;
            break;
        case svc_playerinfo:
            ps = (player_t){ 0 }, n = MSG_ReadPlayerBits(&msg, &bits), MSG_ReadDeltaPlayerState(&msg, &ps, n, bits);
            break;
        case svc_packetentities:
            while ((n = MSG_ReadEntityBits(&msg, &bits)) || bits)
                if (!(bits & (1u << U_REMOVE))) s = (entityState_t){ 0 }, MSG_ReadDeltaEntity(&msg, &s, n, bits);
            break;
        default: w->bad = (uint32_t)op; return;
        }
    }
}

static void srs_visit(replayEntry_t const *entry, uint8_t const *data, void *ctx) {
    srsWorld_t *w = ctx;
    if (entry->type != REPLAY_REC_SIGNON) w->oldest = MIN(w->oldest, entry->time);
    srs_parse(w, data, entry->size);
}
static void srs_hook(NETSOURCE netsrc, int length, void const *data, netadr_t to) {
    if (netsrc == NS_SERVER && to.type == NA_LOOPBACK) srs_parse(&srs_live, data, (uint32_t)length);
}

static bool srs_can_see(uint32_t player, edict_t const *ent) { (void)player, (void)ent; return true; }
static void srs_customize(uint32_t player, edict_t const *ent, entityState_t *state) {
    (void)player, (void)ent, (void)state;
}
static uint32_t srs_datagram(edict_t *ent, uint8_t *data, uint32_t size) {
    (void)ent, (void)size;
    data[0] = data[1] = 0;
    return 2;
}
static cstring_t srs_theme(cstring_t s) { return s; }

/* The whole fog, or the one row that changed. */
static void srs_fog_message(bool full, int32_t row) {
    MSG_WriteByte(&sv.multicast, svc_fogofwar), MSG_WriteByte(&sv.multicast, full), MSG_WriteLong(&sv.multicast, row);
    FOR_LOOP(r, SRS_FOG_ROWS) if (full || (int32_t)r == row) MSG_WriteLong(&sv.multicast, srs_fog[r]);
    PF_Unicast(&srs_edicts[1]);
}
/* As WC3's game does for the recorder: the whole fog again, which the recorder keeps instead of sending it. */
static void srs_write_state(edict_t *ent) { T_ASSERT(ent == &srs_edicts[1]); srs_fog_message(true, 0); }

static void srs_window(uint8_t open, int32_t id, int32_t value) {
    MSG_WriteByte(&sv.multicast, svc_window), MSG_WriteByte(&sv.multicast, open), MSG_WriteLong(&sv.multicast, id);
    if (open == UI_WINDOW_OPEN) MSG_WriteLong(&sv.multicast, value);
    PF_Unicast(&srs_edicts[1]);
}

/* The test game's HUD changes as WC3's does: a layer each frame, another now and then, windows, the selection, a
 * configstring, and fog that only ever sends what changed. */
static void srs_run_frame(void) {
    int32_t const f = (int32_t)sv.framenum;
    char text[32];
    srs_edicts[2].s.origin.x += 10.0f;
    MSG_WriteByte(&sv.multicast, svc_layout), MSG_WriteByte(&sv.multicast, 3), MSG_WriteLong(&sv.multicast, f);
    PF_Unicast(&srs_edicts[1]);
    if (f == 1) /* as WC3's G_ClientBegin authors most of the HUD: once, before the recorder opened its file */
        MSG_WriteByte(&sv.multicast, svc_layout), MSG_WriteByte(&sv.multicast, 7), MSG_WriteLong(&sv.multicast, 77),
        PF_Unicast(&srs_edicts[1]);
    if (f % 7 == 0)
        MSG_WriteByte(&sv.multicast, svc_layout), MSG_WriteByte(&sv.multicast, 5), MSG_WriteLong(&sv.multicast, -f),
        PF_Unicast(&srs_edicts[1]);
    if (f == 30) srs_window(UI_WINDOW_OPEN, SRS_WINDOW_SHUT, 30);
    if (f == 100) srs_window(UI_WINDOW_OPEN, SRS_WINDOW_OPEN, 100);
    if (f == 150) srs_window(UI_WINDOW_CLOSE, SRS_WINDOW_SHUT, 0);
    if (f % 40 == 0)
        MSG_WriteByte(&sv.multicast, svc_set_selection), MSG_WriteLong(&sv.multicast, f), PF_Unicast(&srs_edicts[1]);
    if (f == 50 || f == 200)
        snprintf(text, sizeof(text), "late %d", f), SV_SetConfigString(SRS_LATE, text, strlen(text));
    srs_fog[f % SRS_FOG_ROWS] = f, srs_fog_message(false, f % SRS_FOG_ROWS);
}

static void srs_setup(void) {
    test_client_stubs_clear_cvars();
    memset(&sv, 0, sizeof(sv)); memset(&svs, 0, sizeof(svs));
    memset(srs_edicts, 0, sizeof(srs_edicts)); memset(&srs_player, 0, sizeof(srs_player));
    memset(&srs_live, 0, sizeof(srs_live)), memset(srs_fog, 0, sizeof(srs_fog));
    SZ_Init(&sv.multicast, sv.multicast_buf, sizeof(sv.multicast_buf));
    srs_ge = (struct game_export){ .max_clients = 1, .max_edicts = SRS_EDICTS, .edict_size = sizeof(edict_t),
                                   .edicts = srs_edicts, .num_edicts = 3, .RunFrame = srs_run_frame,
                                   .CanSeeEntity = srs_can_see, .CustomizeEntity = srs_customize,
                                   .WriteClientDatagram = srs_datagram, .GetThemeValue = srs_theme,
                                   .WritePlayerState = srs_write_state };
    ge = &srs_ge;
    FOR_LOOP(i, 3) srs_edicts[i] = (edict_t){ .inuse = i > 0, .s = { .number = i, .model = i > 1 ? i : 0 } };
    srs_edicts[1].client = &srs_player;
    svs.initialized = true, svs.num_clients = 1;
    svs.num_client_entities = MAX_PACKET_ENTITIES * 4;
    svs.client_entities = MemAlloc(sizeof(entityState_t) * svs.num_client_entities);
    strlcpy(sv.configstrings[CS_WORLD], "Maps/State.w3m", sizeof(sv.configstrings[CS_WORLD]));
    sv.state = ss_game, sv.loading_released = true;
    client_t *cl = &svs.clients[0];
    *cl = (client_t){ .state = cs_spawned, .lastframe = (uint32_t)-1, .edict = &srs_edicts[1], .name = "Tester" };
    cl->netchan.remote_address.type = NA_LOOPBACK;
    SZ_Init(&cl->netchan.message, cl->netchan.message_buf, MAX_MSGLEN);
    NET_SetPacketHook(srs_hook);
    SV_ReplayArm();
    SV_ReplayFrame(); /* the taps go on before the game's first frame, as in a game's loading frames */
}

static void srs_teardown(void) {
    SV_ReplayStop();
    NET_SetPacketHook(NULL);
    SAFE_DELETE(svs.client_entities, MemFree);
    memset(&sv, 0, sizeof(sv)); memset(&svs, 0, sizeof(svs));
    test_client_stubs_clear_cvars();
}

static cstring_t srs_last_path(void) {
    static PATHSTR path;
    PATHSTR dir;
    FS_UserPath(BZ_REPLAY_DIR, dir, sizeof(dir));
    T_ASSERT(snprintf(path, sizeof(path), "%s/%s", dir, BZ_REPLAY_LAST) < (int)sizeof(path));
    return path;
}

static void srs_expect_same_hud(srsWorld_t const *got, srsWorld_t const *want) {
    T_EQ(got->bad, 0u);
    FOR_LOOP(i, MAX_LAYOUT_LAYERS) T_EQ(got->layer[i], want->layer[i]);
    T_EQ(got->window[0], want->window[0]);
    T_EQ(got->window[1], want->window[1]);
    T_EQ(got->selection, want->selection);
    FOR_LOOP(r, SRS_FOG_ROWS) T_EQ(got->fog[r], want->fog[r]);
    T_STREQ(got->late, want->late);
}

TEST(server_replay_state, a_late_seek_shows_the_hud_played_up_to_it_from_one_keyframe_interval) {
    replay_t rp;
    srsWorld_t seek = { .oldest = UINT32_MAX }, play = { .oldest = UINT32_MAX };
    srs_setup();
    remove(srs_last_path());
    FOR_LOOP(t, SRS_TICKS) SV_Frame(FRAMETIME);
    T_EQ(srs_live.bad, 0u);
    T_EQ(srs_live.full_fogs, 0u); /* what the game wrote again for a STATE never reached the client */
    srs_teardown();

    T_ASSERT(Replay_Load(&rp, srs_last_path()));
    uint32_t const late = rp.header.start + rp.header.duration - 3 * FRAMETIME;
    uint32_t cursor = Replay_Seek(&rp, 0, REPLAY_VIEW_FOG, rp.header.start, srs_visit, &play);
    Replay_Advance(&rp, cursor, 0, REPLAY_VIEW_FOG, late, srs_visit, &play);
    T_ASSERT(Replay_Seek(&rp, 0, REPLAY_VIEW_FOG, late, srs_visit, &seek) > 0);
    T_EQ(play.window[0], 0);   /* the window closed at frame 150 */
    T_EQ(play.window[1], 100); /* the one left open */
    T_STREQ(play.late, "late 200");
    T_ASSERT(play.fog[0] > 300 && play.layer[3] > 300 && play.layer[5] < 0 && play.layer[7] == 77);
    srs_expect_same_hud(&seek, &play);
    T_ASSERT(seek.full_fogs > 0); /* the fog came whole from the STATE, not row by row from every delta since */
    T_ASSERT(seek.frames > 0);
    T_ASSERT(seek.oldest + BZ_REPLAY_KEYFRAME_MSEC > late); /* nothing older than one keyframe interval */
    T_ASSERT(play.oldest + BZ_REPLAY_KEYFRAME_MSEC <= late);
    Replay_Free(&rp);
}
