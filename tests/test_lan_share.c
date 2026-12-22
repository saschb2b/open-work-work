/*
 * test_lan_share.c - one launcher copies the game files from another on the local network (common/lan_share.c,
 * docs/launcher-lan-share.md): what is shared, what a receiver writes, the search answer, and a host and receiver
 * over loopback with stand-in files under build/tests (never real game data): asked and allowed, declined, always
 * allowed, a cut copy resumed and a damaged piece fetched again.
 */

#include "common/lan_share.h"
#include "common/net.h"
#include "common/update.h"
#include "common/wc3data.h"
#include "test.h"

#include <SDL2/SDL.h>
#include <stdio.h>
#include <string.h>
#ifdef _WIN32
#include <process.h>
#include <winsock2.h>
#define lst_pid() _getpid()
#define lst_close(s) closesocket(s)
#else
#include <arpa/inet.h>
#include <sys/socket.h>
#include <unistd.h>
#define lst_pid() getpid()
#define lst_close(s) close(s)
#endif

#define LST_WAIT_MS 60000 // ms a step of the loopback copy may take before the test gives up; long only when it fails
#define LST_STOP_MS 2000  // ms a stop may take on a busy computer; a step between two looks at the stop takes far less
#define LST_BIG 1000000   // bytes of a file asked for LST_GETS times; small, as a sanitizer build hashes it for long
#define LST_GETS 100      // requests of a receiver that reads nothing: LST_BIG each, more than the sockets' buffers hold
#define LST_LONG 2000000000 // bytes of a sparse file whose hash takes longer than LST_STOP_MS in any build

static uint32_t lst_ipv4(uint8_t a, uint8_t b, uint8_t c, uint8_t d) {
    return htonl(((uint32_t)a << 24) | ((uint32_t)b << 16) | ((uint32_t)c << 8) | (uint32_t)d);
}

TEST(lan_share, only_loopback_private_and_link_local_addresses_are_answered) {
    T_ASSERT(LS_LocalAddress(lst_ipv4(127, 0, 0, 1)));
    T_ASSERT(LS_LocalAddress(lst_ipv4(10, 1, 2, 3)));
    T_ASSERT(LS_LocalAddress(lst_ipv4(172, 16, 0, 9)));
    T_ASSERT(LS_LocalAddress(lst_ipv4(172, 31, 255, 1)));
    T_ASSERT(LS_LocalAddress(lst_ipv4(192, 168, 178, 20)));
    T_ASSERT(LS_LocalAddress(lst_ipv4(169, 254, 1, 1)));
    T_ASSERT(!LS_LocalAddress(lst_ipv4(8, 8, 8, 8)));
    T_ASSERT(!LS_LocalAddress(lst_ipv4(172, 32, 0, 1)));
    T_ASSERT(!LS_LocalAddress(lst_ipv4(192, 169, 0, 1)));
    T_ASSERT(!LS_LocalAddress(lst_ipv4(26, 1, 2, 3)));
}

TEST(lan_share, a_receiver_writes_only_the_game_files_inside_its_folder) {
    char out[MAX_PATHLEN];
    T_ASSERT(LS_SafePath("War3.mpq", out, sizeof(out))); T_STREQ(out, "War3.mpq");
    T_ASSERT(LS_SafePath("war3xlocal.MPQ", out, sizeof(out)));
    T_ASSERT(LS_SafePath(".build.info", out, sizeof(out)));
    T_ASSERT(LS_SafePath("Maps\\FrozenThrone\\(2)EchoIsles.w3x", out, sizeof(out)));
    T_STREQ(out, "Maps/FrozenThrone/(2)EchoIsles.w3x");
    T_ASSERT(LS_SafePath("movies/HumanEd.mpq", out, sizeof(out)));
    cstring_t const bad[] = { "../War3.mpq", "/etc/passwd", "C:/War3.mpq", "Maps/../../War3.mpq", "Warcraft III.exe",
                              "Maps", "Data/data.000", "Save/Profile1/a.w3z", "War3.mpq/x", "", NULL };
    for (cstring_t const *b = bad; *b; b++) T_ASSERT(!LS_SafePath(*b, out, sizeof(out)));
}

