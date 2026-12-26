/* test_server_replay_views.c — the replay recorder's two views of each player (issue #1269, docs/architecture/
 * replays.md). A game of two players runs through the real server frame (SV_Frame) while the recorder writes its
 * replay; beside it the test builds each player's fog and full views itself, the way the recorder always did: a fresh
 * SV_BuildClientFrame of a client on the player's entity, queued with the same game datagram and keyframed at the same
 * times. Every snapshot record in the replay must be byte for byte the snapshot built so, through fog, scenery frozen
 * off screen, a camera pan, entities coming and going, and a shared seat whose machines each build in their own view;
 * and the views must not ask the game again what the player's own snapshot just asked. */
#include <string.h>

#include "test.h"
#include "common/shared.h"
#include "../../../common/net.h"
#include "server/server.h"

void test_client_stubs_clear_cvars(void);

#define SRV_EDICTS 12       // 0 world, 1-2 the players, 3 walker, 4-5 fogged, 6-7 scenery, 8 comes and goes, 9-11 see srv_setup
#define SRV_TICKS 230       // server frames run: keyframes at 0.3, 10.3 and 20.3 s of game time
#define SRV_REF_BYTES (4u << 20) // bytes kept of the test's own view snapshots
#define SRV_REF_MAX (SRV_TICKS * 4) // snapshots the test builds: two views of two players a frame

/* The test's own view of one player: what the recorder's views were before #1269. */
typedef struct {
    client_t *view[REPLAY_NUM_VIEWS];
    uint32_t next_keyframe;
} srvRef_t;

static edict_t srv_edicts[SRV_EDICTS];
static gameClient_t srv_players[2];
static struct game_export srv_ge;
static srvRef_t srv_refs[2];
static uint8_t *srv_bytes;                         /* the test's snapshots, in the order the recorder writes them */
static struct { uint32_t offset, size; uint8_t persp, view; } srv_snaps[SRV_REF_MAX];
static uint32_t srv_num_snaps, srv_used;
static uint32_t srv_sees, srv_customs;             /* the game's questions about player 0's snapshot (or views) */
static uint8_t srv_loading[64];

void FS_UserPath(cstring_t rel, string_t out, uint32_t out_size); /* test_server_replay.c: the tests' replay folder */

/* Fog: player 0 never sees entity 4, player 1 never entity 5; entity 9 is a map marker, which the full view leaves
 * out as WC3's G_SnapshotCanSeeEntity does for the observer, and only player 0 is shown it. */
static bool srv_can_see(uint32_t player, edict_t const *ent) {
    if (player == 0) srv_sees++;
    if (ent->s.number == 9) return player == 0;
    return !(ent->s.number == 4 && player == 0) && !(ent->s.number == 5 && player == 1);
}
/* What each player's snapshot shows differs by player and frame, as WC3's selection, team colours and hover do. */
static void srv_customize(uint32_t player, edict_t const *ent, entityState_t *state) {
    if (player == 0) srv_customs++;
    state->renderfx |= 1u << (player + 4);
    state->stats[0] = (int16_t)(player * 1000 + ent->s.number + sv.framenum % 7);
}
static bool srv_priority(uint32_t player, edict_t const *ent) { return ent->s.number == 10 && player == 0; }
/* A datagram that differs by player and frame, which the views must reuse rather than ask for again. */
static uint32_t srv_datagram(edict_t *ent, uint8_t *data, uint32_t size) {
    uint16_t const word = (uint16_t)(ent->client->ps.number << 8 | (sv.framenum & 0xff));
    (void)size;
    memcpy(data, &word, sizeof(word));
    return sizeof(word);
}
static cstring_t srv_theme(cstring_t s) { return s; }
static void srv_write_state(edict_t *ent) { (void)ent; }
static edict_t *srv_client_entity(uint32_t player) { return player < 2 ? &srv_edicts[1 + player] : NULL; }
/* A shared seat's second machine (view 1) looks at the far scenery while the snapshot is built in its view; leaving
 * the view puts back the camera the player rests with, as WC3's g_views.c does. */
static void srv_client_view(edict_t *ent, uint32_t view, clientViewEvent_t event) {
    static vec3_t rest;
    if (view == 1 && event == CLIENT_VIEW_ENTER) rest = ent->client->ps.vieworigin, ent->client->ps.vieworigin = (vec3_t){ 2400, 0, 0 };
    if (view == 1 && event == CLIENT_VIEW_EXIT) ent->client->ps.vieworigin = rest;
}
static void srv_hook(NETSOURCE netsrc, int length, void const *data, netadr_t to) { (void)netsrc, (void)length, (void)data, (void)to; }

