#ifndef COMMON_SERVER_API_H
#define COMMON_SERVER_API_H

#include "shared.h"
#include "net.h"
#include "session.h"

void SV_Init(void);
void SV_Frame(uint32_t msec);
void SV_FrameWorker(uint32_t msec);
bool SV_ProcessPendingRequests(void);
void SV_ApplyDeferredPauseCvar(void);
void SV_RequestSession(sessionAction_t action, cstring_t arg);
bool SV_TakeSessionTransition(sessionRequest_t *request);
/* BeforeMap (optional) is process-local preparation after validation, not a
 * game import. It must not run another request, command buffer or server tick. */
bool SV_ExecuteSessionTransition(sessionRequest_t const *request, void (*before_map)(cstring_t));
void SV_InitGameProgs(void);
void SV_Map(cstring_t mapFilename);
bool SV_GetSaveMap(cstring_t name, string_t map, uint32_t map_size);
bool SV_SaveIsForeign(cstring_t name); /* SV_GetSaveMap refuses the save because another version of the game wrote it */
bool SV_IsActive(void);
bool SV_HasGuests(void);
bool SV_NeedsFrame(void);
bool SV_LocalClientReadyForWorker(void); /* Current world has a spawned loopback client. */
bool SV_HasExternalControl(void);
void SV_SetPaused(bool paused);

/* Where the hand-over of a game stands whose host leaves (server/sv_handover.c). */
typedef enum {
    HANDOVER_GO,   /* the others play on elsewhere, or nobody can take the game over: leave as before */
    HANDOVER_WAIT, /* another machine is taking over: ask again next frame, the game stands still */
    HANDOVER_STAY, /* everyone who could take over failed: the game goes on here, and the next request ends it */
} handoverStep_t;
handoverStep_t SV_HandoverLeave(void);
/* The other side: a guest's machine goes on from its copy of the game, whose save lies in a file. BeforeMap prepares
 * this machine's client, as in SV_ExecuteSessionTransition. */
typedef struct {
    struct hostCopy const *copy; /* the copy's header (common/host_transfer.h) */
    cstring_t path;              /* the save */
    netadr_t host;               /* the old host's server, as this machine was connected to it */
    uint32_t player;             /* this machine's map player */
    uint32_t lost;               /* milliseconds of play since the copy, which nobody gets back */
    bool left;                   /* the old host left on purpose: its player has left the game too */
    void (*before_map)(cstring_t map);
} takeOver_t;
bool SV_TakeOver(takeOver_t const *over);
bool SV_TakeOverAlone(void);
bool SV_TakeOverFailed(void);

#endif
