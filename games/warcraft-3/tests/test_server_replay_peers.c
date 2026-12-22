/* test_server_replay_peers.c — what the other players show of their screens (common/peers.h) in a replay
 * (docs/architecture/replays.md). A game of two players runs through the real server frame while the recorder writes
 * it, and the real client plays the file back: a player's perspective holds the game datagrams its client got, so the
 * replay shows what that player saw at every time sought, with full vision too, and the other player's view shows
 * nothing. The client that plays it answers nothing, though the recorded state asks it for its pointer. A replay of
 * another protocol, as one from before this section, is refused before anything of it is parsed. */
#include <string.h>

#include "test.h"
#include "common/shared.h"
#include "../../../common/game_datagram.h"
#include "../../../common/net.h"
#include "../../../common/peers.h"
#include "../../../client/client.h"
#include "../../../client/cl_peers.h"
#include "../../../client/cl_replay.h"
#include "server/server.h"

void test_client_stubs_init(void);
void test_client_stubs_clear_cvars(void);
void test_client_stubs_set_cvar(cstring_t name, cstring_t value);
extern uint32_t test_client_realtime, test_scene_entities;
extern renderEntity_t test_scene_entity;
extern char test_console_message[MAX_CONSOLE_MESSAGE_LEN];

#define SRPL_EDICTS 4 // edicts of the test game: 0 world, 1-2 the players, 3 the unit player 1 has selected
#define SRPL_TICKS 130 // server frames played: the views' keyframes fall at 0.3 and 10.3 s of game time
#define SRPL_FROM 40 // server frame from which player 1 shows player 0 its plans, 4 s
#define SRPL_TO 115 // server frame from which it shows nothing again, 11.5 s: a keyframe lies between the two

/* What the replay's client shows of the other player. */
typedef struct {
    uint32_t pointers, ghosts, marks;
    float x, ghost_x; /* world units, the pointer on the minimap and the structure in the world */
} srplShown_t;

static edict_t srpl_edicts[SRPL_EDICTS];
static gameClient_t srpl_players[2];
static struct game_export srpl_ge;
static srplShown_t srpl_shown;

void FS_UserPath(cstring_t rel, string_t out, uint32_t out_size); /* test_server_replay.c: the tests' replay folder */
bool FS_CreateDirectoryPath(cstring_t dir);

static void srpl_hook(NETSOURCE netsrc, int length, void const *data, netadr_t to) { (void)netsrc, (void)length, (void)data, (void)to; }
static void srpl_run_frame(void) {}
static bool srpl_can_see(uint32_t player, edict_t const *ent) { (void)player, (void)ent; return true; }
static void srpl_customize(uint32_t player, edict_t const *ent, entityState_t *state) { (void)player, (void)ent, (void)state; }
static cstring_t srpl_theme(cstring_t s) { return s; }
static void srpl_write_state(edict_t *ent) { (void)ent; } /* a STATE holds no state of the test game's own */

/* The pointer moves on in every frame, with the structure it holds: a frame shown at the wrong time shows. */
static int16_t srpl_place(uint32_t frame) { return (int16_t)(frame * 10); }

/* Player 0 is shown player 1's pointer, the structure in its hand and its selection, in some of the frames. */
static uint32_t srpl_datagram(edict_t *ent, uint8_t *data, uint32_t size) {
    struct { uint16_t flags; peersHeader_t count; peerPointer_t pointer; peerGhost_t ghost; peerMark_t mark; } __attribute__((packed)) const all = {
        .flags = BZ_GAME_DATAGRAM_PEERS, .count = { .pointers = 1, .ghosts = 1, .marks = 1 },
        .pointer = { .id = 1, .color = 3, .alpha = 255, .x = srpl_place(sv.framenum) },
        .ghost = { .x = srpl_place(sv.framenum), .model = 1, .color = 3, .alpha = 140, .scale = 1 }, .mark = { .entity = 3, .color = 3 },
    };
    bool const shown = !ent->client->ps.number && sv.framenum >= SRPL_FROM && sv.framenum < SRPL_TO;
    (void)size;
    data[0] = data[1] = 0;
    if (shown) memcpy(data, &all, sizeof(all));
    return shown ? sizeof(all) : sizeof(all.flags);
}

static void srpl_replay_path(cstring_t name, string_t out, uint32_t size) {
    PATHSTR dir;
    FS_UserPath(BZ_REPLAY_DIR, dir, sizeof(dir));
    FS_CreateDirectoryPath(dir);
    T_ASSERT(snprintf(out, size, "%s/%s", dir, name) < (int)size);
}