/* The world moves: a walker, scenery whose animation runs on, a pan of player 0's camera onto scenery 7, and an entity
 * that comes and goes; scenery 6 changes its model once, which ends its frozen frame. */
static void srv_run_frame(void) {
    uint32_t const f = sv.framenum;
    srv_edicts[3].s.origin.x += 10.0f;
    srv_edicts[6].s.frame += 100, srv_edicts[7].s.frame += 100, srv_edicts[11].s.frame += 33;
    if (f == 120) srv_edicts[6].s.model = 16;
    srv_players[0].ps.vieworigin = f >= 60 && f < 90 ? (vec3_t){ 2400, 0, 0 } : (vec3_t){ 0 };
    srv_edicts[8].inuse = f >= 50 && f < 150;
    srv_players[0].ps.stats[0] = srv_players[1].ps.stats[0] = (int16_t)f;
}

static client_t *srv_new_view(edict_t *edict, bool full_vision) {
    client_t *view = MemAlloc(sizeof(client_t));
    memset(view, 0, sizeof(*view));
    *view = (client_t){ .state = cs_spawned, .edict = edict, .lastframe = (uint32_t)-1, .full_vision = full_vision };
    view->netchan.remote_address.type = NA_LOOPBACK;
    SZ_Init(&view->netchan.message, view->netchan.message_buf, MAX_MSGLEN);
    return view;
}

/* A game of player 0 (client 0) and player 1 (client 1); with `shared`, a second machine (client 2) plays player 0. */
static void srv_setup(bool shared) {
    test_client_stubs_clear_cvars();
    memset(&sv, 0, sizeof(sv)); memset(&svs, 0, sizeof(svs));
    memset(srv_edicts, 0, sizeof(srv_edicts)); memset(srv_players, 0, sizeof(srv_players));
    memset(srv_refs, 0, sizeof(srv_refs));
    srv_num_snaps = srv_used = 0;
    srv_bytes = MemAlloc(SRV_REF_BYTES);
    SZ_Init(&sv.multicast, sv.multicast_buf, sizeof(sv.multicast_buf));
    srv_ge = (struct game_export){ .max_clients = 2, .max_edicts = SRV_EDICTS, .edict_size = sizeof(edict_t),
                                   .edicts = srv_edicts, .num_edicts = SRV_EDICTS, .RunFrame = srv_run_frame,
                                   .CanSeeEntity = srv_can_see, .CustomizeEntity = srv_customize,
                                   .IsSnapshotPriorityEntity = srv_priority, .WriteClientDatagram = srv_datagram,
                                   .GetThemeValue = srv_theme, .WritePlayerState = srv_write_state,
                                   .ClientEntity = srv_client_entity, .ClientView = srv_client_view };
    ge = &srv_ge;
    FOR_LOOP(i, SRV_EDICTS) srv_edicts[i] = (edict_t){ .inuse = i > 0, .s = { .number = i, .model = i > 2 ? i : 0 } };
    FOR_LOOP(p, 2) srv_edicts[1 + p].client = &srv_players[p], srv_players[p].ps.number = p;
    srv_edicts[4].s.origin = (vec3_t){ 500, 500, 0 };
    srv_edicts[6].s.origin = (vec3_t){ 6000, 6000, 0 }, srv_edicts[6].svflags = SVF_STATIC_SCENERY;
    srv_edicts[7].s.origin = (vec3_t){ 2500, 0, 0 }, srv_edicts[7].svflags = SVF_STATIC_SCENERY;
    srv_edicts[10].s.origin = (vec3_t){ -5000, 0, 0 };                 /* a priority entity far off screen */
    srv_edicts[11].s.origin = (vec3_t){ 100, 100, 0 }, srv_edicts[11].svflags = SVF_STATIC_SCENERY; /* on screen */
    svs.initialized = true, svs.num_clients = shared ? 3 : 2;
    svs.num_client_entities = MAX_PACKET_ENTITIES * 4;
    svs.client_entities = MemAlloc(sizeof(entityState_t) * svs.num_client_entities);
    strlcpy(sv.configstrings[CS_WORLD], "Maps/Views.w3m", sizeof(sv.configstrings[CS_WORLD]));
    sv.state = ss_game, sv.loading_released = true;
    SZ_Init(&sv.loading, srv_loading, sizeof(srv_loading)), sv.loading.cursize = sizeof(srv_loading);
    FOR_LOOP(i, svs.num_clients) {
        client_t *cl = &svs.clients[i];
        uint32_t const player = i == 2 ? 0 : i;
        *cl = (client_t){ .state = cs_spawned, .lastframe = (uint32_t)-1, .edict = &srv_edicts[1 + player],
                          .playernum = player, .view = i == 2 };
        snprintf(cl->name, sizeof(cl->name), "Tester%u", i);
        cl->netchan.remote_address.type = NA_LOOPBACK;
        SZ_Init(&cl->netchan.message, cl->netchan.message_buf, MAX_MSGLEN);
    }
    FOR_LOOP(p, 2) FOR_LOOP(v, REPLAY_NUM_VIEWS) srv_refs[p].view[v] = srv_new_view(&srv_edicts[1 + p], v == REPLAY_VIEW_FULL);
    NET_SetPacketHook(srv_hook); /* the clients' loopback streams are not read here */
    SV_ReplayArm(); /* as SV_Map does at the start of every game */
}

