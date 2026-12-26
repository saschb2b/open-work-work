/* test_server_handover.c — a LAN game goes on when its host leaves or is lost, the servers' side (#2936,
 * docs/architecture/host-migration.md): the host that keeps copies of the game on its guests' machines and hands it over
 * (server/sv_handover.c). The game is a stand-in whose save is a few bytes. test_server_takeover.c has the guest's
 * machine that goes on with it, test_client_handover.c what the guests' clients make of all this. */
#include <unistd.h>
#include <zlib.h>

#include "test_server_handover.h"

/* Frames until the copy that the host is packing on a thread has reached this guest as an offer. */
static void shv_offered(uint32_t player, uint32_t offers) {
    PATHSTR path;
    FS_UserPath("host-copy.tmp", path, sizeof(path));
    FOR_LOOP(i, 5000) { /* the thread's last act; at most 5 s of real time, in which the game's clock stands still */
        if (access(path, F_OK)) break;
        usleep(1000);
    }
    FOR_LOOP(i, 40) {
        if (shv.guest[player].offers >= offers) break;
        shv_run(SHV_STEP);
        usleep(200);
    }
    T_EQ(shv.guest[player].offers, offers);
}

/* The guest's client has fetched the copy it was offered and holds it, or it says that it will not go on from it. */
static void shv_answers(uint32_t player, bool holds) {
    char text[32];
    snprintf(text, sizeof(text), "saveready %08x", holds ? (unsigned)shv.guest[player].pack.crc : 0u);
    if (!holds) snprintf(text, sizeof(text), "saveready 0");
    test_guest_packet(&svs.clients[player], text);
}

/* The header of the copy the guest is offered, fetched as its client does. The stand-in's save is so small that one piece
 * holds all of it. */
static hostCopy_t shv_header(uint32_t player) {
    static uint8_t raw[sizeof(hostCopy_t) + 64];
    uLongf size = sizeof(raw);
    hostCopy_t head = { 0 };
    SV_StorageTransferRequest(&shv.guest[player].address, 0);
    T_EQ(uncompress(raw, &size, shv.guest[player].piece, shv.guest[player].piece_size), Z_OK);
    T_ASSERT(size > sizeof(head));
    if (size > sizeof(head)) memcpy(&head, raw, sizeof(head));
    return head;
}

/* Both keepers of a game with this many guests hold its first copy. */
static void shv_copied(uint32_t guests) {
    shv_begin(guests);
    shv_run(31000);
    T_EQ(shv.copies, 1u);
    FOR_LOOP(i, MIN(guests, (uint32_t)BZ_HOST_KEEPERS)) shv_offered(i + 1, 1), shv_answers(i + 1, true);
    shv_run(SHV_HEARD);
}

/* The guest heard last that so many machines hold a copy, and which place in their order is its own. */
static void shv_order(uint32_t player, uint32_t holders, uint32_t place) {
    T_EQ(shv.guest[player].holders, holders);
    T_EQ(shv.guest[player].place, place);
}

/* The guest was offered so many copies, and told so often to go on from one. */
static void shv_gets(uint32_t player, uint32_t offers, uint32_t takes) {
    T_EQ(shv.guest[player].offers, offers);
    T_EQ(shv.guest[player].takes, takes);
}

/* So much the players have read of the hand-over, and this last. */
static void shv_read(uint32_t count, hostTransferEvent_t event, uint32_t player) {
    T_EQ(shv.news.count, count);
    T_EQ(shv.news.event, event);
    T_EQ(shv.news.player, player);
}

/* "hosting" as a guest's new server sends it to this one, which the token proves. */
static void shv_calls(uint32_t player, uint64_t token, bool ready) {
    uint8_t buf[128];
    int const n = snprintf((char *)buf + 4, sizeof(buf) - 4, BZ_HOST_CALL_TAG " %d %u\n%016llx %d", BZ_PROTOCOL_VERSION,
                           (unsigned)player, (unsigned long long)token, ready);
    sizeBuf_t msg = { .data = buf, .maxsize = sizeof(buf), .cursize = 4 + (uint32_t)n };
    memset(buf, 0xff, 4);
    SV_ConnectionlessPacket(&shv.guest[player].address, &msg);
}

