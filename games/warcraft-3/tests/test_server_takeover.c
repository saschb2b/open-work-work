/* test_server_takeover.c — a guest's machine goes on with a LAN game whose host left or was lost (server/sv_takeover.c,
 * #2936, docs/architecture/host-migration.md). It loads the copy, calls the other players and waits for them. This
 * machine plays player 1 of the game that player 0 hosted. The last test has the whole way of a copy: from the host
 * (sv_handover.c) over the network to a guest's real client (client/cl_handover.c), and on from it there. */
#include <netinet/in.h>
#include <stdlib.h>
#include <sys/socket.h>
#include <unistd.h>

#include "test_server_handover.h"
#include "test_handover_stubs.h"
#include "test_xfer_link.h"

#define STO_ME 1 // this machine's player

static char sto_prepared[MAX_PATHLEN]; /* the map this machine's client was prepared for */
static void sto_before_map(cstring_t map) { snprintf(sto_prepared, sizeof(sto_prepared), "%s", map); }

/* A server port no other program has (#2780's test does the same). */
static bool sto_free_port(void) {
    struct sockaddr_in addr = { .sin_family = AF_INET, .sin_addr.s_addr = htonl(INADDR_ANY) };
    socklen_t len = sizeof(addr);
    char text[16];
    int const probe = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    bool const found = probe >= 0 && !bind(probe, (struct sockaddr *)&addr, sizeof(addr)) &&
                       !getsockname(probe, (struct sockaddr *)&addr, &len);
    if (probe >= 0) close(probe);
    snprintf(text, sizeof(text), "%u", (unsigned)ntohs(addr.sin_port));
    test_client_stubs_set_cvar("game_port", text);
    return found;
}

/* This machine's own client has loaded the map. */
static void sto_i_begin(void) {
    uint8_t buf[32];
    sizeBuf_t msg = { .data = buf, .maxsize = sizeof(buf) };
    MSG_WriteByte(&msg, clc_stringcmd), MSG_WriteString(&msg, "begin");
    SV_ParseClientMessage(&msg, &svs.clients[0]);
}

#define STO_TWO 0x7   // one bit each player who was in the game at the copy: the host, this machine's and guest 2
#define STO_THREE 0xf // and guest 3, whose slot was waiting for it otherwise

/* Goes on here with a copy of the game that names those players as playing. The host left on purpose, or was lost with
 * so many milliseconds played since the copy. */
static bool sto_take(uint32_t here, bool left, uint32_t lost) {
    hostCopy_t head = { .magic = BZ_HOST_COPY_MAGIC, .size = sizeof(head), .game = SHV_GAME, .host = 0, .speed = 1,
                        .time = 600000, .count = SHV_PLAYERS };
    PATHSTR path;
    FILE *save;
    bool ok;

    FOR_LOOP(i, head.count) {
        head.players[i] = (hostCopyPlayer_t){ .token = SHV_TOKEN + i, .player = i, .here = here >> i & 1, .address = shv.guest[i].address };
        strlcpy(head.players[i].name, shv_name(i), sizeof(head.players[i].name));
    }
    FS_UserPath("host-take.tmp", path, sizeof(path));
    T_NOT_NULL(save = fopen(path, "wb"));
    if (!save) return false;
    fputs(SHV_SAVE, save), fclose(save);
    T_ASSERT(sto_free_port());
    test_monotonic_msec = 10000, sto_prepared[0] = '\0';
    ok = SV_TakeOver(&(takeOver_t){ .copy = &head, .path = path, .host = shv.guest[0].address, .player = STO_ME, .lost = lost,
                                    .left = left, .before_map = sto_before_map });
    remove(path);
    SV_ReplayStop(); /* SV_Map armed this machine's recorder */
    if (ok) sto_i_begin();
    return ok;
}

/* Another player follows the game here: the connect of a rejoin from the machine it always was at, then its begin. */
static void sto_comes(uint32_t player, bool begins) {
    char info[128];
    client_t *cl;
    snprintf(info, sizeof(info), "\\name\\%s\\game\\%016llx\\rejoin\\%016llx", shv_name(player), SHV_GAME, SHV_TOKEN + player);
    SV_DirectConnect(&shv.guest[player].address, info, 7);
    T_NOT_NULL(cl = SV_FindClientByAddr(&shv.guest[player].address));
    if (!cl) return;
    T_EQ(cl->playernum, player);
    if (begins) test_guest_packet(cl, "begin");
}

static void sto_end(void) {
    SV_Shutdown();
    NET_Shutdown();
    shv_end();
}