static void srv_teardown(void) {
    SV_ReplayStop();
    NET_SetPacketHook(NULL);
    FOR_LOOP(p, 2) FOR_LOOP(v, REPLAY_NUM_VIEWS) SAFE_DELETE(srv_refs[p].view[v], MemFree);
    SAFE_DELETE(svs.client_entities, MemFree);
    memset(&sv, 0, sizeof(sv)); memset(&svs, 0, sizeof(svs));
}

/* Both views of player p as the recorder built them before #1269 (SV_ReplayWriteViews), kept for the comparison. */
static void srv_build_refs(uint32_t p) {
    srvRef_t *ref = &srv_refs[p];
    uint8_t data[MAX_GAME_DATAGRAM_SIZE];
    uint32_t const size = srv_datagram(&srv_edicts[1 + p], data, sizeof(data));
    bool const keyframe = sv.time >= ref->next_keyframe;
    if (keyframe) ref->next_keyframe = sv.time + BZ_REPLAY_KEYFRAME_MSEC;
    FOR_LOOP(v, REPLAY_NUM_VIEWS) {
        client_t *view = ref->view[v];
        if (keyframe) SV_ResetDeltaBase(view);
        SV_BuildClientFrame(view);
        SV_QueueFrameWithDatagram(view, data, size);
        T_ASSERT(srv_num_snaps < SRV_REF_MAX && srv_used + view->netchan.message.cursize <= SRV_REF_BYTES);
        if (srv_num_snaps < SRV_REF_MAX && srv_used + view->netchan.message.cursize <= SRV_REF_BYTES) {
            memcpy(srv_bytes + srv_used, view->netchan.message.data, view->netchan.message.cursize);
            srv_snaps[srv_num_snaps++] = (__typeof__(srv_snaps[0])){ srv_used, view->netchan.message.cursize, p, v };
            srv_used += view->netchan.message.cursize;
        }
        SZ_Clear(&view->netchan.message);
    }
}

/* Run the game. The recorder opens its file in the frame its taps first see data and writes views from the next one,
 * so the test's views start in the frame after recording began. Player 0's questions are counted from then on, the
 * test's own builds left out; `edicts` counts the entities one build of player 0's snapshot asks about (3-11 in use). */
static void srv_play(uint32_t *sees, uint32_t *customs, uint32_t *edicts) {
    *sees = *customs = *edicts = 0;
    FOR_LOOP(t, SRV_TICKS) {
        bool const was = SV_ReplayRecording();
        srv_sees = srv_customs = 0;
        SV_Frame(FRAMETIME);
        if (!was) continue;
        *sees += srv_sees, *customs += srv_customs, *edicts += SRV_EDICTS - 4u + srv_edicts[8].inuse;
        FOR_LOOP(p, 2) srv_build_refs(p);
    }
}

