#ifndef test_server_guest_h
#define test_server_guest_h

/* test_server_guest.h - what a server test's UDP guest answers with. A joining guest's signon, the lobby's setups and the
 * HUD of its begin go on the reliable stream (#2997), one batch at a time: the next one waits until the guest has
 * acknowledged the one before. A test that reads its packets from a socket or a hook and answers nothing calls this. */
#include "server/server.h"

/* The next packet of a guest that got everything the host sent it; command NULL for a bare acknowledgement. Only the
 * channel hears it, not the delta base: snapshots still go in full. */
static inline void test_guest_packet(client_t *cl, cstring_t command) {
    uint8_t data[256];
    sizeBuf_t pkt = { .data = data, .maxsize = sizeof(data) };
    struct netchan *chan = &cl->netchan;
    MSG_WriteLong(&pkt, (int)(chan->incoming_sequence + 1));
    MSG_WriteLong(&pkt, (int)(chan->outgoing_sequence | ((uint32_t)chan->reliable_sequence << 31)));
    if (command) MSG_WriteByte(&pkt, clc_stringcmd), MSG_WriteString(&pkt, command);
    if (Netchan_Process(chan, &pkt) && command) SV_ParseClientMessage(&pkt, cl);
}

/* The channel a test reads that guest's packets with: the host acknowledges what test_guest_packet sent, and a channel
 * refuses an acknowledgement of packets it has not sent. */
static inline void test_guest_reader(struct netchan *chan) { chan->outgoing_sequence = NETCHAN_SEQUENCE_MASK; }

/* Every UDP guest has got what was sent so far. */
static inline void test_guests_heard(void) {
    FOR_LOOP(i, svs.num_clients)
        if (svs.clients[i].state >= cs_connected && Netchan_IsSequenced(&svs.clients[i].netchan))
            test_guest_packet(&svs.clients[i], NULL);
}

#endif
