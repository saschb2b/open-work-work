/* sv_handover.h — a LAN game goes on at a guest's machine when its host leaves or is lost
 * (docs/architecture/host-migration.md): the machine that has the game (server/sv_handover.c) and the one that takes it
 * over (server/sv_takeover.c). What the client asks of both is in common/server_api.h. Included by server.h after
 * client_t. */
#ifndef sv_handover_h
#define sv_handover_h

#include "server.h" /* client_t, for a file that includes this one first */
#include "common/host_transfer.h"

// sv_handover.c
void SV_HandoverFrame(void);
void SV_HandoverReset(void);
void SV_HandoverDrop(client_t const *client);
bool SV_HandoverHolds(void);
bool SV_HandoverMoved(void);
void SV_HandoverAnswer(client_t *client, bool holds);
void SV_HandoverCalled(uint32_t player, cstring_t text);
// sv_takeover.c
void SV_TakeOverCall(void);
void SV_TakeOverFrame(void);
void SV_TakeOverReset(void);

#endif