/* Every snapshot record of the replay equals the test's snapshot of the same perspective and view, in order. */
static void srv_expect_replay_matches(void) {
    replay_t rp;
    PATHSTR dir, path;
    uint32_t next[2][REPLAY_NUM_VIEWS] = { { 0 } }, matched = 0;
    FS_UserPath(BZ_REPLAY_DIR, dir, sizeof(dir));
    T_ASSERT(snprintf(path, sizeof(path), "%s/%s", dir, BZ_REPLAY_LAST) < (int)sizeof(path));
    T_ASSERT(Replay_Load(&rp, path));
    T_EQ(rp.header.num_perspectives, 2u);
    FOR_LOOP(p, 2) T_EQ(rp.header.perspectives[p].player, p);
    FOR_EACH_ARRAY(replayEntry_t, e, rp.entries) {
        uint32_t k;
        if (e->type != REPLAY_REC_FRAME && e->type != REPLAY_REC_KEYFRAME) continue;
        T_ASSERT(e->perspective < 2 && e->view < REPLAY_NUM_VIEWS);
        if (e->perspective >= 2 || e->view >= REPLAY_NUM_VIEWS) break;
        k = next[e->perspective][e->view];
        while (k < srv_num_snaps && (srv_snaps[k].persp != e->perspective || srv_snaps[k].view != e->view)) k++;
        T_ASSERT(k < srv_num_snaps);
        if (k >= srv_num_snaps) break;
        next[e->perspective][e->view] = k + 1;
        T_EQ(e->size, srv_snaps[k].size);
        T_ASSERT(e->size == srv_snaps[k].size && !memcmp(rp.data + e->offset, srv_bytes + srv_snaps[k].offset, e->size));
        matched++;
    }
    T_EQ(matched, srv_num_snaps); /* each snapshot the test built is in the replay, none missing, none extra */
    Replay_Free(&rp);
    SAFE_DELETE(srv_bytes, MemFree);
}

/* The views are what fresh builds of them were, frozen scenery included: player 0's own snapshots froze scenery 6 at
 * the frame of their first build, two frames before the recorder's views began, so a view that copied the player's
 * snapshot would carry another frame. They ask the game nothing the player's own snapshot asked: player 0's own
 * snapshot tests each entity once a frame, and its views customize only what the full view adds (entities 4 and 5). */
TEST(server_replay, views_are_fresh_builds_and_reuse_the_players_own_snapshot) {
    uint32_t sees, customs, edicts;
    srv_setup(false);
    srv_play(&sees, &customs, &edicts);
    T_ASSERT(SV_ReplayRecording());
    srv_teardown();
    srv_expect_replay_matches();
    /* Before #1269 the fog view asked visibility of every entity again and customized what the player's snapshot had,
     * and the full view customized all it showed: 2 * edicts and 3 * (edicts - 1). The player's snapshot customizes
     * all but entity 4, the full view entity 4 alone. */
    T_EQ(sees, edicts);
    T_EQ(customs, edicts);
}

/* Player 0 does not see entity 3 walk and is shown where it last saw it (WC3's buildings in the fog, #3249). */
static bool srv_recall(uint32_t player, edict_t const *ent, entityState_t *state) {
    if (player != 0 || ent->s.number != 3) return false;
    *state = (entityState_t){ .number = 3, .model = 40, .origin = { -50, 0, 0 } };
    return true;
}
static uint32_t srv_shown_model(client_t const *view, uint32_t number) {
    clientFrame_t const *frame = &view->frames[(view->built_frames - 1) & UPDATE_MASK];
    FOR_LOOP(i, frame->num_entities) {
        entityState_t const *state = &svs.client_entities[(frame->first_entity + i) % svs.num_client_entities];
        if (state->number == number) return state->model;
    }
    return 0;
}

/* What a player only remembers is in its own snapshots and in the replay's fog view. The full view shows the entity as
 * it is, so it takes neither the state nor the answer from the player's snapshot and customizes it itself. */
TEST(server_replay, the_full_view_shows_what_the_player_only_remembers) {
    uint32_t sees, customs, edicts;
    srv_setup(false);
    srv_ge.RecallEntity = srv_recall;
    srv_play(&sees, &customs, &edicts);
    T_ASSERT(SV_ReplayRecording());
    T_EQ(srv_shown_model(&svs.clients[0], 3), 40u);
    T_EQ(srv_shown_model(&svs.clients[1], 3), 3u);
    FOR_LOOP(v, REPLAY_NUM_VIEWS) T_EQ(srv_shown_model(srv_refs[0].view[v], 3), v == REPLAY_VIEW_FULL ? 3u : 40u);
    srv_teardown();
    srv_expect_replay_matches();
    T_EQ(sees, edicts);
    T_EQ(customs, edicts); /* the player's snapshot all but 3 and 4, the full view those two */
}

/* A shared seat builds each machine's snapshot in that machine's view (camera, selection); the recorder's views show
 * the player as it rests, outside every view, so they cannot reuse either machine's snapshot and build afresh. */
TEST(server_replay, views_of_a_shared_seat_are_built_at_rest) {
    uint32_t sees, customs, edicts;
    srv_setup(true);
    srv_play(&sees, &customs, &edicts);
    srv_teardown();
    srv_expect_replay_matches();
    T_EQ(sees, 3u * edicts); /* each machine's snapshot, then the fog view's own build */
}
