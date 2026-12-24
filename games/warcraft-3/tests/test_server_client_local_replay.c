/* A score viewer can press OK while the guest is still downloading. Keep the host alive to answer getsave. */
#include "test.h"
#include "server/server.h"
#include "common/server_api.h"
#include "../../../client/client.h"

uint32_t Test_OfferReplay(void);
void Test_EndReplayOffer(void);
void Test_ReplayGuestOffer(cstring_t name);

static unsigned receipts;
static void Received(edict_t *ent, gameStorageKind_t kind) {
    T_ASSERT(ent == svs.clients[1].edict);
    T_EQ(kind, GAME_STORAGE_REPLAY);
    receipts++;
}

TEST(server_save_transfer, early_continue_waits_for_the_guests_replay_receipt) {
    sessionRequest_t request;
    char crc[16];
    edict_t player = { 0 };
    struct game_export api = { .ClientStorageReady = Received }, *old = ge;
    snprintf(crc, sizeof(crc), "%08x", Test_OfferReplay());
    ge = &api;
    svs.clients[1].edict = &player;
    receipts = 0;
    SV_RequestSession(SESSION_MENU, "menu_main");
    T_ASSERT(!SV_TakeSessionTransition(&request));
    SV_SaveReady_f(&svs.clients[1], 2, (cstring_t[]){ "saveready", "00000000" });
    T_EQ(receipts, 0u);
    T_ASSERT(!SV_TakeSessionTransition(&request));
    SV_SaveReady_f(&svs.clients[1], 2, (cstring_t[]){ "saveready", crc });
    T_EQ(receipts, 1u);
    T_ASSERT(SV_TakeSessionTransition(&request));
    T_ASSERT(!SV_TakeSessionTransition(&request));
    Test_EndReplayOffer();
    ge = old;
}

TEST(server_save_transfer, a_host_cannot_choose_a_named_replay_to_replace) {
    Test_ReplayGuestOffer("GuestOnly");
    Test_EndReplayOffer();
}

TEST(server_save_transfer, a_stalled_guest_cannot_hold_the_host_forever) {
    sessionRequest_t request;
    Test_OfferReplay();
    SV_RequestSession(SESSION_MENU, "menu_main");
    T_ASSERT(!SV_TakeSessionTransition(&request));
    svs.realtime += 60000;
    T_ASSERT(SV_TakeSessionTransition(&request));
    Test_EndReplayOffer();
}

/* Pieces go out for as long as the guest asks, and where they end up does not matter to the host. */
static void Gone(NETSOURCE src, int length, void const *data, netadr_t to) { (void)src, (void)length, (void)data, (void)to; }

/* Every machine is black once a player's OK asked for the menu. The exit waited for as long as pieces kept coming, so a
 * long game's replay over a slow link held the host and all its guests there for minutes (#3240). */
TEST(server_save_transfer, a_transfer_that_goes_on_holds_the_exit_only_a_moment) {
    sessionRequest_t request;
    uint32_t waited = 0;
    Test_OfferReplay();
    NET_SetPacketHook(Gone);
    svs.realtime += 60000; /* reading the scores is not waiting: the moment starts with the OK */
    SV_RequestSession(SESSION_MENU, "menu_main");
    while (!SV_TakeSessionTransition(&request) && waited < 60000) {
        svs.realtime += 100, waited += 100;
        SV_StorageTransferRequest(&svs.clients[1].netchan.remote_address, waited / 100);
    }
    T_ASSERT(waited > 0);
    T_ASSERT(waited <= 3000);
    T_EQ(request.type, SESSION_MENU);
    Test_EndReplayOffer();
}

/* A second request must not start the moment again: the pending exit is the one the players wait for. */
TEST(server_save_transfer, a_replaced_exit_keeps_the_first_ones_moment) {
    sessionRequest_t request;
    uint32_t waited = 0;
    Test_OfferReplay();
    while (waited < 60000) {
        SV_RequestSession(SESSION_MENU, "menu_main");
        if (SV_TakeSessionTransition(&request)) break;
        svs.realtime += 100, waited += 100;
    }
    T_ASSERT(waited <= 3000);
    Test_EndReplayOffer();
}

TEST(server_save_transfer, a_guest_that_leaves_ends_the_wait_for_its_replay) {
    sessionRequest_t request;
    Test_OfferReplay();
    SV_RequestSession(SESSION_MENU, "menu_main");
    T_ASSERT(!SV_TakeSessionTransition(&request));
    SV_StorageTransferDrop(&svs.clients[1]);
    T_ASSERT(SV_TakeSessionTransition(&request));
    Test_EndReplayOffer();
}