TEST(lan_share, a_search_answer_names_the_computer_and_its_install) {
    lanShareSelf_t const self = { .id = "0123456789abcdef", .name = "DESK\nTOP" };
    lanSharePeer_t peer;
    char text[LS_MAX_LINE];
    T_ASSERT(LS_FormatAnswer(&self, "Reign of Chaos + The Frozen Throne (1.29.2)", 1350000000ull, text, sizeof(text)));
    T_ASSERT(LS_ParseAnswer(text, &peer));
    T_EQ((int)strlen(peer.id), LS_ID_SIZE - 1);
    T_ASSERT(!strstr(text, "0123456789abcdef")); /* whoever hears the answer could ask as an always allowed computer */
    T_STREQ(peer.name, "DESK TOP"); /* a newline in a name would split the answer */
    T_STREQ(peer.desc, "Reign of Chaos + The Frozen Throne (1.29.2)");
    T_EQ(peer.size, 1350000000ull);
    T_ASSERT(!LS_ParseAnswer("owwshare 2 5 0123456789abcdef\nX\nY", &peer)); /* another protocol */
    T_ASSERT(!LS_ParseAnswer("owwshare 1 5 0123\nX\nY", &peer));             /* a short id */
    T_ASSERT(!LS_ParseAnswer("owwshare 1 5 0123456789abcdef", &peer));       /* no name */
}

/* ------------------------------------------------------------------------------------------------ over loopback */

/* net_interfaces.c's watch asks net.c whether a game socket is open. This suite links the broadcast list without the
 * game's sockets, and the share never uses the watch. */
bool NET_IsConfigured(NETSOURCE netsrc) { (void)netsrc; return false; }

typedef struct {
    char root[MAX_PATHLEN / 2], install[MAX_PATHLEN], dest[MAX_PATHLEN];
    uint16_t port;
    lanShareSelf_t host, receiver;
} lstFix_t;

static uint32_t lst_no_networks(netInterface_t *out, uint32_t max) { (void)out, (void)max; return 0; }

static void lst_write(cstring_t dir, cstring_t rel, uint32_t size, uint8_t seed) {
    char path[MAX_PATHLEN * 2];
    snprintf(path, sizeof(path), "%s/%s", dir, rel);
    UPD_MakeDirs(path);
    FILE *f = fopen(path, "wb");
    T_NOT_NULL(f);
    FOR_LOOP(i, f ? size : 0) fputc((int)(uint8_t)(seed + i * 7 + i / 251), f);
    if (f) fclose(f);
}

/* Whether dest's copy of rel has install's bytes; false when either is missing. */
static bool lst_same(lstFix_t const *fix, cstring_t rel) {
    char a[MAX_PATHLEN * 2], b[MAX_PATHLEN * 2];
    uint8_t ha[32], hb[32];
    uint64_t sa = 0, sb = 0;
    snprintf(a, sizeof(a), "%s/%s", fix->install, rel), snprintf(b, sizeof(b), "%s/%s", fix->dest, rel);
    return UPD_Sha256File(a, ha, &sa) && UPD_Sha256File(b, hb, &sb) && sa == sb && !memcmp(ha, hb, 32);
}

static bool lst_exists(cstring_t dir, cstring_t rel) {
    char path[MAX_PATHLEN * 2];
    snprintf(path, sizeof(path), "%s/%s", dir, rel);
    FILE *f = fopen(path, "rb");
    return f ? (fclose(f), true) : false;
}

/* An install with two archives larger than a block, a map, and files that must stay behind; its own port so test
 * shards running at once do not meet. */
static void lst_setup(lstFix_t *fix) {
    *fix = (lstFix_t){ .port = (uint16_t)(20000 + lst_pid() % 6000), .host = { "aaaaaaaaaaaaaaaa", "HOST" },
                       .receiver = { "bbbbbbbbbbbbbbbb", "RECEIVER" } };
    snprintf(fix->root, sizeof(fix->root), "build/tests/lan_share_%d", (int)lst_pid());
    snprintf(fix->install, sizeof(fix->install), "%s/install", fix->root);
    snprintf(fix->dest, sizeof(fix->dest), "%s/copy", fix->root);
    UPD_RemoveTree(fix->root);
    lst_write(fix->install, "War3.mpq", 200000, 1);
    lst_write(fix->install, "War3x.mpq", 150001, 2);
    lst_write(fix->install, "Maps/Test/(2)Test.w3x", 5000, 3);
    lst_write(fix->install, "Warcraft III.exe", 100, 4);
    lst_write(fix->install, "Data/data.000", 100, 5);
    NET_SetInterfaceHook(lst_no_networks);
    char name[LS_NAME_SIZE];
    LS_ComputerName(name, sizeof(name)); /* starts Winsock, which a test's own sockets need too */
}