static uint64_t shv_host_token(void) { return svs.rejoin.players[0].token; }

/* ---- The copies for a host that is lost ---- */

TEST(server_handover, two_guests_keep_a_copy_and_everyone_knows_the_order) {
    shv_begin(3);
    T_EQ(shv_host_token(), 0ull);
    shv_run(29900);
    T_EQ(shv.copies, 0u);
    shv_run(200);
    T_EQ(shv.copies, 1u);
    T_ASSERT(shv_host_token() != 0); /* the host's player can come back to a game that went on without it */
    shv_offered(1, 1), shv_offered(2, 1);
    T_EQ(shv.guest[3].offers, 0u);
    T_EQ(shv.guest[1].holders, 0u); /* offered is not held */
    shv_answers(2, true);
    shv_run(SHV_HEARD);
    shv_order(2, 1, 0);
    shv_answers(1, true);
    shv_run(SHV_HEARD);
    FOR_LOOP(i, 3) shv_order(i + 1, 2, i); /* the third holds none */
    T_ASSERT(shv.frames >= 290); /* the game went on all the while */
    shv_run(60000);
    T_EQ(shv.copies, 2u);
    shv_offered(1, 2), shv_offered(2, 2);
    T_EQ(shv.news.count, 0u);
    shv_end();
}

/* A guest that still fetches the last copy is not made to begin again with the new one. */
TEST(server_handover, a_slow_guest_finishes_one_copy_before_the_next) {
    shv_begin(1);
    shv_run(31000);
    shv_offered(1, 1);
    shv_run(60000);
    T_EQ(shv.copies, 2u);
    shv_run(1000);
    T_EQ(shv.guest[1].offers, 1u);
    shv_answers(1, true);
    shv_run(60000);
    shv_offered(1, 2);
    shv_end();
}

/* The copy names who is in the game: a new one follows soon after somebody left, and the next player in turn keeps it.
 * The order of those who already hold one stands. */
TEST(server_handover, a_copy_follows_when_somebody_leaves) {
    shv_copied(3);
    shv_run(10000);
    T_EQ(shv.copies, 1u);
    SV_DropClient(&svs.clients[1]);
    shv_run(SHV_HEARD);
    shv_order(2, 1, 0);
    shv_run(5100);
    T_EQ(shv.copies, 2u);
    shv_offered(3, 1), shv_offered(2, 2);
    shv_answers(3, true), shv_answers(2, true);
    shv_run(SHV_HEARD);
    shv_order(2, 2, 0);
    shv_order(3, 2, 1);
    shv_end();
}

/* Who will not or must not go on with the game gets no copy: a player whose option is off or whose program differs, and
 * one the game keeps from it (an observer, a player whose game is over). */
TEST(server_handover, who_cannot_go_on_gets_no_copy) {
    shv_begin(3);
    shv.unfit = 1u << 1;
    shv_run(31000);
    shv_offered(2, 1);
    T_EQ(shv.guest[1].offers, 0u);
    shv_answers(2, false);
    shv_answers(3, true);
    shv_run(60000);
    shv_offered(3, 2);
    T_EQ(shv.guest[2].offers, 1u);
    shv_order(2, 1, 1);
    shv_order(3, 1, 0);
    shv_answers(3, false); /* it could not use the copy it has (CL_CopyTransferRefuse) */
    shv_run(SHV_HEARD);
    T_EQ(shv.guest[2].holders, 0u);
    shv_end();
}

/* The whole map is in a copy, so whoever turned the transfer off gives none away, and neither goes one to a co-op
 * campaign's guest, who plays the host's own player. A game that cannot be written goes on. */
