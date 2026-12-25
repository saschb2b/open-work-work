/* test_client_handover.c — a LAN game goes on when its host leaves or is lost, the guest's side (client/cl_handover.c,
 * #2936, docs/architecture/host-migration.md). This machine plays player 1 of the game that player 0 hosts, and players
 * 2 and 3 are elsewhere. The server it would start from a copy is a stand-in here (SV_TakeOver);
 * test_server_handover.c has the real one, and the host. */
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <zlib.h>
#ifdef _WIN32
#include <direct.h>
#define tch_mkdir(dir) _mkdir(dir)
#else
#define tch_mkdir(dir) mkdir(dir, 0755)
#endif

#include "test.h"
#include "test_handover_stubs.h"
#include "common/host_transfer.h"
#include "common/server_api.h"

void test_client_stubs_init(void);
void test_client_stubs_clear_cvars(void);
void test_client_stubs_set_cvar(cstring_t name, cstring_t value);
extern uint32_t test_client_realtime;

#define TCH_SAVE 200000 // bytes of the save in a copy: more than the client unpacks at a time
#define TCH_TOKEN 0xb00 // player n's token is this + n
#define TCH_ME 1        // this machine's player
#define TCH_FRAME 100   // ms of a client frame here

static netadr_t const tch_host = { .type = NA_IP, .ip = { 192, 168, 1, 10 }, .port = 0x1234 };
static netadr_t const tch_second = { .type = NA_IP, .ip = { 192, 168, 1, 12 }, .port = 0x1234 };

/* What the client asked of the server it would start. */
static struct {
    uint32_t takes, shutdowns; /* SV_TakeOver's and SV_Shutdown's calls */
    takeOver_t over;           /* the last take-over; its header and the bytes of its save: */
    hostCopy_t head;
    uint8_t save[TCH_SAVE + 1];
    uint32_t size;
    bool fails, alone, lonely; /* the copy does not load; nobody has come to this machine yet; nobody did in the end */
} tch;
static uint8_t tch_bytes[sizeof(hostCopy_t) + TCH_SAVE]; /* the last copy made, unpacked */

bool SV_TakeOver(takeOver_t const *over) {
    FILE *save = fopen(over->path, "rb");
    tch.takes++, tch.over = *over, tch.head = *over->copy;
    tch.size = save ? (uint32_t)fread(tch.save, 1, sizeof(tch.save), save) : 0;
    if (save) fclose(save);
    return !tch.fails;
}
bool SV_TakeOverAlone(void) { return tch.alone; }
bool SV_TakeOverFailed(void) { return tch.lonely; }
void SV_Shutdown(void) { tch.shutdowns++; }

/* In the game, 75 s after its start, with units 41 and 42 in control group 1. */
static void tch_begin(void) {
    PATHSTR home;
    test_client_stubs_init();
    test_client_stubs_clear_cvars();
    CL_MapTransferReset();
    CL_HandoverReset();
    memset(&tch, 0, sizeof(tch)), memset(&test_handover, 0, sizeof(test_handover));
    test_disconnect_notice[0] = '\0';
    FS_UserPath("", home, sizeof(home)), tch_mkdir(home);
    test_client_realtime = 500000;
    SZ_Init(&cls.netchan.message, cls.netchan.message_buf, MAX_MSGLEN);
    cls.state = ca_active, cls.netchan.remote_address = tch_host;
    cl.frame.servertime = 75000;
    cl.groups[1].entity_nums[0] = 41, cl.groups[1].entity_nums[1] = 42, cl.groups[1].num_selected = 2;
    test_handover.knows = true;
    strlcpy(test_handover.own.game, "00000000000000aa", sizeof(test_handover.own.game));
    snprintf(test_handover.own.token, sizeof(test_handover.own.token), "%016x", TCH_TOKEN + TCH_ME);
}

static void tch_end(void) {
    CL_HandoverReset();
    CL_MapTransferReset();
    memset(&test_handover, 0, sizeof(test_handover));
    cls.state = ca_disconnected, cls.netchan.remote_address = (netadr_t){ .type = NA_LOOPBACK };
}

