/*
 * test_map_launch_lan_loss.c - a UDP guest joins a lobby, its game starts (#2997), is played (#3308, #3057) and ends
 * (#3240), with packets lost on the way (docs/architecture/lossy-start.md). The host and the guest are the real server,
 * game and client of one process, talking over two UDP sockets on 127.0.0.1; a packet hook counts every datagram of both
 * directions and drops the ones a run names. The renderer is a stand-in that draws nothing.
 */
#include "client/client.h"
#include "client/cl_input_local.h"
#include "server/server.h"
#include "shared/test.h"

/* The game's side: game/tests/t_score_guest_leaves.c, t_lan_hooks.c. */
void G_TestEndLanGame(void);
void G_TestLanWorld(void);
uint32_t G_TestLanUnit(uint32_t player);
uint32_t G_TestLanOrders(uint32_t number, vec2_t *points, uint32_t max);

#define LAL_SETTLE_STEPS 30 // steps (1.5 s) after which all a click causes is over, with one packet of it lost
#define LAL_ORDERS 10     // orders given one behind the other; a unit keeps up to 16
#define LAL_END_STEPS 60 // steps (3 s) for the score screen to come and for the guest to leave; far below the 10 s after
                          // which a guest gives a silent host up, which would hide a lost goodbye
#define LAL_MAP "Maps/Transport.w3m"
#define LAL_STEP 50       // milliseconds; one client frame and one server frame, half a game tick
#define LAL_JOIN_STEPS 400 // steps (20 s of simulated time); a lossless join takes about ten
#define LAL_START_STEPS 1200 // steps (60 s); a lossless start takes a few dozen
#define LAL_AFTER_STEPS 100 // steps (5 s) played on before the guest's state is compared with the host's
#define LAL_MAX_PACKETS 4096 // datagrams of one run whose direction is kept

/* What one run loses, and what went over the wire. */
static struct {
    uint32_t drop;     /* the datagram to lose, from 1; 0 for none */
    uint32_t percent;  /* chance of losing each datagram of the start, beside drop */
    uint32_t seed;
    uint32_t count;
    bool open;         /* counting: closed once the guest is in */
    bool sent;         /* a datagram is on its way */
    uint8_t from[LAL_MAX_PACKETS]; /* NETSOURCE of datagram i + 1 */
    char lost[80];     /* what the dropped datagram was, for the failure's message */
} lal;

static uint32_t lal_random(void) { return (lal.seed = lal.seed * 1103515245u + 12345u) >> 16; }

static void lal_hook(NETSOURCE netsrc, int length, void const *data, netadr_t to) {
    if (to.type == NA_IP && lal.open) {
        uint32_t const number = ++lal.count;
        bool const oob = length >= 4 && !memcmp(data, "\xff\xff\xff\xff", 4);
        if (number <= LAL_MAX_PACKETS) lal.from[number - 1] = (uint8_t)netsrc;
        if (number == lal.drop)
            snprintf(lal.lost, sizeof(lal.lost), "%s %s, %d bytes", netsrc == NS_SERVER ? "host" : "guest",
                     oob ? "out of band" : "sequenced", length);
        if (number == lal.drop || (lal.percent && lal_random() % 100 < lal.percent)) return;
    }
    lal.sent |= to.type == NA_IP;
    NET_SetPacketHook(NULL);
    NET_SendPacket(netsrc, length, data, to);
    NET_SetPacketHook(lal_hook);
}