static void lst_done(lstFix_t *fix) {
    lanShareCopyStatus_t status;
    LS_Shutdown();
    LS_CopyStatus(&status);
    T_EQ(status.state, LSC_IDLE);
    T_ASSERT(!LS_HostRunning());
    NET_SetInterfaceHook(NULL);
    UPD_RemoveTree(fix->root);
}

/* Search until the host answers. */
static bool lst_find(lstFix_t *fix, lanSharePeer_t *peer) {
    for (uint32_t start = SDL_GetTicks(), now = start; now - start < LST_WAIT_MS; now = SDL_GetTicks()) {
        LS_HostFrame();
        LS_Search(&fix->receiver, fix->port, now);
        if (LS_Peers(peer, 1)) return true;
        SDL_Delay(5);
    }
    return false;
}

/* Run the copy to its end, answering the host's question with `allow` (the question must come when `asked`). */
static lanShareCopyState_t lst_copy(lstFix_t *fix, lanSharePeer_t const *peer, bool asked, bool allow) {
    lanShareCopyStatus_t status = { 0 };
    lanShareRequest_t request;
    bool was_asked = false;
    T_ASSERT(LS_CopyStart(&fix->receiver, peer, fix->dest));
    for (uint32_t start = SDL_GetTicks(); SDL_GetTicks() - start < LST_WAIT_MS; SDL_Delay(5)) {
        if (LS_HostPending(&request)) {
            was_asked = true;
            T_STREQ(request.name, "RECEIVER");
            T_STREQ(request.id, "bbbbbbbbbbbbbbbb");
            T_ASSERT(LS_HostAnswer(&request, allow, false));
        }
        LS_CopyStatus(&status);
        if (status.state >= LSC_DONE) break;
    }
    T_EQ(was_asked, asked);
    return status.state;
}

TEST(lan_share, an_allowed_copy_brings_the_game_files_and_leaves_the_rest) {
    lstFix_t fix;
    lanSharePeer_t peer;
    lanShareCopyStatus_t status;
    lst_setup(&fix);
    T_ASSERT(LS_HostStart(&fix.host, fix.install, "Reign of Chaos + The Frozen Throne", "", fix.port));
    T_ASSERT(lst_find(&fix, &peer));
    T_STREQ(peer.name, "HOST");
    T_EQ(peer.size, 355001ull); /* the two archives and the map, not the executable or Data */
    T_EQ(lst_copy(&fix, &peer, true, true), LSC_DONE);
    LS_CopyStatus(&status);
    T_EQ(status.done, 355001ull);
    T_EQ(status.total, 355001ull);
    T_ASSERT(lst_same(&fix, "War3.mpq"));
    T_ASSERT(lst_same(&fix, "War3x.mpq"));
    T_ASSERT(lst_same(&fix, "Maps/Test/(2)Test.w3x"));
    T_ASSERT(!lst_exists(fix.dest, "Warcraft III.exe"));
    T_ASSERT(!lst_exists(fix.dest, "Data/data.000"));
    lst_done(&fix);
}

TEST(lan_share, a_declined_copy_writes_nothing) {
    lstFix_t fix;
    lanSharePeer_t peer;
    lst_setup(&fix);
    T_ASSERT(LS_HostStart(&fix.host, fix.install, "Reign of Chaos", "", fix.port));
    T_ASSERT(lst_find(&fix, &peer));
    T_EQ(lst_copy(&fix, &peer, true, false), LSC_DECLINED);
    T_ASSERT(!lst_exists(fix.dest, "War3.mpq"));
    lst_done(&fix);
}