TEST(server_handover, some_games_keep_no_copies) {
    static struct { cstring_t name, cvar, value; bool shared, broken; } const games[] = {
        { "switched off", "sv_host_transfer", "0" },
        { "planned exits only", "sv_host_copy_seconds", "0" },
        { "a shared seat", .shared = true },
        { "a game that cannot be written", .broken = true },
    };
    FOR_LOOP(i, sizeof(games) / sizeof(*games)) {
        shv_begin(2);
        if (games[i].cvar) test_client_stubs_set_cvar(games[i].cvar, games[i].value);
        if (games[i].shared) svs.clients[2].playernum = 0, svs.clients[2].edict = svs.clients[0].edict;
        shv.no_copy = games[i].broken;
        shv_run(35000);
        T_EQ(shv.copies, games[i].broken ? 1u : 0u);
        T_EQ(shv.guest[1].offers, 0u);
        T_ASSERT(shv.frames >= 340);
        /* a planned exit waits for nobody, but where only the copies for a lost host are off */
        T_EQ(SV_HandoverLeave(), i == 1 ? HANDOVER_WAIT : HANDOVER_GO);
        shv_end();
    }
}

/* ---- The host leaves ---- */

/* The game stands still, the first guest gets the copy of that moment and calls while it loads it, and once the game
 * stands there the others are sent after it. Their leaving is no lost connection. */
TEST(server_handover, the_next_host_takes_the_game_and_the_others_follow) {
    uint32_t frames, paused;

    shv_copied(3);
    T_EQ(SV_HandoverLeave(), HANDOVER_WAIT);
    T_EQ(shv.copies, 2u); /* made at this moment, not the one from before */
    shv_read(1, HOST_LEAVES, 1);
    T_EQ(shv.news.value, 0u);
    frames = shv.frames, paused = shv.paused;
    shv_run(1000);
    T_EQ(shv.frames, frames);
    T_ASSERT(shv.paused >= paused + 900); /* the text ages, and a dialog can be read */
    shv_gets(1, 2, 1);
    shv_gets(2, 1, 0);
    test_guest_packet(&svs.clients[2], "select 5");
    T_EQ(shv.commands, 0u); /* the copy would not know it */

    shv_answers(1, true);
    shv.silent = 1u << 1; /* its client is gone, and its server calls */
    FOR_LOOP(i, 30) shv_calls(1, shv_host_token(), false), shv_run(500);
    T_EQ(SV_HandoverLeave(), HANDOVER_WAIT);
    T_EQ(shv.news.count, 1u);
    T_EQ(shv.guest[2].moved, 0u);
    shv_calls(1, shv_host_token(), true);
    shv_run(SHV_HEARD);
    T_EQ(shv.guest[1].moved, 0u);
    T_EQ(shv.guest[2].moved, 2u);
    T_EQ(shv.guest[3].moved, 2u);
    T_EQ(SV_HandoverLeave(), HANDOVER_WAIT);
    SV_DropClient(&svs.clients[2]), SV_DropClient(&svs.clients[3]);
    shv_run(SHV_HEARD);
    T_EQ(shv.lost, 0u);
    T_EQ(SV_HandoverLeave(), HANDOVER_GO);
    T_EQ(shv.frames, frames);
    shv_end();
}

/* One that is slow to follow is not waited for much longer: the new host calls it as well. */
TEST(server_handover, the_old_host_does_not_wait_for_long) {
    shv_copied(2);
    T_EQ(SV_HandoverLeave(), HANDOVER_WAIT);
    shv_run(200);
    shv_calls(1, shv_host_token(), true);
    shv_run(4000);
    T_EQ(SV_HandoverLeave(), HANDOVER_WAIT);
    shv_run(1500);
    T_EQ(SV_HandoverLeave(), HANDOVER_GO);
    shv_end();
}

/* The next host may refuse the copy, crash or leave. Each time the next one in turn is asked, and the players read who.
 * Its copy names who is still here: one whose program is gone is not waited for, one that refused comes along. With
 * nobody left the game goes on here, and the host's next request ends it. */