/* A renderer that holds nothing: the guest registers its media against it as it does against the real one. */
static int lal_model, lal_texture, lal_font;
static void lal_name(cstring_t name) { (void)name; }
static model_t *lal_load_model(cstring_t name) { (void)name; return (model_t *)&lal_model; }
static texture_t *lal_load_texture(cstring_t name) { (void)name; return (texture_t *)&lal_texture; }
static font_t *lal_load_font(cstring_t name, uint32_t size) { (void)name, (void)size; return (font_t *)&lal_font; }
static void lal_free_model(model_t *model) { (void)model; }
static void lal_free_texture(texture_t *texture) { (void)texture; }
static size2_t lal_window(void) { return (size2_t){ 1024, 768 }; }
static bool lal_grab_window(void) { return false; }
static float lal_height(float x, float y) { (void)x, (void)y; return 0; }
static void lal_void(void) { }
static void lal_grab(bool grab) { (void)grab; }
static void lal_scene(rect_t const *scene) { (void)scene; }
static rect_t lal_scene_rect(void) { return (rect_t){ 0, 0, 1, 1 }; }
static size2_t lal_texture_size(texture_t const *texture) { (void)texture; return (size2_t){ 64, 64 }; }
static vec2_t lal_text_size(drawText_t const *text) { (void)text; return (vec2_t){ 0, 0 }; }
static void lal_kerning(kernPair_t const *pairs, uint32_t count) { (void)pairs, (void)count; }
static void lal_fallbacks(cstring_t const *files, uint32_t count) { (void)files, (void)count; }
static void lal_steps(uint32_t size) { (void)size; }
static bool lal_model_info(model_t *model, modelInfo_t *info) { (void)model; memset(info, 0, sizeof(*info)); return false; }

static void lal_lobby(lobbyState_t const *state) { (void)state; }

static void lal_renderer(void) {
    menu.UpdateLobbySetup = lal_lobby; /* a dedicated server loads no menu */
    menu.Init = menu.Shutdown = lal_void;
    memset(&re, 0, sizeof(re));
    re.RegisterMap = re.SetAssetScope = lal_name;
    re.LoadModel = lal_load_model, re.LoadTexture = lal_load_texture, re.LoadFont = lal_load_font;
    re.ReleaseModel = lal_free_model, re.ReleaseTexture = lal_free_texture;
    re.GetWindowSize = lal_window, re.GetHeightAtPoint = re.GetCameraHeightAtPoint = lal_height;
    re.CameraUsesTerrainHeight = lal_grab_window, re.StopAllTerrainDeformations = lal_void;
    re.GetModelInfo = lal_model_info, re.SetMouseGrab = lal_grab, re.WindowChanged = lal_void;
    re.SetUIScene = lal_scene, re.GetUISceneRect = lal_scene_rect, re.GetTextureSize = lal_texture_size;
    re.GetTextSize = lal_text_size, re.SetKernPairs = lal_kerning, re.SetFontFallbacks = lal_fallbacks;
    re.SetTextStepReference = lal_steps;
}

/* Linux has a datagram to 127.0.0.1 ready for its reader when sendto returns, macOS some 10 to 120 microseconds later. */
static void lal_arrive(void) {
#ifdef __APPLE__
    if (lal.sent) SDL_Delay(1);
#endif
    lal.sent = false;
}

static void lal_step(void) {
    SV_Frame(LAL_STEP);
    lal_arrive();
    CL_FramePrepare(LAL_STEP);
    lal_arrive();
}

static client_t *lal_guest(void) {
    FOR_LOOP(i, svs.num_clients)
        if (svs.clients[i].state >= cs_connected && svs.clients[i].netchan.remote_address.type == NA_IP) return &svs.clients[i];
    return NULL;
}

static bool lal_in_game(void) {
    client_t const *guest = lal_guest();
    return cls.state == ca_active && cl.frame.valid && cl.refresh_prepped && guest && guest->state == cs_spawned;
}

/* Every string of the host's table the guest holds another text of, and how many there are. The client splits the
 * entity names' records in place (entity_name_pool_decode), so those are compared as it keeps them. */
static uint32_t lal_wrong_strings(void) {
    uint32_t wrong = 0;
    FOR_LOOP(i, MAX_CONFIGSTRINGS) {
        PATHSTR want;
        if (i == CS_STATUSBAR || !*sv.configstrings[i]) continue;
        memset(want, 0, sizeof(want));
        strlcpy(want, SV_ConfigStringValue(i), sizeof(want));
        bool const names = i >= CS_GENERAL && i < CS_GENERAL + CS_MAX_NAMES / ENT_NAMES_PER_CS;
        if (names) entity_name_pool_decode(want);
        if (names ? !memcmp(cl.configstrings[i], want, ENT_NAME_SLOT_SIZE * ENT_NAMES_PER_CS) : !strcmp(cl.configstrings[i], want))
            continue;
        if (!wrong++) fprintf(stderr, "lan loss: configstring %u is \"%s\", not \"%s\"\n", (unsigned)i,
                              cl.configstrings[i], SV_ConfigStringValue(i));
    }
    return wrong;
}

