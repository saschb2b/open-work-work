/* test_server_replay_computer.c — a computer player's perspective in the replay (issue #638,
 * docs/architecture/replays.md). A lobby game of one client and one computer runs through the real server frame
 * (SV_Frame); the recorder adds a perspective for the computer, its snapshots built through the fog test a client's
 * are, and records what the game sends the computer's edict, which no client plays. Seeked, it shows what the
 * computer saw and hides what it could not see, with the computer's camera and its own messages. */
#include <string.h>

#include "test.h"
#include "common/shared.h"
#include "../../../common/net.h"
#include "server/server.h"

void test_client_stubs_clear_cvars(void);

#define SRC_EDICTS 8      // edicts: 0 world, 1 client's player, 2 computer's, 3 its scout, 4 client's scout, 5 walker
#define SRC_WALK 10.0f    // world units the walker moves per server frame
#define SRC_TICKS 160     // server frames run: keyframes at 0.3 s, 10.3 s
#define SRC_LATE_FRAME 60 // the server frame in which a model is registered mid-game
#define SRC_CAMERA 1000.0f // world units; where the computer's camera looks (its start location)

/* What a client holds after parsing one perspective's records. */
typedef struct {
    entityState_t ent[SRC_EDICTS], base[SRC_EDICTS];
    bool live[SRC_EDICTS];
    player_t ps;
    uint32_t bad, frames, fog, consoles, panels, west, east;
    char print[64], late[64];   /* the last console line; the configstring registered mid-game */
} srcWorld_t;

static edict_t src_edicts[SRC_EDICTS];
static gameClient_t src_human, src_cpu;
static struct game_export src_ge;
static bool src_recorded;        /* the game was told the recorder watches the computer */
static uint32_t src_record_calls;

static void src_parse(srcWorld_t *w, uint8_t const *data, uint32_t size) {
    sizeBuf_t msg = { .data = (uint8_t *)data, .maxsize = size, .cursize = size };
    uint32_t bits;
    int op, n;
    while (msg.readcount < msg.cursize && (op = MSG_ReadByte(&msg)) > 0) {
        switch (op) {
        case svc_nop: break;
        case svc_layout:
            n = MSG_ReadByte(&msg);
            if (n == LAYER_CONSOLE) w->consoles++;
            else if (n == LAYER_INFOPANEL) w->panels++;
            else w->bad = svc_layout;
            break;
        case svc_configstring:
            n = MSG_ReadShort(&msg);
            if (n == CS_MODELS + 5) snprintf(w->late, sizeof(w->late), "%s", MSG_ReadString2(&msg));
            else MSG_ReadString2(&msg);
            break;
        case svc_console_print:
            snprintf(w->print, sizeof(w->print), "%s", MSG_ReadString2(&msg));
            w->fog += !strncmp(w->print, "fog", 3);
            w->west += !strcmp(w->print, "west"), w->east += !strcmp(w->print, "east");
            break;
        case svc_spawnbaseline:
            n = MSG_ReadEntityBits(&msg, &bits), MSG_ReadDeltaEntity(&msg, &w->base[n], n, bits);
            break;
        case svc_loading_screen:
            MSG_ReadLong(&msg), MSG_ReadLong(&msg), n = MSG_ReadLong(&msg);
            msg.readcount += (uint32_t)MAX(n, 0);
            break;
        case svc_frame:
            MSG_ReadLong(&msg), MSG_ReadLong(&msg);
            if (MSG_ReadLong(&msg) == -1) memset(w->live, 0, sizeof(w->live));
            MSG_ReadShort(&msg); /* the test game's datagram: an empty header */
            w->frames++;
            break;
        case svc_playerinfo:
            n = MSG_ReadPlayerBits(&msg, &bits), MSG_ReadDeltaPlayerState(&msg, &w->ps, n, bits);
            break;
        case svc_packetentities:
            while ((n = MSG_ReadEntityBits(&msg, &bits)) || bits) {
                if (n >= SRC_EDICTS) { w->bad = 1000 + n; return; }
                if (bits & (1u << U_REMOVE)) { w->live[n] = false; continue; }
                entityState_t s = w->live[n] ? w->ent[n] : w->base[n];
                MSG_ReadDeltaEntity(&msg, &s, n, bits);
                w->ent[n] = s, w->live[n] = true;
            }
            break;
        default: w->bad = (uint32_t)op; return;
        }
    }
}