TEST(server_handover, a_next_host_that_fails_is_passed_over) {
    uint32_t frames, time;
    hostCopy_t head;

    shv_begin(3);
    shv_run(2000);
    T_EQ(SV_HandoverLeave(), HANDOVER_WAIT);
    shv_run(SHV_HEARD);
    T_EQ(shv.guest[1].takes, 1u);
    head = shv_header(1), time = head.time;
    FOR_LOOP(i, SHV_PLAYERS) T_ASSERT(head.players[i].player == i && head.players[i].here);
    shv.silent = 1u << 1; /* its program is gone */
    shv_run(7000);
    T_EQ(shv.news.player, 1u);
    shv_run(1500);
    shv_read(2, HOST_LEAVES, 2);
    shv_gets(2, 1, 1);
    head = shv_header(2);
    FOR_LOOP(i, SHV_PLAYERS) T_EQ(head.players[i].here, i != 1);
    shv_answers(2, false);
    shv_run(200);
    shv_read(3, HOST_LEAVES, 3);
    shv_gets(3, 1, 1);
    head = shv_header(3);
    FOR_LOOP(i, SHV_PLAYERS) T_EQ(head.players[i].here, i != 1);
    T_EQ(head.time, time);
    frames = shv.frames;
    SV_DropClient(&svs.clients[3]);
    shv_run(100);
    shv_read(4, HOST_STAYS, 0);
    T_EQ(shv.copies, 3u);
    shv_run(1000);
    T_ASSERT(shv.frames >= frames + 9 && shv.frames <= frames + 12); /* on again, and no frames to catch up on */
    test_guest_packet(&svs.clients[2], "select 5");
    T_EQ(shv.commands, 1u);
    T_EQ(SV_HandoverLeave(), HANDOVER_STAY);
    T_EQ(SV_HandoverLeave(), HANDOVER_GO);
    shv_end();
}

/* Signs of life alone do not keep everybody waiting for good. */
TEST(server_handover, a_next_host_has_a_minute) {
    shv_begin(2);
    shv_run(1000);
    T_EQ(SV_HandoverLeave(), HANDOVER_WAIT);
    shv_run(59000);
    T_EQ(shv.news.player, 1u);
    shv_run(1500);
    T_EQ(shv.news.player, 2u);
    shv_end();
}

/* Only the machine whose turn it is moves the game, and only with the token that the copy names. */
TEST(server_handover, a_call_needs_the_hosts_token_and_the_turn) {
    shv_copied(2);
    shv_calls(1, shv_host_token(), true); /* nobody leaves */
    shv_run(SHV_HEARD);
    T_EQ(shv.guest[2].moved, 0u);
    T_EQ(SV_HandoverLeave(), HANDOVER_WAIT);
    shv_calls(1, shv_host_token() + 1, true);
    shv_calls(2, shv_host_token(), true);
    shv_run(SHV_HEARD);
    T_EQ(shv.guest[1].moved, 0u);
    T_EQ(shv.guest[2].moved, 0u);
    shv_calls(1, shv_host_token(), true);
    shv_run(SHV_HEARD);
    T_EQ(shv.guest[2].moved, 2u);
    shv_end();
}

/* A next host that still fetches a multiplayer save gets the game after it. */
TEST(server_handover, the_copy_waits_for_the_save_before_it) {
    static uint8_t const raw[64] = { 1 };
    xferPack_t pack;
    svStoredFile_t *save;

    shv_begin(1);
    shv_run(1000);
    T_ASSERT(SV_XferPack(&pack, raw, sizeof(raw)));
    save = SV_KeepPack(GAME_STORAGE_MULTIPLAYER_SAVE, "Evening", &pack);
    SV_OfferFile(&svs.clients[1], save), SV_ReleaseFile(save);
    shv_run(SHV_HEARD);
    T_EQ(shv.guest[1].saves, 1u);
    T_EQ(SV_HandoverLeave(), HANDOVER_WAIT);
    shv_run(1000);
    shv_gets(1, 0, 0);
    shv_answers(1, true);
    shv_run(200);
    shv_gets(1, 1, 1);
    shv_end();
}