static hostCopy_t tch_head(uint32_t time) {
    hostCopy_t head = { .magic = BZ_HOST_COPY_MAGIC, .size = sizeof(head), .game = 0xaa, .speed = 2, .time = time, .count = 4 };
    HostCopy_Build(head.build);
    FOR_LOOP(i, head.count) head.players[i] = (hostCopyPlayer_t){ .token = TCH_TOKEN + i, .player = i, .here = true };
    return head;
}

/* A copy with this header comes, packed, `less` bytes short and said to unpack to `raw`: whether this machine keeps it. */
static bool tch_give(hostCopy_t const *head, uint32_t raw, uint32_t less) {
    uLongf size = compressBound(sizeof(tch_bytes));
    uint8_t *packed = MemAlloc((long)size);
    memcpy(tch_bytes, head, sizeof(*head));
    FOR_LOOP(i, TCH_SAVE) tch_bytes[sizeof(*head) + i] = (uint8_t)(i * 7 + (i >> 9));
    T_EQ(compress2(packed, &size, tch_bytes, sizeof(tch_bytes), Z_BEST_SPEED), Z_OK);
    return CL_HandoverCopy(packed, (uint32_t)size - less, raw);
}
static bool tch_copy(uint32_t time) {
    hostCopy_t const head = tch_head(time);
    return tch_give(&head, sizeof(tch_bytes), 0);
}

/* svc_host_transfer from the host. */
static void tch_say(hostTransferKind_t kind, uint32_t a, uint32_t b) {
    uint8_t bytes[] = { (uint8_t)kind, (uint8_t)a, (uint8_t)b };
    sizeBuf_t msg = { .data = bytes, .maxsize = sizeof(bytes), .cursize = sizeof(bytes) };
    CL_ParseHostTransfer(&msg, true);
    T_EQ(msg.readcount, 3u);
}

/* A server calls this player, which goes on with the game ("hosting"). */
static void tch_call(uint32_t player, bool ready) {
    char text[32];
    snprintf(text, sizeof(text), "%016x %d", TCH_TOKEN + TCH_ME, ready);
    CL_HandoverCall(&tch_second, player, text);
}

/* Client frames for `msec`, with the host silent: whether the game may still go on after them (CL_CheckTimeout). */
static bool tch_silence(uint32_t msec) {
    bool hope = true;
    for (uint32_t at = 0; at < msec && hope; at += TCH_FRAME) {
        test_client_realtime += TCH_FRAME;
        CL_HandoverFrame();
        if (cls.state >= ca_connected) hope = CL_HandoverLost(true);
    }
    return hope;
}

/* The last string this machine sent the host on the reliable stream. */
static cstring_t tch_sent(void) {
    static char text[64];
    sizeBuf_t *stream = Netchan_Reliable(&cls.netchan);
    text[0] = '\0';
    for (stream->readcount = 0; stream->readcount < stream->cursize;) {
        T_EQ(MSG_ReadByte(stream), clc_stringcmd);
        MSG_ReadString(stream, text);
    }
    return text;
}

static bool tch_groups_stand(void) {
    return cl.groups[1].num_selected == 2 && cl.groups[1].entity_nums[0] == 41 && cl.groups[1].entity_nums[1] == 42;
}

