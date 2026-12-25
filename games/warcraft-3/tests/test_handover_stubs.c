/* test_handover_stubs.c — see test_handover_stubs.h. Each function does what its namesake in client/cl_main.c or
 * client/cl_rejoin.c does to the state that client/cl_handover.c reads, and records the rest. */
#include <string.h>

#include "test_handover_stubs.h"

testHandover_t test_handover;

bool CL_RejoinCurrent(clRejoin_t *out) {
    *out = test_handover.own;
    return test_handover.knows;
}
void CL_RejoinStore(clRejoin_t const *entry) { test_handover.stored = *entry; }
bool CL_RejoinFind(cstring_t game, clRejoin_t *out) {
    if (!test_handover.knows || strcmp(game, test_handover.own.game)) return false;
    if (out) *out = test_handover.own;
    return true;
}
void CL_RejoinOffer(void) { Cvar_Set("cl_rejoin_game", test_handover.knows ? test_handover.own.game : ""); }

void CL_DisconnectInternal(cstring_t reason, bool notify, bool queue_menu) {
    (void)notify, (void)queue_menu;
    if (cls.state == ca_disconnected) return;
    test_handover.leaves++, test_handover.told = cls.state >= ca_connected;
    snprintf(test_handover.left_for, sizeof(test_handover.left_for), "%s", reason);
    CL_MapTransferReset();
    CL_HandoverReset();
    memset(cl.groups, 0, sizeof(cl.groups)); /* CL_ClearState */
    cls.netchan.remote_address = (netadr_t){ 0 };
    cls.state = ca_disconnected;
}
void CL_UseLoopback(void) {
    if (cls.netchan.remote_address.type == NA_LOOPBACK) return;
    CL_DisconnectInternal("Starting a local game.", false, false);
    cls.netchan.remote_address = (netadr_t){ .type = NA_LOOPBACK };
}
bool CL_ConnectRejoin(cstring_t host, unsigned short port, clRejoin_t const *rejoin) {
    (void)port;
    test_handover.connects++;
    snprintf(test_handover.went_to, sizeof(test_handover.went_to), "%s", host);
    if (test_handover.unreachable || strcmp(rejoin->token, test_handover.own.token)) return false;
    cls.state = ca_connecting;
    return true;
}
void CL_PrepareSessionMap(cstring_t map) { CL_BeginLoadingMap(map); }