/* The text of a call to player `player`: where the game is, and that player's own token as the proof. */
static bool sto_called(uint32_t player, bool ready) {
    char text[96];
    snprintf(text, sizeof(text), BZ_HOST_CALL_TAG " %d %u\n%016llx %d", BZ_PROTOCOL_VERSION, STO_ME, SHV_TOKEN + player, ready);
    return !strcmp(shv.guest[player].call, text);
}

/* The players have read once that this machine hosts the game, and how many seconds of it were lost. */
static void sto_read(uint32_t seconds) {
    T_EQ(shv.news.count, 1u);
    T_EQ(shv.news.event, HOST_TAKEN);
    T_EQ(shv.news.player, STO_ME);
    T_EQ(shv.news.value, seconds);
}

/* The copy is loaded as this machine's game, with its player on its own slot. The others and the host that left hear of
 * it from the load's first second on, and the world stands still until they are here. Nobody reads that they were gone. */
TEST(server_takeover, the_game_goes_on_here_and_waits_for_the_others) {
    shv_reset();
    T_ASSERT(sto_take(STO_TWO, true, 0));
    T_EQ(sv.state, ss_game);
    T_STREQ(shv.loaded, SHV_SAVE);
    T_EQ(shv.loads, 1u);
    T_STREQ(sto_prepared, SHV_MAP);
    T_EQ(Cvar_Integer("sv_game_speed", 2), 1);
    T_ASSERT(NET_IsConfigured(NS_SERVER));
    T_EQ(svs.rejoin.game, SHV_GAME); /* the others' rejoin.txt names it */
    T_EQ(svs.clients[0].netchan.remote_address.type, NA_LOOPBACK);
    T_EQ(svs.clients[0].playernum, STO_ME);
    T_ASSERT(sto_called(0, false) && sto_called(2, false));
    T_EQ(shv.guest[1].calls + shv.guest[3].calls, 0u); /* itself, and one who was away */

    shv_run(1000);
    T_ASSERT(sto_called(0, true) && sto_called(2, true));
    T_EQ(shv.frames, 0u);
    T_EQ(shv.news.count, 0u);
    sto_comes(2, false);
    shv_run(5000); /* it loads the map */
    T_EQ(shv.frames, 0u);
    sto_comes(2, true);
    shv_run(1000);
    T_ASSERT(shv.frames >= 9 && shv.frames <= 11);
    sto_read(0);
    T_EQ(shv.gone, 1u); /* the host's player has left the game */
    T_EQ(shv.lost | shv.returned, 0u);
    sto_end();
}

/* Every call to the old host may get lost. It hears of its game for as long as it waits for a sign of it, or it would go
 * on with the game as well. */
TEST(server_takeover, the_old_host_is_told_for_a_while) {
    uint32_t calls;
    shv_reset();
    T_ASSERT(sto_take(STO_TWO, true, 0));
    sto_comes(2, true);
    shv_run(500);
    T_EQ(shv.news.count, 1u);
    calls = shv.guest[0].calls;
    shv_run(BZ_HOST_TURN_MSEC - 1000);
    T_ASSERT(shv.guest[0].calls >= calls + 10);
    T_ASSERT(sto_called(0, true));
    shv_run(2000);
    calls = shv.guest[0].calls;
    shv_run(5000);
    T_EQ(shv.guest[0].calls, calls);
    sto_end();
}

/* After a crash the players read how much of the game was lost. The lost host's slot waits for it, and so does that of a
 * player who does not come. */
TEST(server_takeover, who_does_not_come_is_waited_for_and_then_lost) {
    shv_reset();
    T_ASSERT(sto_take(STO_THREE, false, 5400));
    T_EQ(shv.guest[0].calls, 0u); /* it is lost: nobody to tell */
    T_ASSERT(SV_TakeOverAlone());
    sto_comes(2, true);
    T_ASSERT(!SV_TakeOverAlone());
    shv_run(29000);
    T_EQ(shv.frames, 0u);
    shv_run(2000);
    T_ASSERT(shv.frames > 0);
    sto_read(5);
    T_EQ(shv.lost, 1u << 0 | 1u << 3);
    T_EQ(shv.gone, 0u);
    sto_comes(3, true), sto_comes(0, true); /* the old host's program was started again */
    shv_run(200);
    T_EQ(shv.returned, 1u << 0 | 1u << 3);
    sto_end();
}

/* One that connected but still loads is waited for as at a game's start, and comes in without a word. */
TEST(server_takeover, a_slow_loader_is_not_lost) {
    shv_reset();
    T_ASSERT(sto_take(STO_TWO, false, 0));
    sto_comes(2, false);
    shv_run(40000);
    T_EQ(shv.frames, 0u);
    sto_comes(2, true);
    shv_run(200);
    T_ASSERT(shv.frames > 0);
    T_EQ(shv.lost, 1u << 0);
    sto_end();
}