/* The host waits for this machine to go on from the copy of the moment it left at, not from the one before. */
TEST(client_handover, a_leaving_hosts_game_goes_on_from_the_copy_offered_last) {
    PATHSTR path;
    tch_begin();
    tch_say(HOST_TRANSFER_HOLDERS, 2, 0);
    T_ASSERT(tch_copy(60000));
    CL_HandoverFrame();
    T_EQ(tch.takes, 0u); /* the host plays */
    T_ASSERT(CL_HandoverWants());
    tch_say(HOST_TRANSFER_TAKE, 0, 0);
    CL_HandoverFrame();
    T_EQ(tch.takes, 0u);
    T_ASSERT(tch_copy(75000));
    CL_HandoverFrame();
    T_EQ(tch.takes, 1u);
    T_ASSERT(tch.over.left);
    T_EQ(tch.over.player, (uint32_t)TCH_ME);
    T_EQ(tch.over.lost, 0u);
    T_ASSERT(NET_CompareAdr(&tch.over.host, &tch_host));
    T_EQ(tch.head.time, 75000u);
    T_EQ(tch.size, (uint32_t)TCH_SAVE);
    T_ASSERT(!memcmp(tch.save, tch_bytes + sizeof(hostCopy_t), TCH_SAVE));
    FS_UserPath("host-take.tmp", path, sizeof(path));
    T_ASSERT(access(path, F_OK) != 0);
    /* this machine hosts now, and the old host, which waits for its call, is not told that its guest left */
    T_EQ(cls.netchan.remote_address.type, NA_LOOPBACK);
    T_ASSERT(!test_handover.told);
    T_STREQ(Cvar_String("cl_rejoin_game", ""), "");
    T_ASSERT(!tch_groups_stand());
    CL_HandoverArrived();
    T_ASSERT(tch_groups_stand());
    FOR_LOOP(i, 5) CL_HandoverFrame();
    T_EQ(tch.takes, 1u);
    tch_end();
}

TEST(client_handover, the_first_guest_goes_on_at_once_when_the_host_is_lost) {
    tch_begin();
    tch_say(HOST_TRANSFER_HOLDERS, 2, 0);
    T_ASSERT(tch_copy(60000));
    T_ASSERT(CL_HandoverLost(true));
    CL_HandoverFrame();
    T_EQ(tch.takes, 1u);
    T_ASSERT(!tch.over.left);
    T_EQ(tch.over.lost, 15000u); /* 75 s of play, the copy from 60 s */
    T_EQ(tch.head.time, 60000u);
    tch_end();
}

/* Two games from one must not come about: the second guest waits for the first one's turn to pass. */
TEST(client_handover, the_second_guest_waits_for_the_first) {
    tch_begin();
    tch_say(HOST_TRANSFER_HOLDERS, 2, 1);
    T_ASSERT(tch_copy(60000));
    T_ASSERT(tch_silence(BZ_HOST_TURN_MSEC));
    T_EQ(tch.takes, 0u);
    tch_silence(2 * TCH_FRAME);
    T_EQ(tch.takes, 1u);
    /* one that loads the game calls all the while, and has its turn again with every call */
    tch_begin();
    tch_say(HOST_TRANSFER_HOLDERS, 2, 1);
    T_ASSERT(tch_copy(60000));
    FOR_LOOP(i, 6) {
        T_ASSERT(tch_silence(BZ_HOST_TURN_MSEC / 2));
        tch_call(0, false);
    }
    T_EQ(tch.takes + test_handover.connects, 0u);
    T_ASSERT(tch_silence(BZ_HOST_TURN_MSEC - TCH_FRAME));
    T_EQ(tch.takes, 0u);
    tch_silence(2 * TCH_FRAME);
    T_EQ(tch.takes, 1u); /* it fell silent, and it is this machine's turn */
    tch_end();
}

TEST(client_handover, a_guest_follows_the_machine_that_goes_on_with_a_lost_hosts_game) {
    tch_begin();
    tch_say(HOST_TRANSFER_HOLDERS, 2, 1);
    T_ASSERT(tch_copy(60000));
    tch_call(2, true); /* the host is not lost here: whoever calls, the game goes on where it was */
    CL_HandoverFrame();
    T_EQ(test_handover.connects, 0u);
    T_ASSERT(tch_silence(TCH_FRAME));
    CL_HandoverFrame();
    T_EQ(test_handover.connects, 1u);
    T_EQ(tch.takes, 0u);
    T_STREQ(test_handover.went_to, "192.168.1.12:13330"); /* 0x1234 in the network's order */
    T_STREQ(test_handover.stored.host, "192.168.1.12:13330"); /* where a later Rejoin finds the game */
    T_STREQ(test_handover.stored.token, test_handover.own.token);
    T_EQ(cls.state, ca_connecting);
    CL_HandoverArrived();
    T_ASSERT(tch_groups_stand());
    tch_end();
}

/* A guest without a copy waits until every one with a copy has had its turn, and one turn more for the last one's
 * calls. Then its notice comes up as it always did. */