TEST(lan_share, an_always_allowed_computer_is_not_asked) {
    lstFix_t fix;
    lanSharePeer_t peer;
    lst_setup(&fix);
    T_ASSERT(LS_HostStart(&fix.host, fix.install, "Reign of Chaos", "cccccccccccccccc bbbbbbbbbbbbbbbb", fix.port));
    T_ASSERT(lst_find(&fix, &peer));
    T_EQ(lst_copy(&fix, &peer, false, true), LSC_DONE);
    T_ASSERT(lst_same(&fix, "War3.mpq"));
    lst_done(&fix);
}

/* A copy cut halfway through War3.mpq goes on from its .part; a .part with a wrong byte is fetched again whole. */
TEST(lan_share, a_cut_copy_resumes_and_a_damaged_piece_is_fetched_again) {
    lstFix_t fix;
    lanSharePeer_t peer;
    lst_setup(&fix);
    lst_write(fix.dest, "War3.mpq.part", 100000, 1);   /* the first half of War3.mpq, as the host has it */
    lst_write(fix.dest, "War3x.mpq.part", 70000, 99);  /* bytes War3x.mpq does not have */
    T_ASSERT(LS_HostStart(&fix.host, fix.install, "Reign of Chaos", "bbbbbbbbbbbbbbbb", fix.port));
    T_ASSERT(lst_find(&fix, &peer));
    T_EQ(lst_copy(&fix, &peer, false, true), LSC_DONE);
    T_ASSERT(lst_same(&fix, "War3.mpq"));
    T_ASSERT(lst_same(&fix, "War3x.mpq"));
    T_ASSERT(!lst_exists(fix.dest, "War3.mpq.part"));
    T_ASSERT(!lst_exists(fix.dest, "War3x.mpq.part"));
    lst_done(&fix);
}

/* A War3.mpq of another patch already in the folder is the player's own: the copy stops instead of replacing it. */
TEST(lan_share, a_copy_never_writes_over_another_file_of_the_same_name) {
    lstFix_t fix;
    lanSharePeer_t peer;
    lanShareCopyStatus_t status;
    char path[MAX_PATHLEN * 2];
    uint8_t sha[32], before[32];
    uint64_t size = 0;
    lst_setup(&fix);
    lst_write(fix.dest, "War3.mpq", 1234, 77);
    snprintf(path, sizeof(path), "%s/War3.mpq", fix.dest);
    T_ASSERT(UPD_Sha256File(path, before, &size));
    T_ASSERT(LS_HostStart(&fix.host, fix.install, "Reign of Chaos", "bbbbbbbbbbbbbbbb", fix.port));
    T_ASSERT(lst_find(&fix, &peer));
    T_EQ(lst_copy(&fix, &peer, false, true), LSC_FAILED);
    LS_CopyStatus(&status);
    T_ASSERT(strstr(status.error, "already has another War3.mpq") != NULL);
    T_ASSERT(UPD_Sha256File(path, sha, &size) && size == 1234 && !memcmp(sha, before, sizeof(sha)));
    lst_done(&fix);
}

/* "Always allow this computer" answers the request in front of the player and lets the next one through unasked. */
TEST(lan_share, always_allow_spares_the_next_request) {
    lstFix_t fix;
    lanSharePeer_t peer;
    lanShareRequest_t request;
    lanShareCopyStatus_t status = { 0 };
    lst_setup(&fix);
    T_ASSERT(LS_HostStart(&fix.host, fix.install, "Reign of Chaos", "", fix.port));
    T_ASSERT(lst_find(&fix, &peer));
    T_ASSERT(LS_CopyStart(&fix.receiver, &peer, fix.dest));
    for (uint32_t start = SDL_GetTicks(); SDL_GetTicks() - start < LST_WAIT_MS && status.state < LSC_DONE; SDL_Delay(5)) {
        if (LS_HostPending(&request)) LS_HostAnswer(&request, true, true);
        LS_CopyStatus(&status);
    }
    T_EQ(status.state, LSC_DONE);
    LS_CopyForget();
    UPD_RemoveTree(fix.dest);
    T_EQ(lst_copy(&fix, &peer, false, true), LSC_DONE);
    lst_done(&fix);
}

/* The system's folder picker stops the launcher's frames while it is open. The launchers found before it are still
 * listed after it, and only one that stays silent while the search runs goes. */
