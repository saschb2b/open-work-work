#ifndef test_xfer_link_h
#define test_xfer_link_h

/* test_xfer_link.h - a host and a guest in one process, for tests of what the guest fetches from the host in pieces
 * (server/sv_xfer.c, client/cl_mapxfer.c). A packet hook queues what either machine sends, and test_link_run hands it to
 * the other one's real entry point, in order. One datagram can get lost, come twice, be overtaken by the ones behind it
 * or arrive with a wrong byte. Each file that includes this has a link of its own. */
#include <string.h>
#include <arpa/inet.h>

#include "test.h"
#include "common/shared.h"
#include "../../../common/net.h"
#include "../../../client/client.h"
#include "server/server.h"

void test_client_stubs_set_fs_root(cstring_t root);
extern uint32_t test_client_realtime;

#define TEST_LINK_GUEST 1                          // the guest's index in svs.clients; the host's own player is client 0
#define TEST_LINK_SLOTS (2 * BZ_MAPXFER_BURST + 8) // datagrams in flight: a LAN window twice, for a request that comes
                                                   // twice, and a few sequenced ones

/* What happens to one datagram on its way. */
typedef enum { LINK_WHOLE, LINK_LOST, LINK_TWICE, LINK_LATE, LINK_DAMAGED, LINK_FAULTS } linkFault_t;

static struct {
    uint32_t head, count;       /* the queue */
    uint32_t sent, asked;       /* datagrams that left it so far, and the guest's among them */
    uint32_t number;            /* the one with a fault, from 1; 0 for none */
    linkFault_t fault;
    NETSOURCE src[TEST_LINK_SLOTS];
    uint32_t size[TEST_LINK_SLOTS];
    uint8_t data[TEST_LINK_SLOTS][NETCHAN_DATAGRAM_SIZE];
    PATHSTR host, guest;        /* each machine's folder */
    netadr_t host_adr, guest_adr;
} test_link;

/* A byte of a file on its way: it depends on its offset, so a piece stored at the wrong place changes the CRC-32, and
 * zlib makes such bytes no smaller, so they take as many pieces packed as they do unpacked. */
static inline uint8_t test_link_byte(uint32_t offset) {
    uint32_t x = offset * 2654435761u;
    x ^= x >> 15, x *= 2246822519u;
    return (uint8_t)(x ^ (x >> 13));
}

static inline void test_link_push(NETSOURCE src, void const *data, uint32_t size) {
    bool const fits = test_link.count < TEST_LINK_SLOTS && size <= NETCHAN_DATAGRAM_SIZE;
    uint32_t const i = (test_link.head + test_link.count) % TEST_LINK_SLOTS;
    T_ASSERT(fits);
    if (!fits) return;
    test_link.src[i] = src, test_link.size[i] = size, test_link.count++;
    memcpy(test_link.data[i], data, size);
}

static inline void test_link_hook(NETSOURCE src, int length, void const *data, netadr_t to) {
    if (to.type != NA_LOOPBACK) test_link_push(src, data, (uint32_t)length);
}

/* The bytes of the next datagram, for a test that reads one itself. */
static inline uint8_t const *test_link_next(uint32_t *size) {
    *size = test_link.count ? test_link.size[test_link.head] : 0;
    return test_link.data[test_link.head];
}

/* One datagram reaches the other machine, which works in its own folder. */
static inline void test_link_arrive(NETSOURCE src, uint8_t const *data, uint32_t size) {
    static uint8_t copy[NETCHAN_DATAGRAM_SIZE];
    client_t *guest = &svs.clients[TEST_LINK_GUEST];
    sizeBuf_t msg = { .data = copy, .maxsize = sizeof(copy), .cursize = size };
    bool const oob = size >= 4 && !memcmp(data, "\xff\xff\xff\xff", 4);
    memcpy(copy, data, size);
    test_client_stubs_set_fs_root(src == NS_CLIENT ? test_link.host : test_link.guest);
    if (src == NS_CLIENT && oob) SV_ConnectionlessPacket(&test_link.guest_adr, &msg);
    else if (src == NS_CLIENT && Netchan_Process(&guest->netchan, &msg)) SV_ParseClientMessage(&msg, guest);
    else if (src == NS_SERVER && oob) (void)CL_MapTransferPacket(&test_link.host_adr, &msg);
    else if (src == NS_SERVER && Netchan_Process(&cls.netchan, &msg)) CL_ParseServerMessage(&msg);
}