TEST(client_handover, a_guest_without_a_copy_waits_for_all_who_have_one) {
    tch_begin();
    tch_say(HOST_TRANSFER_HOLDERS, 2, 2);
    T_ASSERT(tch_silence(3 * BZ_HOST_TURN_MSEC));
    T_ASSERT(!tch_silence(2 * TCH_FRAME));
    T_EQ(tch.takes + test_handover.connects, 0u);
    tch_begin();
    tch_say(HOST_TRANSFER_HOLDERS, 1, 1);
    T_ASSERT(tch_silence(BZ_HOST_TURN_MSEC));
    tch_call(3, false);
    T_ASSERT(tch_silence(2 * BZ_HOST_TURN_MSEC - TCH_FRAME)); /* from the last sign of life on */
    T_ASSERT(!tch_silence(3 * TCH_FRAME));
    /* nobody has a copy: there is nothing to wait for */
    tch_begin();
    tch_say(HOST_TRANSFER_HOLDERS, 0, 0);
    T_ASSERT(!CL_HandoverLost(true));
    tch_end();
}

TEST(client_handover, a_host_that_is_heard_again_goes_on_with_the_game) {
    tch_begin();
    tch_say(HOST_TRANSFER_HOLDERS, 2, 1);
    T_ASSERT(tch_copy(60000));
    T_ASSERT(tch_silence(BZ_HOST_TURN_MSEC - TCH_FRAME));
    T_ASSERT(!CL_HandoverLost(false));
    FOR_LOOP(i, 200) test_client_realtime += TCH_FRAME, CL_HandoverFrame();
    T_EQ(tch.takes + test_handover.connects, 0u);
    T_EQ(cls.state, ca_active);
    T_ASSERT(tch_silence(BZ_HOST_TURN_MSEC)); /* lost again, its silence counts from now */
    T_EQ(tch.takes, 0u);
    tch_end();
}

/* Anybody on the network can send a call; only the next host knows this player's token. */
TEST(client_handover, a_call_without_this_players_token_is_ignored) {
    tch_begin();
    tch_say(HOST_TRANSFER_HOLDERS, 1, 1);
    T_ASSERT(CL_HandoverLost(true));
    CL_HandoverCall(&tch_second, 0, "0000000000000b02 1");
    CL_HandoverCall(&tch_second, 0, "0000000000000b01");
    CL_HandoverCall(&tch_second, 0, "");
    CL_HandoverFrame();
    T_EQ(test_handover.connects, 0u);
    test_handover.knows = false; /* a game this machine has no claim in */
    tch_call(0, true);
    CL_HandoverFrame();
    T_EQ(test_handover.connects, 0u);
    test_handover.knows = true;
    cls.netchan.remote_address.type = NA_LOOPBACK; /* it hosts its own game */
    tch_call(0, true);
    CL_HandoverFrame();
    T_EQ(test_handover.connects, 0u);
    tch_end();
}

/* The host counts only on those who can go on: a copy of another release, one that came damaged, one without this
 * player in it. */
TEST(client_handover, a_copy_this_program_cannot_go_on_from_is_refused) {
    hostCopy_t head;
    tch_begin();
    head = tch_head(60000), strlcpy(head.build, "0.1.0 Linux 64", sizeof(head.build));
    T_ASSERT(!tch_give(&head, sizeof(tch_bytes), 0));
    head = tch_head(60000), head.size--;
    T_ASSERT(!tch_give(&head, sizeof(tch_bytes), 0));
    head = tch_head(60000), head.magic++;
    T_ASSERT(!tch_give(&head, sizeof(tch_bytes), 0));
    head = tch_head(60000), head.count = MAX_PLAYERS + 1;
    T_ASSERT(!tch_give(&head, sizeof(tch_bytes), 0));
    head = tch_head(60000), head.players[TCH_ME].token = 1;
    T_ASSERT(!tch_give(&head, sizeof(tch_bytes), 0));
    head = tch_head(60000);
    T_ASSERT(!tch_give(&head, sizeof(hostCopy_t), 0)); /* no save behind the header */
    T_ASSERT(!CL_HandoverCopy(MemAlloc(64), 64, sizeof(tch_bytes)));
    tch_say(HOST_TRANSFER_HOLDERS, 1, 0);
    tch_say(HOST_TRANSFER_TAKE, 0, 0);
    CL_HandoverFrame();
    T_ASSERT(CL_HandoverLost(true));
    CL_HandoverFrame();
    T_EQ(tch.takes, 0u);
    tch_end();
}

