/* t_replay_computer_fog.c — the replay recorder records a computer player (game_export.RecordPlayer, issue #638,
 * docs/architecture/replays.md): the game sends the computer's entity its fog as a client's goes to its own, the whole
 * plane and then what changes each frame, and nothing once the recording ends. */
#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"

static uint32_t rcf_fog_to[MAX_CLIENTS]; /* svc_fogofwar messages unicast to each client entity */
static bool rcf_fog_pending;

static void rcf_write(pfWriteType_t type, void const *value) {
    if (type == PF_BYTE && !rcf_fog_pending && *(int32_t const *)value == svc_fogofwar) rcf_fog_pending = true;
}
static void rcf_unicast(edict_t *ent) {
    if (rcf_fog_pending && ent >= g_edicts && ent < g_edicts + MAX_CLIENTS) rcf_fog_to[ent - g_edicts]++;
    rcf_fog_pending = false;
}

TEST(wc3_replay_computer_fog, the_recorded_computers_fog_goes_to_its_entity_until_the_recording_ends) {
    void (*old_write)(pfWriteType_t, void const *) = gi.Write;
    void (*old_unicast)(edict_t *) = gi.unicast;
    edict_t *cpu = &g_edicts[5];
    reset_entities();
    G_FowInit();
    cpu->client = &game.clients[5], cpu->client->ps.number = 5;
    edict_t *peon = alloc_test_unit(MAKEFOURCC('o','p','e','o'), 64.0f, 64.0f);
    peon->s.player = 5, peon->runtime.sight_radius.day = 128.0f, peon->health.value = peon->health.max_value = 1.0f;
    memset(rcf_fog_to, 0, sizeof(rcf_fog_to));
    gi.Write = rcf_write, gi.unicast = rcf_unicast;

    G_FowUpdate();
    G_FowSendDeltas();
    T_EQ(rcf_fog_to[5], 0u); /* no client plays the computer and nothing records it */
    globals.RecordPlayer(cpu, true);
    T_ASSERT(rcf_fog_to[5] > 0); /* the whole plane */
    T_ASSERT(!level.fow.players[5].client_connected); /* recorded, not a faked connection */
    uint32_t const full = rcf_fog_to[5];
    peon->s.origin.x += 256.0f;
    G_FowUpdate();
    G_FowSendDeltas();
    T_ASSERT(rcf_fog_to[5] > full); /* what its peon's walk changed */
    globals.RecordPlayer(cpu, false);
    uint32_t const ended = rcf_fog_to[5];
    peon->s.origin.x -= 256.0f;
    G_FowUpdate();
    G_FowSendDeltas();
    T_EQ(rcf_fog_to[5], ended);
    T_EQ(rcf_fog_to[0], 0u);

    gi.Write = old_write, gi.unicast = old_unicast;
    cpu->client = NULL;
    G_FowShutdown();
}
#endif
