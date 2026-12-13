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

TEST(server_save_transfer, transfer_progress_keeps_a_guest_alive_until_disconnect) {
    sessionRequest_t request;
    Test_OfferReplay();
    SV_RequestSession(SESSION_MENU, "menu_main");
    svs.realtime += 20000;
    SV_StorageTransferRequest(&svs.clients[1].netchan.remote_address, 1024);
    svs.realtime += 20000;
    T_ASSERT(!SV_TakeSessionTransition(&request));
    SV_StorageTransferDrop(&svs.clients[1]);
    T_ASSERT(SV_TakeSessionTransition(&request));
    Test_EndReplayOffer();
}