static uint32_t lal_layers(void) {
    uint32_t layers = 0;
    FOR_LOOP(i, MAX_LAYOUT_LAYERS) layers |= cl.layout[i] ? 1u << i : 0;
    return layers;
}

static unsigned short lal_port(void) {
    char text[16];
    for (unsigned short p = 28300; p < 28360; p++) { /* clear of cl_main.c's and test_server_net.c's ports */
        snprintf(text, sizeof(text), "%u", (unsigned)p);
        Cvar_Set("game_port", text);
        NET_ConfigSource(NS_SERVER, true);
        if (NET_IsConfigured(NS_SERVER)) return p;
    }
    return 0;
}

/* One join and one start. Returns how far it came: 0 the lobby never had the guest with its map, 1 the game started
 * without it, 2 the guest plays. */
static int lal_run(unsigned short port) {
    lobbySlot_t slot = { .visible = true, .handicap = 100, .client = MAX_CLIENTS, .type = LOBBY_SLOT_OPEN,
                         .race = kPlayerRaceHuman, .difficulty = 1, .name = "Open" };
    int reached = 0;

    lal.count = 0, lal.lost[0] = '\0', lal.open = true;
    NET_SetPacketHook(lal_hook);
    NET_ConfigSource(NS_SERVER, true);
    CL_Connect("127.0.0.1", port); /* first: connecting to a host ends a server of this process */
    SV_StartLobby(LAL_MAP);
    FOR_LOOP(i, svs.num_clients) SV_DropClient(&svs.clients[i]); /* this process's client is the guest, not the host's own */
    NET_ClearLoopPackets(NS_CLIENT);
    NET_ClearLoopPackets(NS_SERVER);
    SV_LobbySetConfig(2, 4, "Loss");
    FOR_LOOP(i, 4) {
        slot.map_player = slot.team = slot.color = i;
        SV_LobbySetSlot(i, &slot);
        slot.type = LOBBY_SLOT_CLOSED;
    }
    FOR_LOOP(i, LAL_JOIN_STEPS) {
        lal_step();
        client_t const *guest = lal_guest();
        if (guest && guest->map_ready_path[0] && SV_LobbyMapsReady()) { reached = 1; break; }
    }
    if (reached) {
        SV_Map(LAL_MAP);
        FOR_LOOP(i, LAL_START_STEPS) {
            lal_step();
            if (lal_in_game()) { reached = 2; break; }
        }
    }
    lal.open = false;
    if (reached == 2) FOR_LOOP(i, LAL_AFTER_STEPS) lal_step();
    return reached;
}

static void lal_leave(void) {
    SV_Shutdown();
    FOR_LOOP(i, 4) CL_FramePrepare(LAL_STEP); /* hears svc_disconnect and is back in the menu */
    NET_SetPacketHook(NULL);
    cls.state = ca_disconnected;
}

/* Lose each datagram of the join and the start in turn, whichever side sent it: the guest gets in every time, with
 * the strings, the HUD layers and the loading screen it gets without a loss. */