static void src_visit(replayEntry_t const *entry, uint8_t const *data, void *ctx) { src_parse(ctx, data, entry->size); }
static void src_hook(NETSOURCE netsrc, int length, void const *data, netadr_t to) {
    (void)netsrc, (void)length, (void)data, (void)to;
}

/* Fog: the computer's scout (3) only the computer sees, the client's (4) only the client; observers see both. */
static bool src_can_see(uint32_t player, edict_t const *ent) {
    return player >= MAX_PLAYERS || ((ent->s.number != 3 || player == 1) && (ent->s.number != 4 || player == 0));
}
/* The client sees the west, the computer the east; observers see both. */
static bool src_can_see_point(uint32_t player, vec3_t const *point) {
    return player >= MAX_PLAYERS || (player == 0) == (point->x < 0);
}
static void src_customize(uint32_t player, edict_t const *ent, entityState_t *state) {
    (void)player, (void)ent, (void)state;
}
static uint32_t src_datagram(edict_t *ent, uint8_t *data, uint32_t size) {
    (void)ent, (void)size;
    data[0] = data[1] = 0;
    return 2;
}
static cstring_t src_theme(cstring_t s) { return s; }
static void src_write_state(edict_t *ent) { (void)ent; } /* a STATE holds no state of the test game's own */
static edict_t *src_client_entity(uint32_t player) { return player == 1 ? &src_edicts[2] : &src_edicts[1]; }

static void src_print(edict_t *ent, cstring_t line) {
    MSG_WriteByte(&sv.multicast, svc_console_print);
    MSG_WriteString(&sv.multicast, line);
    PF_Unicast(ent);
}

/* As the game's fog does for a client: the whole plane when the recorder starts watching, then what changes. */
static void src_record_player(edict_t *ent, bool recorded) {
    T_ASSERT(ent == &src_edicts[2]);
    src_recorded = recorded, src_record_calls++;
    if (!recorded) return;
    src_print(ent, "fog full");
    /* Only sent at startup. Seeking past the next keyframe must restore it from STATE. */
    MSG_WriteByte(&sv.multicast, svc_layout);
    MSG_WriteByte(&sv.multicast, LAYER_CONSOLE);
    PF_Unicast(ent);
}

/* Something at a spot that only who sees it is told of, as an Earthquake's pulse (#2206). */
static void src_happen(cstring_t what, float x) {
    MSG_WriteByte(&sv.multicast, svc_console_print);
    MSG_WriteString(&sv.multicast, what);
    SV_Multicast(&MAKE(vec3_t, x, 0, 0), MULTICAST_PVS);
}

/* Every frame the walker walks, the client is told the frame, and the computer's fog changes (when it is watched);
 * the game also refreshes a HUD panel of the computer's, as it does its selection panels. */
static void src_run_frame(void) {
    char line[32];
    src_edicts[5].s.origin.x += SRC_WALK;
    src_happen("west", -900), src_happen("east", 900);
    snprintf(line, sizeof(line), "frame %u", sv.framenum);
    src_print(&src_edicts[1], line);
    snprintf(line, sizeof(line), "fog %u", sv.framenum);
    if (src_recorded) src_print(&src_edicts[2], line);
    MSG_WriteByte(&sv.multicast, svc_layout), MSG_WriteByte(&sv.multicast, LAYER_INFOPANEL), PF_Unicast(&src_edicts[2]);
    if (sv.framenum == SRC_LATE_FRAME) SV_SetConfigString(CS_MODELS + 5, "units\\late.mdx", 15);
}