/* The save is unpacked only to go on from it. One that is cut short or longer than announced is given back then, and a
 * host that leaves passes this machine over. */
TEST(client_handover, a_broken_save_is_given_back) {
    FOR_LOOP(i, 2) {
        hostCopy_t const head = tch_head(75000);
        tch_begin();
        T_ASSERT(tch_give(&head, sizeof(tch_bytes) - (i ? 1 : 0), i ? 0 : 100));
        tch_say(HOST_TRANSFER_TAKE, 0, 0);
        CL_HandoverFrame();
        T_EQ(tch.takes, 0u);
        T_STREQ(tch_sent(), "saveready 0");
        T_EQ(cls.state, ca_active); /* it plays on with the host */
        T_ASSERT(tch_groups_stand());
        CL_HandoverFrame();
        T_EQ(tch.takes, 0u);
        tch_end();
    }
}

/* With the option off this machine takes no copy and goes on with nobody's game. It still follows those who do. */
TEST(client_handover, the_option_off_leaves_it_to_the_others) {
    tch_begin();
    test_client_stubs_set_cvar("sv_host_transfer", "0");
    T_ASSERT(!CL_HandoverWants());
    tch_say(HOST_TRANSFER_HOLDERS, 2, 0);
    T_ASSERT(tch_copy(60000)); /* from before it was switched off */
    T_ASSERT(tch_silence(BZ_HOST_TURN_MSEC));
    T_EQ(tch.takes, 0u);
    tch_call(2, true);
    CL_HandoverFrame();
    T_EQ(test_handover.connects, 1u);
    tch_end();
}

/* A host that gave the game away tells the others to whom, and its own end is no news to them. */
TEST(client_handover, a_game_that_moved_is_followed_to_its_new_host_alone) {
    tch_begin();
    tch_say(HOST_TRANSFER_HOLDERS, 2, 0);
    T_ASSERT(tch_copy(75000));
    tch_say(HOST_TRANSFER_TAKE, 0, 0);
    T_ASSERT(!CL_HandoverMoved());
    tch_say(HOST_TRANSFER_MOVED, 2, 0); /* it did not wait for this machine after all */
    T_ASSERT(CL_HandoverMoved());
    CL_HandoverFrame();
    T_EQ(tch.takes, 0u);
    tch_call(3, true);
    CL_HandoverFrame();
    T_EQ(test_handover.connects, 0u);
    tch_call(2, false); /* it still loads */
    CL_HandoverFrame();
    T_EQ(test_handover.connects, 0u);
    tch_call(2, true);
    CL_HandoverFrame();
    T_EQ(test_handover.connects, 1u);
    T_ASSERT(test_handover.told); /* the old host closes once nobody is left */
    /* no older copy brings a second game about when the call never comes */
    tch_begin();
    tch_say(HOST_TRANSFER_HOLDERS, 2, 0);
    T_ASSERT(tch_copy(75000));
    tch_say(HOST_TRANSFER_MOVED, 2, 0);
    T_ASSERT(tch_silence(3 * BZ_HOST_TURN_MSEC));
    T_ASSERT(!tch_silence(2 * TCH_FRAME));
    T_EQ(tch.takes, 0u);
    tch_end();
}

TEST(client_handover, a_game_that_cannot_go_on_here_ends_with_the_notice) {
    tch_begin();
    tch_say(HOST_TRANSFER_HOLDERS, 1, 0);
    T_ASSERT(tch_copy(60000));
    tch.fails = true;
    T_ASSERT(CL_HandoverLost(true));
    CL_HandoverFrame();
    T_EQ(tch.takes, 1u);
    T_EQ(tch.shutdowns, 1u);
    T_STREQ(test_disconnect_notice, "The game could not go on at this machine.");
    T_STREQ(Cvar_String("cl_rejoin_game", ""), test_handover.own.game); /* the old host may be back */
    T_EQ(cls.state, ca_disconnected);
    /* so does one whose new host cannot be reached */
    tch_begin();
    test_handover.unreachable = true;
    tch_say(HOST_TRANSFER_MOVED, 2, 0);
    tch_call(2, true);
    CL_HandoverFrame();
    T_STREQ(test_disconnect_notice, "The machine that has the game now cannot be reached.");
    T_EQ(cls.state, ca_disconnected);
    tch_end();
}

