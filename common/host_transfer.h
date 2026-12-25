/* host_transfer.h — a network game goes on when its host leaves or is lost (docs/architecture/host-migration.md): the
 * copy of the whole game that a host keeps on guests' machines (server/sv_handover.c), from which one of them goes on
 * (client/cl_handover.c), and what the host tells its guests about it. */
#ifndef host_transfer_h
#define host_transfer_h

#include <SDL2/SDL_platform.h>
#include <stdio.h>

#include "shared.h"
#include "net.h"
#include "update.h" /* BZ_VERSION */

#define BZ_HOST_KEEPERS 2 // guests that hold a copy at a time: one to go on, one more for when it is lost as well
#define BZ_HOST_TURN_MSEC 8000 // ms without a sign of a next host until it is passed over for the one after it; a map
                               // load reports itself several times a second, the slowest step seen took 1 s
#define BZ_HOST_CALL_MSEC 500 // ms between two calls of a new host to one player: a lost one costs that much
#define BZ_HOST_CALL_TAG "hosting" // "hosting <protocol> <player>\n<token> <ready>", from the new host's server socket to
                                   // each other player's client (its own token proves the call) and to the old host

static uint32_t const BZ_HOST_COPY_MAGIC = MAKEFOURCC('H', 'C', 'P', '1'); /* a copy's first word */

/* What svc_host_transfer [byte kind] [byte a] [byte b] tells a guest. */
typedef enum {
    HOST_TRANSFER_HOLDERS, /* a guests hold a copy, and this one's place among them is b; b >= a: it holds none */
    HOST_TRANSFER_TAKE,    /* the host leaves: take the game over as soon as the copy offered last is here */
    HOST_TRANSFER_MOVED,   /* player a's machine has the game now: follow its call */
} hostTransferKind_t;

/* One player of a copied game with the claim on its slot (rejoinSlot_t in server/server.h), so the new host can take it
 * in as the old one would have after a lost connection. */
typedef struct {
    uint64_t token;
    netadr_t address; /* its client socket as the old host saw it, where the new one calls it */
    uint32_t player;  /* map player number */
    uint32_t delay;   /* milliseconds a late observer watches behind the game */
    bool here;        /* in the game when the copy was made; the other slots were waiting for their players */
    UINAME name;
} hostCopyPlayer_t;

/* What stands in front of the save in a copy: what a save does not hold and the next host needs. */
typedef struct hostCopy {
    uint32_t magic, size; /* size is this header's own: another layout's differs */
    char build[48];       /* HostCopy_Build: a save loads only in the build that wrote it */
    uint64_t game;        /* the game's id, which every player's rejoin.txt entry names */
    uint32_t host;        /* the map player on the machine that made the copy; MAX_PLAYERS on a dedicated server */
    uint32_t speed;       /* the game speed (sv_game_speed) */
    uint32_t time;        /* the game's clock at the copy, in the milliseconds a snapshot names */
    uint32_t count;
    hostCopyPlayer_t players[MAX_PLAYERS];
} hostCopy_t;

/* This program: its release, the system and the pointer size, which all shape a save. */
static inline void HostCopy_Build(char out[48]) {
    snprintf(out, 48, "%s %s %u", BZ_VERSION, SDL_GetPlatform(), (unsigned)sizeof(void *) * 8);
}

/* Whether this program can go on from a copy with this header. */
static inline bool HostCopy_Fits(hostCopy_t const *head) {
    char build[48];
    HostCopy_Build(build);
    return head->magic == BZ_HOST_COPY_MAGIC && head->size == sizeof(*head) && head->count <= MAX_PLAYERS &&
           !strncmp(head->build, build, sizeof(build));
}

#endif