TEST(lan_share, a_search_that_stood_still_keeps_what_it_found) {
    lstFix_t fix;
    lanSharePeer_t peer;
    uint32_t now;
    lst_setup(&fix);
    T_ASSERT(LS_HostStart(&fix.host, fix.install, "Reign of Chaos", "", fix.port));
    T_ASSERT(lst_find(&fix, &peer));
    LS_HostStop();
    now = SDL_GetTicks() + 60000; /* a minute in the picker */
    LS_Search(&fix.receiver, fix.port, now);
    T_EQ(LS_Peers(&peer, 1), 1u);
    for (uint32_t t = 0; t <= LS_PEER_MS; t += 100) LS_Search(&fix.receiver, fix.port, now + t);
    T_EQ(LS_Peers(&peer, 1), 0u);
    lst_done(&fix);
}

/* Run until the copy is in `state` or later, or a request waits (asked). */
static void lst_until(lanShareCopyState_t state, bool asked) {
    lanShareCopyStatus_t status = { 0 };
    lanShareRequest_t request;
    for (uint32_t start = SDL_GetTicks(); SDL_GetTicks() - start < LST_WAIT_MS; SDL_Delay(1)) {
        LS_CopyStatus(&status);
        if (asked ? LS_HostPending(&request) : status.state >= state) return;
    }
    T_ASSERT(!"the copy got there in time");
}

/* A connection to the host of the test's own that sent `text`, for receivers this launcher's code never is. */
static int lst_connect(lstFix_t const *fix, cstring_t text) {
    struct sockaddr_in to = { .sin_family = AF_INET, .sin_port = htons(fix->port),
                              .sin_addr.s_addr = lst_ipv4(127, 0, 0, 1) };
    int const s = (int)socket(AF_INET, SOCK_STREAM, 0);
    T_ASSERT(!connect(s, (struct sockaddr *)&to, sizeof(to)));
    T_EQ((int)send(s, text, (int)strlen(text), 0), (int)strlen(text));
    return s;
}

/* A receiver that asks for the first file LST_GETS times and reads nothing, once the host sends to it. */
static int lst_connect_stalled(lstFix_t const *fix) {
    lanShareHostStatus_t status = { 0 };
    char text[64 + LST_GETS * 8] = "hello 1 bbbbbbbbbbbbbbbb\nSTALLED\n";
    FOR_LOOP(i, LST_GETS) strlcat(text, "get 0 0\n", sizeof(text));
    int const s = lst_connect(fix, text);
    for (uint32_t start = SDL_GetTicks(); !(status.active && status.sent) && SDL_GetTicks() - start < LST_WAIT_MS;) {
        SDL_Delay(5);
        LS_HostStatus(&status);
    }
    T_ASSERT(status.active && status.sent > 0 && status.sent < (uint64_t)LST_GETS * LST_BIG);
    return s;
}

/* The receiver goes before the manifest, or stops in the middle of a file: the host's next send meets a closed
 * connection (EPIPE; SDL blocks SIGPIPE in the threads it starts). The host goes on and serves the next copy. */
TEST(lan_share, a_receiver_that_hangs_up_leaves_the_host_running) {
    lstFix_t fix;
    lanSharePeer_t peer;
    lst_setup(&fix);
    UPD_RemoveTree(fix.install);
    lst_write(fix.install, "War3Local.mpq", LST_BIG, 6); /* the one file: index 0 */
    T_ASSERT(LS_HostStart(&fix.host, fix.install, "Reign of Chaos", "bbbbbbbbbbbbbbbb", fix.port));
    FOR_LOOP(i, 3) lst_close(lst_connect(&fix, "hello 1 bbbbbbbbbbbbbbbb\nGONE\n"));
    lst_close(lst_connect_stalled(&fix));
    T_ASSERT(lst_find(&fix, &peer));
    T_ASSERT(LS_CopyStart(&fix.receiver, &peer, fix.dest));
    lst_until(LSC_COPYING, false);
    LS_CopyCancel();
    lst_until(LSC_DONE, false);
    LS_CopyForget();
    T_EQ(lst_copy(&fix, &peer, false, true), LSC_DONE);
    T_ASSERT(lst_same(&fix, "War3Local.mpq"));
    lst_done(&fix);
}