/* Hand over at most `most` datagrams, what they cause included; returns how many went. */
static inline uint32_t test_link_run(uint32_t most) {
    static uint8_t data[NETCHAN_DATAGRAM_SIZE];
    uint32_t done = 0;
    for (; test_link.count && done < most; done++) {
        uint32_t const i = test_link.head, size = test_link.size[i];
        NETSOURCE const src = test_link.src[i];
        linkFault_t const fault = ++test_link.sent == test_link.number ? test_link.fault : LINK_WHOLE;
        memcpy(data, test_link.data[i], size);
        test_link.head = (i + 1) % TEST_LINK_SLOTS, test_link.count--;
        test_link.asked += src == NS_CLIENT;
        if (fault == LINK_DAMAGED) data[size - 1] ^= 0x55;
        if (fault == LINK_LATE) test_link_push(src, data, size);
        else if (fault != LINK_LOST) test_link_arrive(src, data, size);
        if (fault == LINK_TWICE) test_link_arrive(src, data, size);
    }
    return done;
}

/* Time passes on a silent link: the guest asks again for a piece that did not come, and the host's keepalive (SV_Frame)
 * and its answer tell each machine what the other one missed, which it sends again with the next. */
static inline void test_link_wait(void) {
    struct netchan *host = &svs.clients[TEST_LINK_GUEST].netchan;
    CL_MapTransferFrame(); /* the frame the silence begins with */
    test_client_realtime += BZ_MAPXFER_RETRY;
    CL_MapTransferFrame();
    MSG_WriteByte(&host->message, svc_nop);
    Netchan_Transmit(NS_SERVER, host);
    test_link_run(UINT32_MAX);
    Netchan_Transmit(NS_CLIENT, &cls.netchan);
    test_link_run(UINT32_MAX);
}

/* A running game of the host's own player and a guest on the LAN, which are connected and have sent nothing yet. */
static inline void test_link_begin(void) {
    memset(&test_link, 0, sizeof(test_link));
    memset(&sv, 0, sizeof(sv)), memset(&svs, 0, sizeof(svs));
    test_link.host_adr = (netadr_t){ .type = NA_IP, .ip = { 192, 168, 1, 10 }, .port = htons(6112) };
    test_link.guest_adr = (netadr_t){ .type = NA_IP, .ip = { 192, 168, 1, 11 }, .port = htons(6113) };
    sv.state = ss_game, svs.num_clients = 2;
    FOR_LOOP(i, 2) {
        client_t *client = &svs.clients[i];
        client->state = cs_spawned, client->playernum = i;
        client->netchan.remote_address = i ? test_link.guest_adr : (netadr_t){ .type = NA_LOOPBACK };
        SZ_Init(&client->netchan.message, client->netchan.message_buf, MAX_MSGLEN);
        snprintf(client->name, sizeof(client->name), "%s", i ? "Guest" : "Host");
    }
    NET_SetPacketHook(test_link_hook);
    CL_MapTransferReset();
    memset(&cls.netchan, 0, sizeof(cls.netchan));
    SZ_Init(&cls.netchan.message, cls.netchan.message_buf, MAX_MSGLEN);
    cls.state = ca_active, cls.netchan.remote_address = test_link.host_adr;
}

static inline void test_link_end(void) {
    CL_MapTransferReset();
    SV_StorageTransferReset();
    SV_StartDataReset();
    NET_SetPacketHook(NULL);
    test_client_stubs_set_fs_root(NULL);
    cls.state = ca_disconnected, cls.netchan.remote_address = (netadr_t){ .type = NA_LOOPBACK };
    memset(&sv, 0, sizeof(sv)), memset(&svs, 0, sizeof(svs));
}

#endif