/* Play the game and leave its recording as LastReplay.owr. The game asks player 0's client for its pointer all along. */
static void srpl_record(void) {
    PATHSTR last;
    test_client_stubs_clear_cvars();
    memset(&sv, 0, sizeof(sv)), memset(&svs, 0, sizeof(svs));
    memset(srpl_edicts, 0, sizeof(srpl_edicts)), memset(srpl_players, 0, sizeof(srpl_players));
    srpl_replay_path(BZ_REPLAY_LAST, last, sizeof(last)), remove(last);
    SZ_Init(&sv.multicast, sv.multicast_buf, sizeof(sv.multicast_buf));
    srpl_ge = (struct game_export){ .max_clients = 2, .max_edicts = SRPL_EDICTS, .edict_size = sizeof(edict_t),
                                    .edicts = srpl_edicts, .num_edicts = SRPL_EDICTS, .RunFrame = srpl_run_frame,
                                    .CanSeeEntity = srpl_can_see, .CustomizeEntity = srpl_customize,
                                    .WriteClientDatagram = srpl_datagram, .GetThemeValue = srpl_theme,
                                    .WritePlayerState = srpl_write_state };
    ge = &srpl_ge;
    FOR_LOOP(i, SRPL_EDICTS) srpl_edicts[i] = (edict_t){ .inuse = i > 0, .s = { .number = i, .model = i > 2 } };
    FOR_LOOP(p, 2) srpl_edicts[1 + p].client = &srpl_players[p], srpl_players[p].ps.number = p;
    srpl_players[0].ps.stats[UI_PLAYERSTAT_CURSOR_FLAGS] = CURSOR_INPUT_REPORT;
    svs.initialized = true, svs.num_clients = 2, svs.num_client_entities = MAX_PACKET_ENTITIES * 4;
    svs.client_entities = MemAlloc(sizeof(entityState_t) * svs.num_client_entities);
    strlcpy(sv.configstrings[CS_WORLD], "Maps/Plans.w3m", sizeof(sv.configstrings[CS_WORLD]));
    sv.state = ss_game, sv.loading_released = true;
    FOR_LOOP(i, 2) {
        client_t *client = &svs.clients[i];
        *client = (client_t){ .state = cs_spawned, .lastframe = (uint32_t)-1, .edict = &srpl_edicts[1 + i], .playernum = i };
        client->netchan.remote_address.type = NA_LOOPBACK;
        SZ_Init(&client->netchan.message, client->netchan.message_buf, MAX_MSGLEN);
    }
    NET_SetPacketHook(srpl_hook); /* the players' own streams are not read here */
    SV_ReplayArm();
    FOR_LOOP(t, SRPL_TICKS) SV_Frame(FRAMETIME);
    T_ASSERT(SV_ReplayRecording());
    SV_ReplayStop();
    NET_SetPacketHook(NULL);
    MemFree(svs.client_entities);
    memset(&sv, 0, sizeof(sv)), memset(&svs, 0, sizeof(svs));
}

static color32_t srpl_team(uint32_t team) { return (color32_t){ (uint8_t)(team * 10), 100, 200, 255 }; }
static float srpl_height(float x, float y) { (void)x, (void)y; return 0; }
static bool srpl_map(vec2_t const *world, vec2_t *screen) { srpl_shown.pointers++, srpl_shown.x = world->x, *screen = *world; return true; }
static bool srpl_over_map(float x, float y, vec2_t *world) { *world = (vec2_t){ x, y }; return true; }

/* What is shown now, once the pointer has arrived at its newest sample. */
static srplShown_t srpl_show(void) {
    renderEntity_t entity = { .number = 3 };
    viewDef_t view = { .entities = &entity, .num_entities = 1 };
    test_client_realtime += 1000;
    test_scene_entities = 0, srpl_shown = (srplShown_t){ 0 };
    CL_DrawPeersMinimap(), CL_AddPeers(), CL_MarkPeers(&view);
    srpl_shown.ghosts = test_scene_entities, srpl_shown.marks = view.num_marks;
    if (srpl_shown.ghosts) srpl_shown.ghost_x = test_scene_entity.origin.x;
    return srpl_shown;
}

/* The replay stands at `frame` and shows what player 0 saw in it. */
static void srpl_expect(uint32_t frame) {
    uint32_t const count = frame >= SRPL_FROM && frame < SRPL_TO;
    srplShown_t const shown = srpl_show();
    T_EQ(cl.frame.serverframe, (int)frame);
    T_EQ(shown.pointers, count);
    T_EQ(shown.ghosts, count);
    T_EQ(shown.marks, count);
    if (count) T_FEQ(shown.x, srpl_place(frame), 0.001f);
    if (count) T_FEQ(shown.ghost_x, srpl_place(frame), 0.001f);
}

