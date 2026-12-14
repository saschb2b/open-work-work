/* test_server_signon_baselines.c — what signon tells a client about the units on the map (#2211, #2138,
 * docs/architecture/fog-leaks.md). The baselines, taken at map load after the map script's main(), went to every
 * client at signon and on a rejoin: origin, model and owner of every unit, hidden from that player or not. A unit's
 * baseline is now empty, so its first snapshot comes against a null state; scenery keeps its baseline. */
#include <string.h>

#include "test.h"
#include "common/shared.h"
#include "../../../common/net.h"
#include "server/server.h"

void test_client_stubs_clear_cvars(void);

#define SSB_SCENERY 1 // the edict of a tree
#define SSB_UNIT 2    // the edict of an enemy's preplaced unit, far from the client's units
#define SSB_COUNT 3   // edicts in the test world

static edict_t ssb_edicts[SSB_COUNT];
static struct game_export ssb_ge;

/* The baselines the client received, by entity number, and whether each came. */
static struct {
    entityState_t base[SSB_COUNT];
    bool got[SSB_COUNT];
} ssb_seen;

static void ssb_hook(NETSOURCE netsrc, int length, void const *data, netadr_t to) {
    static uint8_t buf[MAX_MSGLEN];
    char next[32];
    sizeBuf_t msg = { .data = buf, .maxsize = sizeof(buf), .cursize = (uint32_t)length };
    (void)netsrc, (void)to;
    memcpy(buf, data, (size_t)length);
    while (msg.readcount < msg.cursize) {
        int const op = MSG_ReadByte(&msg);
        if (op == svc_spawnbaseline) {
            uint32_t bits;
            entityState_t ent = { 0 };
            int const num = MSG_ReadEntityBits(&msg, &bits);
            MSG_ReadDeltaEntity(&msg, &ent, num, (int)bits);
            if (num >= 0 && num < SSB_COUNT) ssb_seen.base[num] = ent, ssb_seen.got[num] = true;
        } else {
            T_EQ(op, svc_mirror);
            MSG_ReadStringN(&msg, next, sizeof(next));
            return;
        }
    }
}

TEST(server_signon_baselines, a_unit_has_no_baseline_at_signon) {
    uint8_t cmd_buf[32];
    sizeBuf_t cmd = { .data = cmd_buf, .maxsize = sizeof(cmd_buf) };
    client_t *cl;

    test_client_stubs_clear_cvars();
    memset(&sv, 0, sizeof(sv)); memset(&svs, 0, sizeof(svs)); memset(&ssb_seen, 0, sizeof(ssb_seen));
    memset(ssb_edicts, 0, sizeof(ssb_edicts));
    ssb_ge = (struct game_export){ .max_clients = 1, .max_edicts = SSB_COUNT, .edict_size = sizeof(edict_t),
                                   .edicts = ssb_edicts, .num_edicts = SSB_COUNT };
    ge = &ssb_ge;
    ssb_edicts[SSB_SCENERY] = (edict_t){ .inuse = true, .svflags = SVF_STATIC_SCENERY,
                                         .s = { .model = 5, .origin = { 100, 200, 0 } } };
    ssb_edicts[SSB_UNIT] = (edict_t){ .inuse = true, .svflags = SVF_MONSTER,
                                      .s = { .model = 9, .player = 1, .origin = { 3000, 4000, 0 } } };
    sv.state = ss_game, svs.num_clients = 1;
    SV_CreateBaseline();
    cl = &svs.clients[0];
    cl->state = cs_connected;
    cl->netchan.remote_address = (netadr_t){ .type = NA_LOOPBACK };
    SZ_Init(&cl->netchan.message, cl->netchan.message_buf, MAX_MSGLEN);
    NET_SetPacketHook(ssb_hook);
    MSG_WriteString(&cmd, "baselines");
    SV_ExecuteUserCommand(&cmd, cl);
    NET_SetPacketHook(NULL);

    T_ASSERT(ssb_seen.got[SSB_SCENERY]);
    T_EQ(ssb_seen.base[SSB_SCENERY].model, 5u);
    T_FEQ(ssb_seen.base[SSB_SCENERY].origin.x, 100.0f, 0.01f);
    T_EQ(ssb_seen.base[SSB_UNIT].model, 0u); /* the unit's model, owner and spot at map load */
    T_EQ(ssb_seen.base[SSB_UNIT].player, 0u);
    T_FEQ(ssb_seen.base[SSB_UNIT].origin.x, 0.0f, 0.01f);
    T_EQ(sv.baselines[SSB_UNIT].model, 0u); /* a snapshot add deltas against the empty state the client has */
    T_EQ(sv.baselines[SSB_SCENERY].model, 5u);

    SAFE_DELETE(sv.baselines, MemFree);
    memset(&sv, 0, sizeof(sv)); memset(&svs, 0, sizeof(svs));
    ge = NULL;
}