TEST(process_map_launch, lan_start_survives_the_loss_of_any_one_packet) {
    lal_renderer();
    CL_ClearState();
    NET_Config(false);
    unsigned short const port = lal_port();
    T_ASSERT(port);
    NET_ConfigSource(NS_CLIENT, true);

    lal.drop = lal.percent = 0;
    T_EQ(lal_run(port), 2);
    T_EQ(lal_wrong_strings(), 0);
    uint32_t const packets = MIN(lal.count, LAL_MAX_PACKETS), layers = lal_layers();
    uint32_t sent[2] = { 0 };
    FOR_LOOP(i, packets) sent[lal.from[i] == NS_SERVER]++;
    T_ASSERT(sent[0] > 5 && sent[1] > 5 && layers);
    lal_leave();

    uint32_t stuck = 0;
    for (lal.drop = 1; lal.drop <= packets; lal.drop++) {
        int const reached = lal_run(port);
        uint32_t const wrong = reached == 2 ? lal_wrong_strings() : 0, missing = layers & ~lal_layers();
        if (reached != 2 || wrong || missing) {
            stuck++;
            fprintf(stderr, "lan loss: packet %u of %u lost (%s): reached %d, %u wrong strings, missing layers %x\n",
                    (unsigned)lal.drop, (unsigned)packets, lal.lost, reached, (unsigned)wrong, (unsigned)missing);
        }
        lal_leave();
    }
    T_EQ(stuck, 0);
    fprintf(stderr, "lan loss: %u packets, %u of the guest and %u of the host, each lost once\n", (unsigned)packets,
            (unsigned)sent[0], (unsigned)sent[1]);
}

/* The score screen's window as the game writes it, without its frames: the fixture data has no score screen. */
static void lal_send_scores(void) {
    SZ_Clear(&sv.multicast);
    MSG_WriteByte(&sv.multicast, svc_window); MSG_WriteByte(&sv.multicast, UI_WINDOW_OPEN);
    MSG_WriteLong(&sv.multicast, 9); MSG_WriteLong(&sv.multicast, 109);
    MSG_WriteLong(&sv.multicast, UI_WINDOW_MODAL | UI_WINDOW_PRESENTATION | UI_WINDOW_NO_PAUSE);
    MSG_WriteLong(&sv.multicast, 0); MSG_WriteShort(&sv.multicast, 0);
    MSG_WriteLong(&sv.multicast, 1); MSG_WriteByte(&sv.multicast, 0);
    PF_Unicast(lal_guest()->edict);
}

/* The started game ends with its score screen and the guest presses OK. Returns how far the guest came: 0 it never saw
 * the score screen, 1 its OK did not take it out, 2 it is out of the game. */
static int lal_end(void) {
    int reached = 0;
    lal.count = 0, lal.lost[0] = '\0', lal.open = true;
    G_TestEndLanGame();
    lal_send_scores();
    for (int i = 0; i < LAL_END_STEPS && !reached; i++) {
        lal_step();
        if (CL_WindowPresentationActive()) reached = 1;
    }
    if (reached) {
        Cmd_ForwardToServer("scorescreen_continue"); /* what the window sends once OK has faded to black */
        for (int i = 0; i < LAL_END_STEPS && reached == 1; i++) {
            lal_step();
            if (cls.state == ca_disconnected) reached = 2;
        }
    }
    lal.open = false;
    return reached;
}

/* Lose each datagram of a game's end in turn. The score screen, the guest's OK and the host's goodbye each went out
 * once, so one lost packet left a guest without its scores, or on black until it gave the host up (#3240). */
TEST(process_map_launch, lan_end_survives_the_loss_of_any_one_packet) {
    lal_renderer();
    CL_ClearState();
    NET_Config(false);
    unsigned short const port = lal_port();
    T_ASSERT(port);
    NET_ConfigSource(NS_CLIENT, true);
    Cvar_Set("sv_replay", "0"); /* the replay's offer and receipt, always resent, would take the others along */

    uint32_t stuck = 0, packets = 1;
    for (uint32_t lost = 0; lost <= packets; lost++) {
        lal.drop = lal.percent = 0;
        T_EQ(lal_run(port), 2);
        lal.drop = lost;
        int const reached = lal_end();
        if (!lost) {
            packets = MIN(lal.count, LAL_MAX_PACKETS);
            T_EQ(reached, 2);
            T_ASSERT(packets > 3);
        } else if (reached != 2) {
            stuck++;
            fprintf(stderr, "lan loss: packet %u of %u of the end lost (%s): reached %d\n", (unsigned)lost,
                    (unsigned)packets, lal.lost, reached);
        }
        lal_leave();
    }
    T_EQ(stuck, 0);
    Cvar_Set("sv_replay", "1");
}