/* When nobody else comes, the others play on without this machine, and one game must not become two: it lost the network
 * when it thought that the host was gone, or it loaded for so long that a leaving host gave the game to the next. */
TEST(server_takeover, a_machine_cut_off_from_the_others_does_not_go_on) {
    FOR_LOOP(left, 2) {
        shv_reset();
        T_ASSERT(sto_take(STO_THREE, left, 0));
        T_ASSERT(SV_TakeOverAlone());
        shv_run(29000);
        T_ASSERT(!SV_TakeOverFailed());
        T_EQ(shv.frames, 0u);
        shv_run(2000);
        T_ASSERT(SV_TakeOverFailed());
        T_EQ(shv.news.count, 0u);
        sto_end();
        T_ASSERT(!SV_TakeOverFailed() && !SV_TakeOverAlone());
    }
}

/* Of two players one is left, who plays on alone. */
TEST(server_takeover, the_last_player_goes_on_alone) {
    FOR_LOOP(left, 2) {
        shv_reset();
        T_ASSERT(sto_take(1u << 0 | 1u << STO_ME, left, 0));
        T_ASSERT(!SV_TakeOverAlone()); /* there is nobody to wait for */
        shv_run(500);
        T_ASSERT(!SV_TakeOverFailed());
        T_ASSERT(shv.frames > 0);
        sto_read(0);
        sto_end();
    }
}

/* A copy that does not load leaves no game behind, and nobody is called to it any more. */
TEST(server_takeover, a_copy_that_does_not_load_is_no_game) {
    uint32_t calls;
    shv_reset(), shv.no_lobby = true;
    T_ASSERT(!sto_take(STO_TWO, true, 0));
    T_EQ(shv.guest[2].calls, 0u);
    sto_end();
    shv_reset(), shv.no_load = true;
    T_ASSERT(!sto_take(STO_TWO, true, 0));
    calls = shv.guest[2].calls;
    shv_run(2000);
    T_EQ(shv.guest[2].calls, calls);
    sto_end();
}

/* ---- The whole way of a copy ---- */

/* The host's side of the link between two frames, in the second one a copy is due in. */
static void sto_host_frame(uint32_t msec) {
    svs.realtime += msec, sv.time += msec, sv.framenum++;
    SV_HandoverFrame();
}

/* The host has made its first copy and offers it. */
static void sto_host_copies(void) {
    PATHSTR path;
    svs.rejoin.game = SHV_GAME, sv.loading_released = true, svs.realtime = 1000;
    svs.clients[STO_ME].edict = shv_client_entity(STO_ME), svs.clients[0].edict = shv_client_entity(0);
    svs.rejoin.players[STO_ME] = (rejoinSlot_t){ .token = SHV_TOKEN + STO_ME, .lobby_slot = STO_ME, .client = STO_ME,
                                                 .address = test_link.guest_adr, .name = "Guest" };
    sto_host_frame(100), sto_host_frame(30000);
    T_EQ(shv.copies, 1u);
    FS_UserPath("host-copy.tmp", path, sizeof(path));
    FOR_LOOP(i, 5000) { /* packed on a thread */
        if (access(path, F_OK)) break;
        usleep(1000);
    }
    usleep(1000);
}

/* A copy reaches the guest's client whole though any one packet of the way gets lost, the host learns that it does, and
 * the client that it is the one to go on. The host crashes then: the guest goes on from the copy at once. */
TEST(server_takeover, a_copy_reaches_a_guest_who_goes_on_from_it) {
    for (uint32_t lost = 0; lost < 12; lost++) {
        shv_reset();
        test_link_begin();
        test_handover = (testHandover_t){ .knows = true, .own.game = "00000000000000aa" };
        snprintf(test_handover.own.token, sizeof(test_handover.own.token), "%016llx", SHV_TOKEN + STO_ME);
        test_link.number = lost, test_link.fault = LINK_LOST;
        sto_host_copies();
        FOR_LOOP(i, 6) sto_host_frame(100), test_link_wait();
        cl.frame.servertime = (int)sv.time + 2600;
        NET_SetPacketHook(NULL);
        shv_crash();

        T_ASSERT(sto_free_port());
        T_ASSERT(CL_HandoverLost(true)); /* it knows that it holds the one copy */
        CL_HandoverFrame();
        SV_ReplayStop();
        T_EQ(sv.state, ss_game);
        T_STREQ(shv.loaded, SHV_SAVE);
        T_EQ(svs.clients[0].playernum, STO_ME);
        T_STREQ(test_disconnect_notice, "");
        sto_i_begin();
        shv_run(500);
        T_ASSERT(shv.frames > 0); /* two players: nobody else was there to wait for */
        sto_read(3);
        T_EQ(shv.lost, 1u << 0);
        CL_HandoverReset();
        test_link_end();
        sto_end();
    }
}