TEST(server_replay_peers, a_replay_shows_the_plans_its_player_saw) {
    static uint64_t handle; /* stands for the renderer's model of the structure */
    uint32_t const sought[] = { 5000, 10500, 5000, 12000, 11400, 2000 }; /* ms; on, back, and over both ends */

    test_client_stubs_init();
    srpl_record();
    re.TeamColor = srpl_team, re.GetHeightAtPoint = srpl_height, re.WorldToMinimap = srpl_map, re.TraceMinimap = srpl_over_map;
    SZ_Init(&cls.netchan.message, cls.netchan.message_buf, MAX_MSGLEN);
    T_ASSERT(CL_ReplayStart(NULL)); /* LastReplay.owr */
    T_EQ(cl_replay.rp.header.num_perspectives, 2);
    cl.models[1] = (model_t *)&handle, cl.refresh_prepped = true; /* the map is loaded */
    CL_ReplayFrame(16);
    T_EQ(srpl_show().pointers, 0); /* the game's first frames had none */
    FOR_LOOP(i, sizeof(sought) / sizeof(*sought)) {
        CL_ReplaySeek(sought[i]);
        srpl_expect(sought[i] / FRAMETIME);
    }
    CL_ReplaySeek((SRPL_TO - 2) * FRAMETIME);
    FOR_LOOP(i, 3) { /* played on, over the frame in which they end */
        CL_ReplayFrame(FRAMETIME);
        srpl_expect(SRPL_TO - 1 + i);
    }

    CL_ReplaySeek(5000);
    T_ASSERT(CL_ReplaySetView(0, REPLAY_VIEW_FULL)); /* more of the map, and the same of the other player */
    srpl_expect(50);
    T_ASSERT(cl.playerstate.stats[UI_PLAYERSTAT_CURSOR_FLAGS] & CURSOR_INPUT_REPORT);
    CL_ReportPointer();
    T_EQ(cls.netchan.message.cursize, 0); /* the game that asks is long over */
    T_ASSERT(CL_ReplaySetView(1, REPLAY_VIEW_FOG));
    srpl_show();
    T_EQ(cl.frame.serverframe, 50);
    T_EQ(srpl_shown.pointers + srpl_shown.ghosts + srpl_shown.marks, 0); /* player 1 was shown nothing */

    CL_ReplaySetView(0, REPLAY_VIEW_FOG);
    FOR_LOOP(on, 2) { /* the same place again, for somebody whose own boxes are off, then on */
        FOR_LOOP(i, 3) test_client_stubs_set_cvar(((cstring_t[]){ "cl_ally_cursors", "cl_ally_orders", "cl_ally_selections" })[i], on ? "1" : "0");
        CL_ReplaySeek(5000), srpl_show();
        T_EQ(cl.frame.serverframe, 50);
        T_EQ(srpl_shown.pointers + srpl_shown.ghosts + srpl_shown.marks, 3 * on);
    }
    CL_ReplayStop();
    CL_ReportPointer(); /* the same state in a game is answered */
    T_ASSERT(cls.netchan.message.cursize > 0);
    test_client_stubs_init();
}

/* A record holds a server's messages as they went out, and this build's parser reads one protocol: a replay of the
 * one before (81 had no such section) is refused as one of a later build is, and the player is told. */
TEST(server_replay_peers, a_replay_of_another_protocol_is_refused) {
    uint32_t const protocols[] = { BZ_PROTOCOL_VERSION - 1, BZ_PROTOCOL_VERSION + 1, BZ_PROTOCOL_VERSION };
    PATHSTR path;

    test_client_stubs_init();
    memset(&sv, 0, sizeof(sv)), memset(&svs, 0, sizeof(svs));
    srpl_replay_path("Protocol.owr", path, sizeof(path));
    FOR_LOOP(i, 3) {
        bool const plays = protocols[i] == BZ_PROTOCOL_VERSION;
        replayHeader_t hdr = { .version = BZ_REPLAY_VERSION, .protocol = protocols[i], .num_perspectives = 1 };
        replayWriter_t wr;
        replay_t rp;

        T_ASSERT(Replay_Create(&wr, path, &hdr));
        T_ASSERT(Replay_Close(&wr, &hdr));
        T_ASSERT(Replay_ReadHeader(path, &hdr)); /* what View Replay lists can still be told of it */
        T_EQ(hdr.protocol, protocols[i]);
        T_EQ(Replay_Load(&rp, path), plays);
        Replay_Free(&rp);
        test_console_message[0] = '\0';
        T_EQ(CL_ReplayStart("Protocol"), plays);
        T_EQ(CL_ReplayActive(), plays);
        T_EQ(strstr(test_console_message, "Cannot play the replay") != NULL, !plays);
        T_EQ(cls.state, plays ? ca_connected : ca_disconnected);
    }
    CL_ReplayStop();
    remove(path);
    test_client_stubs_init();
}