static void src_setup(void) {
    test_client_stubs_clear_cvars();
    memset(&sv, 0, sizeof(sv)); memset(&svs, 0, sizeof(svs));
    memset(src_edicts, 0, sizeof(src_edicts));
    memset(&src_human, 0, sizeof(src_human)), memset(&src_cpu, 0, sizeof(src_cpu));
    src_recorded = false, src_record_calls = 0;
    SZ_Init(&sv.multicast, sv.multicast_buf, sizeof(sv.multicast_buf));
    src_ge = (struct game_export){ .max_clients = 2, .max_edicts = SRC_EDICTS, .edict_size = sizeof(edict_t),
                                   .edicts = src_edicts, .num_edicts = 6, .RunFrame = src_run_frame,
                                   .CanSeeEntity = src_can_see, .CanSeePoint = src_can_see_point,
                                   .CustomizeEntity = src_customize,
                                   .WriteClientDatagram = src_datagram, .GetThemeValue = src_theme,
                                   .ClientEntity = src_client_entity, .RecordPlayer = src_record_player,
                                   .WritePlayerState = src_write_state };
    ge = &src_ge;
    FOR_LOOP(i, 6) src_edicts[i] = (edict_t){ .inuse = i > 0, .s = { .number = i, .model = i > 2 ? i : 0 } };
    src_edicts[1].client = &src_human, src_edicts[2].client = &src_cpu;
    src_cpu.ps.number = 1, src_cpu.ps.vieworigin = (vec3_t){ SRC_CAMERA, SRC_CAMERA, 0 };
    src_edicts[3].s.origin = (vec3_t){ 900, 900, 0 };
    src_edicts[4].s.origin = (vec3_t){ -900, -900, 0 };
    svs.lobby = (lobbyState_t){ .active = true, .slot_count = 2, .map_name = "Two Players" };
    svs.lobby.slots[0] = (lobbySlot_t){ .visible = true, .occupied = true, .type = LOBBY_SLOT_HUMAN, .name = "Tester" };
    svs.lobby.slots[1] = (lobbySlot_t){ .visible = true, .type = LOBBY_SLOT_COMPUTER, .map_player = 1,
                                        .name = "Computer (Normal)" };
    svs.initialized = true, svs.num_clients = 1;
    svs.num_client_entities = MAX_PACKET_ENTITIES * 4;
    svs.client_entities = MemAlloc(sizeof(entityState_t) * svs.num_client_entities);
    strlcpy(sv.configstrings[CS_WORLD], "Maps/Computer.w3m", sizeof(sv.configstrings[CS_WORLD]));
    sv.state = ss_game, sv.loading_released = true;
    client_t *cl = &svs.clients[0];
    *cl = (client_t){ .state = cs_spawned, .lastframe = (uint32_t)-1, .edict = &src_edicts[1], .name = "Tester" };
    cl->netchan.remote_address.type = NA_LOOPBACK;
    SZ_Init(&cl->netchan.message, cl->netchan.message_buf, MAX_MSGLEN);
    NET_SetPacketHook(src_hook);
    SV_ReplayArm();
}

static void src_teardown(void) {
    SV_ReplayStop();
    NET_SetPacketHook(NULL);
    SAFE_DELETE(svs.client_entities, MemFree);
    memset(&sv, 0, sizeof(sv)); memset(&svs, 0, sizeof(svs));
    test_client_stubs_clear_cvars();
}

static cstring_t src_last_path(void) {
    static PATHSTR path;
    PATHSTR dir;
    FS_UserPath(BZ_REPLAY_DIR, dir, sizeof(dir));
    T_ASSERT(snprintf(path, sizeof(path), "%s/%s", dir, BZ_REPLAY_LAST) < (int)sizeof(path));
    return path;
}

