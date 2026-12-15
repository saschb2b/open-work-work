#ifdef BZ_TESTS
#include "t_utils.h"

static bool rcc_layer;
static uint32_t rcc_consoles;
static edict_t *rcc_target;

static void rcc_write(pfWriteType_t type, void const *value) {
    if (type != PF_BYTE) return;
    int32_t const byte = *(int32_t const *)value;
    if (rcc_layer && byte == LAYER_CONSOLE) rcc_consoles++;
    rcc_layer = byte == svc_layout;
}

static void rcc_unicast(edict_t *ent) {
    T_ASSERT(ent == rcc_target);
    rcc_layer = false;
}

TEST(wc3_replay_computer_console, recording_sends_the_cached_console_then_only_resource_changes) {
    setup_test_world();
    edict_t *cpu = G_GetPlayerEntityByNumber(1);
    gameClient_t *client = cpu->client;
    client->connected = false;
    G_RefreshResourceBar(cpu);
    __typeof__(gi.Write) old_write = gi.Write;
    __typeof__(gi.unicast) old_unicast = gi.unicast;
    gi.Write = rcc_write;
    gi.unicast = rcc_unicast;
    rcc_target = cpu;
    rcc_consoles = 0;
    globals.RecordPlayer(cpu, true);
    T_EQ(rcc_consoles, 1u);
    T_ASSERT(!client->connected);
    G_RefreshResourceBar(cpu);
    T_EQ(rcc_consoles, 1u);
    client->ps.stats[PLAYERSTATE_RESOURCE_GOLD]++;
    G_RefreshResourceBar(cpu);
    T_EQ(rcc_consoles, 2u);
    globals.RecordPlayer(cpu, false);
    client->ps.stats[PLAYERSTATE_RESOURCE_GOLD]++;
    G_RefreshResourceBar(cpu);
    T_EQ(rcc_consoles, 2u);
    gi.Write = old_write;
    gi.unicast = old_unicast;
}
#endif
