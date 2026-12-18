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

static netInterface_t net_nets[NET_MAX_INTERFACES];
static uint32_t net_num;

static uint32_t net_hook(netInterface_t *out, uint32_t max) {
    uint32_t const n = net_num < max ? net_num : max;
    for (uint32_t i = 0; i < n; i++) out[i] = net_nets[i];
    return n;
}

static void net_add(uint8_t a, uint8_t b, uint8_t c, uint8_t d) {
    net_nets[net_num++] = (netInterface_t){ .addr = net_ipv4(a, b, c, d), .broadcast = net_ipv4(a, b, c, 255) };
}

/* A PC with 20 virtual adapters switches a VPN on: the search reaches the VPN's network, the last in the list, and
 * still 255.255.255.255. Sixteen targets used to be the most, so both were left out without a word (issue #2902). */
TEST(net_broadcast, a_network_added_behind_twenty_others_is_searched) {
    uint32_t out[NET_MAX_INTERFACES + 1];

    net_num = 0;
    for (uint8_t i = 0; i < 20; i++) net_add(10, 77, i, 1);
    NET_SetInterfaceHook(net_hook);
    T_EQ(NET_BroadcastTargets(out, NET_MAX_INTERFACES + 1), 21u);
    net_add(26, 1, 2, 3); /* Radmin VPN's range */
    T_EQ(NET_BroadcastTargets(out, NET_MAX_INTERFACES + 1), 22u);
    T_EQ(out[20], net_ipv4(26, 1, 2, 255));
    T_EQ(out[21], net_ipv4(255, 255, 255, 255));
    T_EQ(NET_BroadcastTargets(out, 4), 4u); /* 255.255.255.255 keeps its place in a full list */
    T_EQ(out[3], net_ipv4(255, 255, 255, 255));
    NET_SetInterfaceHook(NULL);
}

/* The watch reads the networks once a second while a UDP socket is open; an added or a removed one changes the serial
 * and the addresses, the same ones in another order do not. */
TEST(net_broadcast, the_watch_notices_an_added_and_a_removed_network) {
    char text[128];

    net_num = 0;
    net_add(192, 168, 1, 20);
    net_add(169, 254, 7, 7); /* an adapter without a network: no one finds a game there */
    NET_SetInterfaceHook(net_hook);
    NET_ConfigSource(NS_CLIENT, true);
    T_ASSERT(NET_IsConfigured(NS_CLIENT));
    uint32_t const first = NET_LocalAddresses(text, sizeof(text));
    T_ASSERT(first != 0);
    T_STREQ(text, "192.168.1.20");

    net_add(26, 1, 2, 3);
    NET_WatchInterfaces(500);
    T_EQ(NET_LocalAddresses(NULL, 0), first); /* not due yet */
    NET_WatchInterfaces(500);
    uint32_t const added = NET_LocalAddresses(text, sizeof(text));
    T_ASSERT(added != first);
    T_STREQ(text, "26.1.2.3, 192.168.1.20");
    NET_LocalAddresses(text, 20);
    T_STREQ(text, "26.1.2.3"); /* whole addresses only */

    netInterface_t const swap = net_nets[0];
    net_nets[0] = net_nets[2], net_nets[2] = swap;
    NET_WatchInterfaces(1000);
    T_EQ(NET_LocalAddresses(NULL, 0), added);

    net_num = 0;
    NET_WatchInterfaces(1000);
    T_ASSERT(NET_LocalAddresses(text, sizeof(text)) != added);
    T_STREQ(text, "");
    net_add(169, 254, 7, 7); /* alone it is two PCs on one cable */
    NET_WatchInterfaces(1000);
    NET_LocalAddresses(text, sizeof(text));
    T_STREQ(text, "169.254.7.7");

    NET_ConfigSource(NS_CLIENT, false);
    NET_SetInterfaceHook(NULL);
}
