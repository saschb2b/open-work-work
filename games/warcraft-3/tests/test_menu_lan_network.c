/* test_menu_lan_network.c — the menu follows this computer's network while it runs (issue #2902): an open LAN list
 * searches at once when a VPN comes up, and a LAN host's lobby names the addresses the game is found at, again on
 * every change. Both used to know nothing of it. A fake client layer hands out the addresses and their serial. */
#include <string.h>

#include "test.h"
#include "../menu/menu_local.h"
#include "../menu/menu_screen.h"

void test_glue_setup(void);
void test_glue_tick(uint32_t msec);

static struct {
    cstring_t addresses;
    uint32_t serial, probes;
} mln;

static void mln_probe(void) { mln.probes++; }
static uint32_t mln_count(void) { return 0; }
static uint32_t mln_addresses(string_t out, uint32_t size) {
    if (out && size) snprintf(out, size, "%s", mln.addresses);
    return mln.serial;
}

/* A guest's lobby: the client holds the host's address, as after Join (menu_lobby_chat's and lobby_arrows' way). */
static cstring_t (*mln_cvar)(cstring_t name, cstring_t fallback);
static cstring_t mln_guest_cvar(cstring_t name, cstring_t fallback) {
    return !strcmp(name, "connect") ? "192.0.2.1" : mln_cvar(name, fallback);
}

static void mln_setup(void) {
    test_glue_setup();
    mi.LAN_RefreshServers = mln_probe, mi.LAN_NumServers = mln_count, mi.LAN_Addresses = mln_addresses;
    mln = (typeof(mln)){ .addresses = "192.168.1.20", .serial = 1 };
}

static uint32_t mln_says(cstring_t text) {
    frameDef_t const *chat = UI_FindFrame("ChatTextArea");
    uint32_t n = 0;
    for (cstring_t p = chat ? chat->Text : NULL; p && (p = strstr(p, text)); p++) n++;
    return n;
}

TEST(menu_lan_network, an_open_list_searches_at_once_when_the_network_changes) {
    menuImport_t saved = mi;

    mln_setup();
    Cmd_ExecuteString("menu_joinserver");
    test_glue_tick(667);
    test_glue_tick(1000);
    T_ASSERT(UI_GetCurrentScreen() == &lanJoinScreen);
    test_glue_tick(2000); /* a periodic search, so the next one is two seconds away */
    uint32_t const probes = mln.probes;
    test_glue_tick(16);
    T_EQ(mln.probes, probes);
    mln.serial++;
    test_glue_tick(16);
    T_EQ(mln.probes, probes + 1);
    test_glue_tick(16);
    T_EQ(mln.probes, probes + 1); /* once for each change */
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}

TEST(menu_lan_network, the_hosts_lobby_names_its_addresses_and_every_change) {
    menuImport_t saved = mi;

    mln_setup();
    Cmd_ExecuteString("menu_host_lobby");
    test_glue_tick(667);
    test_glue_tick(1000);
    T_ASSERT(UI_GetCurrentScreen() == &gameSetupScreen);
    T_EQ(mln_says("find this game at 192.168.1.20. It leaves their list once it starts."), 1u);
    test_glue_tick(16);
    T_EQ(mln_says("find this game at"), 1u);

    mln.addresses = "26.1.2.3, 192.168.1.20", mln.serial++;
    test_glue_tick(16);
    T_EQ(mln_says("Your network changed. Players now find this game at 26.1.2.3, 192.168.1.20."), 1u);

    mln.addresses = "", mln.serial++;
    test_glue_tick(16);
    test_glue_tick(16);
    T_EQ(mln_says("has no network"), 1u);
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}

TEST(menu_lan_network, a_guests_lobby_names_no_address) {
    menuImport_t saved = mi;

    mln_setup();
    mln_cvar = mi.Cvar_String, mi.Cvar_String = mln_guest_cvar;
    Cmd_ExecuteString("menu_host_lobby");
    test_glue_tick(667);
    test_glue_tick(1000);
    T_ASSERT(UI_GetCurrentScreen() == &gameSetupScreen);
    T_EQ(mln_says("this game"), 0u);
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}
