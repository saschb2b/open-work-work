/* test_net_loop_bounds.c — a loopback packet larger than the reader's buffer is dropped, not copied past its end
 * (issue #439: a packet left queued by one test overran the next test's 16-byte buffer on the stack). */
#include "test.h"
#include "../common/common.h"

TEST(net, loopback_packet_larger_than_reader_buffer_is_dropped) {
    struct { uint8_t data[16], guard[64]; } buf;
    uint8_t big[64], small[2] = { 7, 9 };
    sizeBuf_t msg = { .data = buf.data, .maxsize = sizeof(buf.data) };
    netadr_t from;

    NET_ClearLoopPackets(NS_CLIENT);
    memset(big, 0xAB, sizeof(big));
    memset(buf.guard, 0x5A, sizeof(buf.guard));
    T_ASSERT(NET_SendPacket(NS_SERVER, sizeof(big), big, (netadr_t){ .type = NA_LOOPBACK }));
    T_ASSERT(NET_SendPacket(NS_SERVER, sizeof(small), small, (netadr_t){ .type = NA_LOOPBACK }));
    /* The oversize packet is skipped and the reader gets the next one, which fits. */
    T_EQ(NET_GetPacket(NS_CLIENT, &from, &msg), 2);
    T_EQ(from.type, NA_LOOPBACK);
    T_EQ(buf.data[0], 7);
    T_EQ(buf.data[1], 9);
    FOR_LOOP(i, sizeof(buf.guard)) T_EQ(buf.guard[i], 0x5A);
    T_EQ(NET_GetPacket(NS_CLIENT, &from, &msg), 0);

    /* A packet exactly as large as the buffer still arrives whole. */
    T_ASSERT(NET_SendPacket(NS_SERVER, sizeof(buf.data), big, (netadr_t){ .type = NA_LOOPBACK }));
    T_EQ(NET_GetPacket(NS_CLIENT, &from, &msg), (int)sizeof(buf.data));
    T_EQ(buf.data[15], 0xAB);
    T_EQ(buf.guard[0], 0x5A);
}