/* It was this machine that lost the network: none of the others came to its game, and they play on without it. */
TEST(client_handover, a_machine_nobody_came_to_leaves_its_own_game) {
    FOR_LOOP(called, 2) {
        tch_begin();
        tch_say(HOST_TRANSFER_HOLDERS, 2, 0);
        T_ASSERT(tch_copy(60000));
        T_ASSERT(CL_HandoverLost(true));
        CL_HandoverFrame();
        T_EQ(tch.takes, 1u);
        if (called) tch_call(2, true); /* the network is back, and the others' new host calls */
        CL_HandoverFrame();
        T_EQ(test_handover.connects, 0u); /* its own game may still get its players */
        tch.lonely = true;
        CL_HandoverFrame();
        T_EQ(test_handover.connects, called ? 1u : 0u);
        T_EQ(tch.shutdowns, called ? 0u : 1u);
        if (called) T_EQ(cls.state, ca_connecting);
        else T_STREQ(test_disconnect_notice, "None of the others came to this machine's game.");
        if (!called) T_STREQ(Cvar_String("cl_rejoin_game", ""), test_handover.own.game);
        tch_end();
    }
}

/* A machine that took the game over before called this one then. That is no sign of a next host once it is lost itself:
 * the second guest took over in the same moment as the first, and the game was lost at both (tools/lan_pair.py
 * --host-transfer). */
TEST(client_handover, a_call_from_an_earlier_move_says_nothing_of_the_next) {
    tch_begin();
    tch_say(HOST_TRANSFER_HOLDERS, 2, 1);
    T_ASSERT(tch_copy(60000));
    tch_call(0, true); /* the last one, when this machine had already followed it */
    test_client_realtime += 40000;
    T_ASSERT(tch_silence(BZ_HOST_TURN_MSEC));
    T_EQ(tch.takes + test_handover.connects, 0u);
    tch_silence(2 * TCH_FRAME);
    T_EQ(tch.takes, 1u);
    tch_end();
}

/* Two machines go on with a lost host's game when the first one's calls did not reach the second in time. Before anybody
 * has come to either, the one with the lower player number keeps it. */
TEST(client_handover, of_two_new_hosts_the_lower_player_keeps_the_game) {
    enum { LOWER_CALLS, HIGHER_CALLS, SOMEBODY_CAME, LOWER_LOADS, CASES };
    FOR_LOOP(i, CASES) {
        tch_begin();
        tch_say(HOST_TRANSFER_HOLDERS, 2, 0);
        T_ASSERT(tch_copy(60000));
        T_ASSERT(CL_HandoverLost(true));
        CL_HandoverFrame();
        T_EQ(tch.takes, 1u);
        tch.alone = i != SOMEBODY_CAME;
        tch_call(i == HIGHER_CALLS ? TCH_ME + 1 : TCH_ME - 1, i != LOWER_LOADS);
        CL_HandoverFrame();
        T_EQ(test_handover.connects, i == LOWER_CALLS ? 1u : 0u);
        T_EQ(tch.takes, 1u);
        tch_end();
    }
}

/* A replay recorded what the host said, and has no host. */
TEST(client_handover, a_watched_replay_hands_nothing_over) {
    uint8_t bytes[] = { HOST_TRANSFER_MOVED, 2, 0 };
    sizeBuf_t msg = { .data = bytes, .maxsize = sizeof(bytes), .cursize = sizeof(bytes) };
    tch_begin();
    CL_ParseHostTransfer(&msg, false);
    T_EQ(msg.readcount, 3u);
    T_ASSERT(!CL_HandoverMoved());
    tch_end();
}