/* Several losses in one start, as a bad Wi-Fi link has them. */
TEST(process_map_launch, lan_start_survives_a_link_that_loses_a_tenth) {
    lal_renderer();
    CL_ClearState();
    NET_Config(false);
    unsigned short const port = lal_port();
    T_ASSERT(port);
    NET_ConfigSource(NS_CLIENT, true);
    lal.drop = 0, lal.percent = 10;
    FOR_LOOP(i, 20) {
        lal.seed = 2997 + i;
        int const reached = lal_run(port);
        T_EQ(reached, 2);
        if (reached == 2) T_EQ(lal_wrong_strings(), 0);
        lal_leave();
    }
}

/* A game the guest plays, without a loss so far and without a replay, whose reliable messages would take the others
 * along. It is player 0 and has a Footman, as player 1 has. */
static void lal_play(void) {
    lal_renderer();
    G_TestLanWorld();
    CL_ClearState();
    NET_Config(false);
    unsigned short const port = lal_port();
    T_ASSERT(port);
    NET_ConfigSource(NS_CLIENT, true);
    Cvar_Set("sv_replay", "0");
    lal.drop = lal.percent = 0;
    T_EQ(lal_run(port), 2);
    T_ASSERT(G_TestLanUnit(0) && G_TestLanUnit(1));
}

static void lal_played(void) {
    lal_leave();
    Cvar_Set("sv_replay", "1");
}

/* Play on, losing what lal names of the datagrams from here on. */
static void lal_lossy_steps(uint32_t steps) {
    lal.count = 0, lal.lost[0] = '\0', lal.open = true;
    FOR_LOOP(i, steps) lal_step();
    lal.open = false;
}

/* The guest clicks a unit, and right-clicks the ground as its input writes it (cl_input.c). */
static void lal_select(uint32_t unit) { CL_ApplySelectionCandidates(&unit, 1); }
static void lal_order(int x, int y, cstring_t held) {
    MSG_WriteByte(&cls.netchan.message, clc_stringcmd);
    SZ_Printf(&cls.netchan.message, "smartpoint %d %d%s", x, y, held);
}

/* An order was sent once: with its packet lost the unit stood still, and nothing told the player (#3308). Lose each
 * datagram after a click in turn. The goals are far apart, so the unit is on its way whenever it is asked. */
TEST(process_map_launch, lan_order_survives_the_loss_of_any_one_packet) {
    uint32_t gone = 0, packets = 1;
    vec2_t goal = { 0 };
    lal_play();
    uint32_t const unit = G_TestLanUnit(0);
    lal_select(unit);
    lal_lossy_steps(LAL_SETTLE_STEPS);
    for (uint32_t lost = 0; lost <= packets; lost++) {
        int const x = -600 + 8 * (int)lost, y = lost & 1 ? 1200 : -1200;
        lal.drop = lost;
        lal_order(x, y, "");
        lal_lossy_steps(LAL_SETTLE_STEPS);
        bool const there = G_TestLanOrders(unit, &goal, 1) == 1 && fabsf(goal.x - x) < 1 && fabsf(goal.y - y) < 1;
        if (!lost) {
            packets = lal.count;
            T_ASSERT(there); T_ASSERT(packets > LAL_SETTLE_STEPS / 2);
        } else if (!there) {
            gone++;
            fprintf(stderr, "lan loss: packet %u of %u after an order lost (%s): no order to %d %d\n", (unsigned)lost,
                    (unsigned)packets, lal.lost, x, y);
        }
    }
    T_EQ(gone, 0);
    lal_played();
}

/* Orders that pile up behind a lost packet arrive at once, and the unit carries them out in the order they were given. */
TEST(process_map_launch, lan_orders_keep_their_order_on_a_link_that_loses_a_fifth) {
    vec2_t goals[LAL_ORDERS + 1];
    lal_play();
    uint32_t const unit = G_TestLanUnit(0);
    lal_select(unit);
    lal_lossy_steps(LAL_SETTLE_STEPS);
    FOR_LOOP(run, 10) {
        int const y = run & 1 ? 1200 : -1200;
        uint32_t right = 0;
        lal.seed = 3308 + run, lal.percent = 20;
        FOR_LOOP(i, LAL_ORDERS) {
            lal_order(-600 + 100 * (int)i, y, i ? " queue" : "");
            lal_lossy_steps(2);
        }
        lal_lossy_steps(LAL_SETTLE_STEPS);
        lal.percent = 0;
        lal_lossy_steps(LAL_SETTLE_STEPS / 2);
        T_EQ(G_TestLanOrders(unit, goals, LAL_ORDERS + 1), LAL_ORDERS);
        FOR_LOOP(i, LAL_ORDERS) right += fabsf(goals[i].x - (-600 + 100 * (int)i)) < 1 && fabsf(goals[i].y - y) < 1;
        T_EQ(right, LAL_ORDERS);
    }
    lal_played();
}