/* The receiver cancels while the host's player still reads the prompt: the prompt goes, instead of asking for a copy
 * nobody waits for until LS_ASK_MS. */
TEST(lan_share, a_request_taken_back_is_not_asked_any_longer) {
    lstFix_t fix;
    lanSharePeer_t peer;
    lanShareRequest_t request;
    lst_setup(&fix);
    T_ASSERT(LS_HostStart(&fix.host, fix.install, "Reign of Chaos", "", fix.port));
    T_ASSERT(lst_find(&fix, &peer));
    T_ASSERT(LS_CopyStart(&fix.receiver, &peer, fix.dest));
    lst_until(LSC_WAITING, true);
    LS_CopyCancel();
    lst_until(LSC_DONE, false);
    for (uint32_t start = SDL_GetTicks(); LS_HostPending(&request) && SDL_GetTicks() - start < 3000; SDL_Delay(5)) {}
    T_ASSERT(!LS_HostPending(&request));
    lst_done(&fix);
}

/* One computer asks and hangs up while another waits behind it: an Allow meant for the first does not reach the
 * second, whose own question comes. */
TEST(lan_share, an_answer_reaches_only_the_computer_it_was_for) {
    lstFix_t fix;
    lanShareRequest_t one = { 0 }, two = { 0 };
    char got[64] = "";
    lst_setup(&fix);
    T_ASSERT(LS_HostStart(&fix.host, fix.install, "Reign of Chaos", "", fix.port));
    int const first = lst_connect(&fix, "hello 1 cccccccccccccccc\nONE\n");
    lst_until(LSC_WAITING, true);
    T_ASSERT(LS_HostPending(&one));
    T_STREQ(one.name, "ONE");
    int const second = lst_connect(&fix, "hello 1 dddddddddddddddd\nTWO\n");
    lst_close(first);
    for (uint32_t start = SDL_GetTicks(); strcmp(two.name, "TWO") && SDL_GetTicks() - start < LST_WAIT_MS; SDL_Delay(5))
        LS_HostPending(&two);
    T_STREQ(two.name, "TWO");
    T_ASSERT(!LS_HostAnswer(&one, true, true));
    T_ASSERT(LS_HostPending(&two));
    T_ASSERT(LS_HostAnswer(&two, false, false));
    T_EQ((int)recv(second, got, sizeof(got) - 1, 0), 9);
    T_STREQ(got, "declined\n");
    lst_close(second);
    lst_done(&fix);
}

/* The host names files only by its own list: an index past it ends the connection, with nothing sent. A map whose name
 * a receiver would refuse is not listed, so it does not cost the player the whole copy. */
TEST(lan_share, a_host_sends_only_what_it_listed) {
    lstFix_t fix;
    char got[4096] = "";
    int n, used = 0;
    lst_setup(&fix);
#ifndef _WIN32
    lst_write(fix.install, "Maps/bad\nname.w3x", 10, 1);
#endif
    T_ASSERT(LS_HostStart(&fix.host, fix.install, "Reign of Chaos", "bbbbbbbbbbbbbbbb", fix.port));
    int const s = lst_connect(&fix, "hello 1 bbbbbbbbbbbbbbbb\nNOSY\nget 3 0\n");
    while (used < (int)sizeof(got) - 1 && (n = (int)recv(s, got + used, (int)sizeof(got) - 1 - used, 0)) > 0) used += n;
    got[used] = '\0';
    T_ASSERT(!strncmp(got, "allowed\nmanifest 3\n", 19));
    T_ASSERT(strstr(got, "end\n") != NULL && strstr(got, "data ") == NULL);
    T_ASSERT(strstr(got, "exe") == NULL && strstr(got, "bad") == NULL);
    lst_close(s);
    lst_done(&fix);
}