TEST(server_replay_computer, a_computers_perspective_shows_what_it_saw_and_hides_what_it_could_not) {
    replay_t rp = { 0 };
    srcWorld_t w;
    src_setup();
    remove(src_last_path());
    FOR_LOOP(t, SRC_TICKS) SV_Frame(FRAMETIME);
    T_ASSERT(src_recorded);
    src_teardown();
    T_ASSERT(!src_recorded); /* the recording's end tells the game, so its fog no longer goes to the computer's edict */
    T_EQ(src_record_calls, 2u);

    T_ASSERT(Replay_Load(&rp, src_last_path()));
    T_EQ(rp.header.num_perspectives, 2u);
    T_EQ(rp.header.perspectives[0].flags, 0u);
    T_EQ(rp.header.perspectives[1].player, 1u);
    T_EQ(rp.header.perspectives[1].flags, (uint32_t)REPLAY_PERSPECTIVE_COMPUTER);
    T_STREQ(rp.header.perspectives[1].name, "Computer (Normal)");
    T_ASSERT(Replay_HasView(&rp.header, 0, REPLAY_VIEW_FULL));
    T_ASSERT(Replay_HasView(&rp.header, 1, REPLAY_VIEW_FOG));
    T_ASSERT(!Replay_HasView(&rp.header, 1, REPLAY_VIEW_FULL)); /* a computer's perspective has its fog view alone */
    FOR_EACH_ARRAY(replayEntry_t, e, rp.entries) T_ASSERT(e->perspective != 1 || e->view != REPLAY_VIEW_FULL);

    uint32_t const late = rp.header.start + rp.header.duration - 5 * FRAMETIME;
    memset(&w, 0, sizeof(w));
    T_ASSERT(Replay_Seek(&rp, 1, REPLAY_VIEW_FOG, late, src_visit, &w) > 0);
    T_EQ(w.bad, 0u);
    T_EQ(w.consoles, 1u);
    T_ASSERT(w.panels > 1);
    T_ASSERT(w.frames > 0);
    T_ASSERT(w.live[3]);  /* its own scout */
    T_ASSERT(!w.live[4]); /* the client's, which it could not see */
    T_ASSERT(w.live[5]);
    T_FEQ(w.ent[5].origin.x, SRC_WALK * (float)(late / FRAMETIME), 2 * SRC_WALK);
    T_FEQ(w.ps.vieworigin.x, SRC_CAMERA, 0.001f); /* the computer's camera, not the client's */
    T_EQ(w.ps.number, 1u);
    T_ASSERT(w.fog > 1);                   /* the whole plane and what changed since: what the game sent the computer */
    T_ASSERT(!strncmp(w.print, "fog", 3)); /* never the client's messages */
    T_STREQ(w.late, "units\\late.mdx");    /* a model registered after the computer began */
    T_ASSERT(w.east > 1 && !w.west);       /* and what happened where it had sight, nowhere else */

    memset(&w, 0, sizeof(w));
    Replay_Seek(&rp, 0, REPLAY_VIEW_FOG, late, src_visit, &w);
    T_EQ(w.bad, 0u);
    T_ASSERT(w.live[4] && !w.live[3]); /* the client's perspective keeps its own fog */
    T_ASSERT(w.west > 1 && !w.east);
    T_EQ(w.fog, 0u);
    T_EQ(w.consoles, 0u);
    T_EQ(w.panels, 0u);
    Replay_Free(&rp);
}

/* Without a lobby computer nothing is added, and with sv_replay 0 the game is never told to send a computer's fog. */
TEST(server_replay_computer, a_game_not_recorded_watches_no_computer) {
    src_setup();
    Cvar_Set("sv_replay", "0");
    SV_ReplayArm();
    FOR_LOOP(t, 20) SV_Frame(FRAMETIME);
    T_EQ(src_record_calls, 0u);
    src_teardown();
}