/* What the guest shows in a layer, as a number to compare; 0 for nothing. */
static uint32_t lal_sum(uint32_t layer) {
    uint8_t const *data = cl.layout[layer];
    uint32_t sum = 2166136261u, size = 0;
    if (!data) return 0;
    memcpy(&size, data, sizeof(size));
    FOR_LOOP(i, size) sum = (sum ^ data[sizeof(size) + i]) * 16777619u;
    return sum;
}

/* The layers of `watched` in which the guest shows something else than `want`. */
static uint32_t lal_stale(uint32_t watched, uint32_t const *want) {
    uint32_t stale = 0;
    FOR_LOOP(i, MAX_LAYOUT_LAYERS) stale |= watched & (1u << i) && lal_sum(i) != want[i] ? 1u << i : 0;
    return stale;
}

/* The HUD of the unit a guest selects was sent once too: with a packet lost it kept the command card or the portrait of
 * the unit before, until the game had a reason to change them (#3057). Lose each datagram after a click in turn. Watched
 * are the layers the click changes, which are the same each time the unit is selected; the info panel of both Footmen
 * reads the same. */
TEST(process_map_launch, lan_hud_survives_the_loss_of_any_one_packet) {
    uint32_t sums[2][2][MAX_LAYOUT_LAYERS], watched = 0, wrong = 0, packets = 1;
    lal_play();
    uint32_t const units[2] = { G_TestLanUnit(1), G_TestLanUnit(0) }; /* the other player's has no command card */
    FOR_LOOP(round, 2) FOR_LOOP(i, 2) {
        lal_select(units[i]);
        lal_lossy_steps(LAL_SETTLE_STEPS);
        FOR_LOOP(layer, MAX_LAYOUT_LAYERS) sums[round][i][layer] = lal_sum(layer);
    }
    FOR_LOOP(i, MAX_LAYOUT_LAYERS)
        if (sums[0][0][i] == sums[1][0][i] && sums[0][1][i] == sums[1][1][i] && sums[0][0][i] != sums[0][1][i])
            watched |= 1u << i;
    T_ASSERT(watched & (1u << LAYER_COMMANDBAR)); T_ASSERT(watched & (1u << LAYER_PORTRAIT));
    for (uint32_t lost = 0; lost <= packets; lost++) {
        lal.drop = 0;
        lal_select(units[0]);
        lal_lossy_steps(LAL_SETTLE_STEPS);
        T_EQ(lal_stale(watched, sums[0][0]), 0);
        lal.drop = lost;
        lal_select(units[1]);
        lal_lossy_steps(LAL_SETTLE_STEPS);
        uint32_t const stale = lal_stale(watched, sums[0][1]);
        if (!lost) packets = lal.count;
        if (!stale) continue;
        wrong++;
        fprintf(stderr, "lan loss: packet %u of %u after a click on a unit lost (%s): layers %x of %x are the old ones\n",
                (unsigned)lost, (unsigned)packets, lal.lost, (unsigned)stale, (unsigned)watched);
    }
    T_EQ(wrong, 0);

    /* Nothing lost: the guest has the whole HUD of its click as soon as the host has read it, in one packet. */
    lal.drop = 0;
    lal_select(units[0]);
    lal_lossy_steps(2);
    T_EQ(lal_stale(watched, sums[0][0]), 0);
    T_ASSERT(lal.count <= 4); /* the click, the answer, at most a snapshot and what acknowledges it */
    lal_played();
}