/* A host of the test's own, for answers this launcher's never gives: starts a copy from it, returns the connection. */
static int lst_accept(lstFix_t const *fix) {
    lanSharePeer_t const peer = { .addr = lst_ipv4(127, 0, 0, 1), .port = fix->port, .size = 3, .name = "OTHER" };
    struct sockaddr_in const at = { .sin_family = AF_INET, .sin_port = htons(fix->port),
                                    .sin_addr.s_addr = lst_ipv4(127, 0, 0, 1) };
    int const on = 1, door = (int)socket(AF_INET, SOCK_STREAM, 0);
    setsockopt(door, SOL_SOCKET, SO_REUSEADDR, (char const *)&on, sizeof(on));
    T_ASSERT(!bind(door, (struct sockaddr const *)&at, sizeof(at)) && !listen(door, 1));
    T_ASSERT(LS_CopyStart(&fix->receiver, &peer, fix->dest));
    int const s = (int)accept(door, NULL, NULL);
    lst_close(door);
    return s;
}

/* The answer "allowed" shows at once, before the hashes of a whole install are ready, and a manifest with a path
 * outside the folder ends the copy with nothing written. */
TEST(lan_share, a_receiver_knows_it_was_allowed_and_takes_no_path_outside) {
    lstFix_t fix;
    lanShareCopyStatus_t status;
    char line[256];
    lst_setup(&fix);
    int const s = lst_accept(&fix);
    lst_until(LSC_WAITING, false);
    LS_CopyStatus(&status);
    T_EQ(status.state, LSC_WAITING);
    T_EQ((int)send(s, "allowed\n", 8, 0), 8);
    lst_until(LSC_CHECKING, false);
    LS_CopyStatus(&status);
    T_EQ(status.state, LSC_CHECKING);
    int const size = snprintf(line, sizeof(line), "manifest 1\n3 %064d Maps/../../War3.mpq\nend\n", 0);
    T_EQ((int)send(s, line, size, 0), size);
    lst_until(LSC_DONE, false);
    LS_CopyStatus(&status);
    T_EQ(status.state, LSC_FAILED);
    T_ASSERT(!lst_exists(fix.root, "War3.mpq") && !lst_exists(fix.dest, "War3.mpq"));
    lst_close(s);
    lst_done(&fix);
}

/* A receiver that takes the manifest and then reads nothing: switching sharing off does not wait for it. */
TEST(lan_share, sharing_stops_at_once_beside_a_stalled_receiver) {
    lstFix_t fix;
    lanShareHostStatus_t status = { 0 };
    lst_setup(&fix);
    UPD_RemoveTree(fix.install);
    lst_write(fix.install, "War3.mpq", LST_BIG, 6); /* the one file: index 0 */
    T_ASSERT(LS_HostStart(&fix.host, fix.install, "Reign of Chaos", "bbbbbbbbbbbbbbbb", fix.port));
    int const s = lst_connect_stalled(&fix);
    SDL_Delay(500); /* the sockets' buffers fill and the host waits to send more */
    LS_HostStatus(&status);
    T_ASSERT(status.active && status.sent > 0 && status.sent < (uint64_t)LST_GETS * LST_BIG);
    uint32_t const start = SDL_GetTicks();
    LS_HostStop();
    T_ASSERT(SDL_GetTicks() - start < LST_STOP_MS);
    lst_close(s);
    lst_done(&fix);
}

TEST(lan_share, a_stopped_hash_reads_no_further) {
    lstFix_t fix;
    char path[MAX_PATHLEN * 2];
    uint8_t whole[32], sha[32];
    uint64_t size = 0;
    atomic_bool stop = false;
    lst_setup(&fix);
    snprintf(path, sizeof(path), "%s/War3.mpq", fix.install);
    T_ASSERT(UPD_Sha256File(path, whole, &size));
    T_ASSERT(UPD_Sha256FileUntil(path, sha, &size, &stop));
    T_ASSERT(size == 200000 && !memcmp(sha, whole, sizeof(sha)));
    atomic_store(&stop, true);
    T_ASSERT(!UPD_Sha256FileUntil(path, sha, &size, &stop));
    T_EQ(size, 0ull);
    lst_done(&fix);
}

#ifndef _WIN32 /* a file with a hole takes no room and no time to write here; NTFS would write all of its zeros */
static void lst_hole(cstring_t dir, cstring_t rel, long size) {
    char path[MAX_PATHLEN * 2];
    snprintf(path, sizeof(path), "%s/%s", dir, rel);
    UPD_MakeDirs(path);
    FILE *f = fopen(path, "wb");
    T_ASSERT(f && !fseek(f, size - 1, SEEK_SET) && fputc(0, f) == 0);
    if (f) fclose(f);
}

