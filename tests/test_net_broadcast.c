/*
 * test_net_broadcast.c - multi-interface LAN broadcast target collection (common/net.c):
 * deduplicates directed subnet broadcast addresses, filters zero/loopback, and respects capacity.
 */

#include "common/net.h"
#include "test.h"

#ifdef _WIN32
#include <winsock2.h>
#else
#include <arpa/inet.h>
#endif

static uint32_t net_ipv4(uint8_t a, uint8_t b, uint8_t c, uint8_t d) {
    return htonl(((uint32_t)a << 24) | ((uint32_t)b << 16) | ((uint32_t)c << 8) | (uint32_t)d);
}

TEST(net_broadcast, deduplicates_subnets_and_skips_loopback_and_zero) {
    uint32_t addrs[3] = { 0 };
    uint32_t n = 0;

    n = NET_AddBroadcastAddr(addrs, n, 3, 0);
    n = NET_AddBroadcastAddr(addrs, n, 3, net_ipv4(127, 0, 0, 1));
    n = NET_AddBroadcastAddr(addrs, n, 3, net_ipv4(127, 255, 255, 255));
    T_EQ(n, 0u);

    n = NET_AddBroadcastAddr(addrs, n, 3, net_ipv4(192, 168, 1, 255));
    n = NET_AddBroadcastAddr(addrs, n, 3, net_ipv4(192, 168, 1, 255)); /* duplicate ignored */
    n = NET_AddBroadcastAddr(addrs, n, 3, net_ipv4(10, 0, 0, 255));
    n = NET_AddBroadcastAddr(addrs, n, 3, net_ipv4(255, 255, 255, 255));
    n = NET_AddBroadcastAddr(addrs, n, 3, net_ipv4(172, 16, 0, 255)); /* capped at max=3 */

    T_EQ(n, 3u);
    T_EQ(addrs[0], net_ipv4(192, 168, 1, 255));
    T_EQ(addrs[1], net_ipv4(10, 0, 0, 255));
    T_EQ(addrs[2], net_ipv4(255, 255, 255, 255));
}
