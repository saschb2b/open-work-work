/*
 * sv_startdata.c - what a client on another machine needs before it loads the map, as one packed block
 * (docs/architecture/start-data.md): every configstring and the baselines of the map's entities, written as the same
 * messages the pages of a signon hold. After the loading screen svc_start_data offers the block, and the client fetches
 * it with connectionless "getstart" requests, answered as "getmap" is (sv_xfer.c).
 *
 * It was a page of up to 1400 bytes for every request, "configstrings N" and "baselines N", and each waited for a frame
 * and a round trip: 197 pages and 4 s on Lost Temple from one program to another on the same machine, on every start of
 * a game and every rejoin (#3029). The client on the host's own machine still gets the pages: loopback carries all of
 * them in a few messages.
 */

#include "server.h"

#include <stdlib.h>

/* The block each client is offered, by client index, from its "new" until it begins. Each has its own: configstrings
 * change while others load. */
static xferPack_t sv_start_data[MAX_CLIENTS];

static void SV_ClearStartData(uint32_t i) { free(sv_start_data[i].bytes), sv_start_data[i] = (xferPack_t){ 0 }; }

void SV_StartDataReset(void) { FOR_LOOP(i, MAX_CLIENTS) SV_ClearStartData(i); }

/* The client has the block (it begins) or is gone: the next one at its index must not get it. */
void SV_StartDataDrop(client_t const *cl) {
    if (cl >= svs.clients && cl < svs.clients + MAX_CLIENTS) SV_ClearStartData((uint32_t)(cl - svs.clients));
}

/* Entity `number`'s baseline, but none for an entity no client is told of. An edict spawned after SV_CreateBaseline has a
 * zeroed baseline whose number is 0. Sending it as-is addressed every late entity's empty baseline to entity 0 and wiped
 * that entity's real baseline on the client, so address each baseline by its own slot. */
void SV_WriteBaseline(sizeBuf_t *msg, uint32_t number) {
    entityState_t const empty = { 0 };
    entityState_t base = sv.baselines[number];
    if (EDICT_NUM(number)->svflags & SVF_NOCLIENT) return;
    base.number = number;
    MSG_WriteByte(msg, svc_spawnbaseline);
    MSG_WriteDeltaEntity(msg, &empty, &base, true);
}

/* Packs what cl needs now and offers it behind the loading screen, in the message under way. False when the client is
 * not one that waits for a map, or the block cannot be made (logged). */
bool SV_OfferStartData(client_t *cl) {
    uint32_t const i = (uint32_t)(cl - svs.clients);
    uint32_t size = 0;
    sizeBuf_t msg;

    if (cl->state != cs_connected) return false;
    if (!sv.baselines) {
        fprintf(stderr, "SV_OfferStartData: missing map baselines\n");
        return false;
    }
    FOR_LOOP(index, MAX_CONFIGSTRINGS) if (*sv.configstrings[index]) size += SV_ConfigStringWireSize(index);
    size += (uint32_t)ge->num_edicts * BZ_BASELINE_MAX_BYTES;
    uint8_t *bytes = malloc(size);
    if (!bytes) {
        fprintf(stderr, "SV_OfferStartData: no memory for %u bytes\n", (unsigned)size);
        return false;
    }
    SZ_Init(&msg, bytes, size);
    /* None counts as sent: one that changed in this frame still goes to the clients that are in the game. */
    FOR_LOOP(index, MAX_CONFIGSTRINGS) if (*sv.configstrings[index]) SV_AppendConfigString(&msg, index);
    FOR_LOOP(number, ge->num_edicts) SV_WriteBaseline(&msg, number);
    SV_ClearStartData(i);
    bool const packed = !msg.overflowed && SV_XferPack(&sv_start_data[i], bytes, msg.cursize);
    free(bytes);
    if (!packed) return false;
    MSG_WriteByte(&cl->netchan.message, svc_start_data);
    SV_XferOffer(&cl->netchan.message, &sv_start_data[i]);
    return true;
}

/* Answers one "getstart" with a window of the block offered to that client; an empty piece when none is. */
void SV_StartDataRequest(netadr_t const *from, uint32_t offset) {
    client_t const *cl = from ? SV_ClientForAddress(from) : NULL;
    if (cl) SV_XferAnswer(from, BZ_STARTXFER_TAG, &sv_start_data[cl - svs.clients], offset);
}