static long lst_size(cstring_t dir, cstring_t rel) {
    char path[MAX_PATHLEN * 2];
    snprintf(path, sizeof(path), "%s/%s", dir, rel);
    FILE *f = fopen(path, "rb");
    long const size = f && !fseek(f, 0, SEEK_END) ? ftell(f) : -1;
    if (f) fclose(f);
    return size;
}

/* A game archive takes seconds to hash. Switching sharing off and closing the launcher wait for the host's thread, so
 * the window stood still until the archive it was on was done. */
TEST(lan_share, sharing_stops_at_once_while_it_hashes_a_long_file) {
    lstFix_t fix;
    char got[16] = "";
    lst_setup(&fix);
    UPD_RemoveTree(fix.install);
    lst_hole(fix.install, "War3.mpq", LST_LONG);
    T_ASSERT(LS_HostStart(&fix.host, fix.install, "Reign of Chaos", "bbbbbbbbbbbbbbbb", fix.port));
    int const s = lst_connect(&fix, "hello 1 bbbbbbbbbbbbbbbb\nLAPTOP\n");
    T_EQ((int)recv(s, got, 8, 0), 8);
    T_STREQ(got, "allowed\n");
    SDL_Delay(200); /* the host starts to hash after that line */
    uint32_t const start = SDL_GetTicks();
    LS_HostStop();
    T_ASSERT(SDL_GetTicks() - start < LST_STOP_MS);
    lst_close(s);
    lst_done(&fix);
}

/* Cancel while the receiver checks a file that arrived whole: the copy ends at once, and the piece stays for Copy
 * Again. A check cut short says nothing about the file, so it is not the damaged piece that goes. */
TEST(lan_share, a_copy_cancelled_while_it_checks_a_file_keeps_the_piece) {
    lstFix_t fix;
    lanShareCopyStatus_t status;
    char text[256], got[256] = "";
    int n, used = 0;
    lst_setup(&fix);
    lst_hole(fix.dest, "War3.mpq.part", LST_LONG);
    int const s = lst_accept(&fix);
    int const size = snprintf(text, sizeof(text), "allowed\nmanifest 1\n%d %064d War3.mpq\nend\n", LST_LONG, 0);
    T_EQ((int)send(s, text, size, 0), size);
    while (!strstr(got, "get 0 2000000000\n") && (n = (int)recv(s, got + used, (int)sizeof(got) - 1 - used, 0)) > 0)
        used += n;
    T_ASSERT(strstr(got, "get 0 2000000000\n") != NULL); /* the whole piece is there: only the check is left */
    T_EQ((int)send(s, "data 0\n", 7, 0), 7);
    SDL_Delay(200); /* the receiver reads that and starts the check */
    uint32_t const start = SDL_GetTicks();
    LS_CopyCancel();
    lst_until(LSC_DONE, false);
    T_ASSERT(SDL_GetTicks() - start < LST_STOP_MS);
    LS_CopyStatus(&status);
    T_EQ(status.state, LSC_CANCELLED);
    T_EQ(lst_size(fix.dest, "War3.mpq.part"), (long)LST_LONG);
    T_ASSERT(!lst_exists(fix.dest, "War3.mpq"));
    lst_close(s);
    lst_done(&fix);
}
#endif

TEST(lan_share, a_computer_has_a_one_line_name) {
    char name[LS_NAME_SIZE];
    LS_ComputerName(name, sizeof(name));
    T_ASSERT(name[0] != '\0');
    T_ASSERT(strchr(name, '\n') == NULL && strchr(name, '.') == NULL);
}

TEST(lan_share, a_launcher_that_does_not_share_is_not_found) {
    lstFix_t fix;
    lanSharePeer_t peer;
    lst_setup(&fix);
    for (uint32_t start = SDL_GetTicks(), now = start; now - start < 300; now = SDL_GetTicks()) {
        LS_Search(&fix.receiver, fix.port, now);
        SDL_Delay(10);
    }
    T_EQ(LS_Peers(&peer, 1), 0u);
    lst_done(&fix);
}
