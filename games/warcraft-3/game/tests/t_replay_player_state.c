/* t_replay_player_state.c — what the game writes again for a replay's STATE record (game_export.WritePlayerState,
 * issue #639, docs/architecture/replays.md): a playing client's whole fog plane goes to its entity, and nothing about
 * the fog's own state changes, so the client keeps getting what it got before. */
#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"

static uint32_t rps_fog_to[MAX_CLIENTS]; /* svc_fogofwar messages unicast to each client entity */
static bool rps_fog_pending;

static void rps_write(pfWriteType_t type, void const *value) {
    if (type == PF_BYTE && !rps_fog_pending && *(int32_t const *)value == svc_fogofwar) rps_fog_pending = true;
}
static void rps_unicast(edict_t *ent) {
    if (rps_fog_pending && ent >= g_edicts && ent < g_edicts + MAX_CLIENTS) rps_fog_to[ent - g_edicts]++;
    rps_fog_pending = false;
}

TEST(wc3_replay_player_state, a_state_writes_the_whole_fog_again_and_changes_nothing) {
    void (*old_write)(pfWriteType_t, void const *) = gi.Write;
    void (*old_unicast)(edict_t *) = gi.unicast;
    edict_t *player = &g_edicts[3];
    reset_entities();
    G_FowInit();
    player->client = &game.clients[3], player->client->ps.number = 3;
    edict_t *peon = alloc_test_unit(MAKEFOURCC('h','p','e','a'), 64.0f, 64.0f);
    peon->s.player = 3, peon->runtime.sight_radius.day = 128.0f, peon->health.value = peon->health.max_value = 1.0f;
    G_FowConnectPlayer(3);
    G_FowUpdate();
    G_FowSendDeltas();
    memset(rps_fog_to, 0, sizeof(rps_fog_to));
    gi.Write = rps_write, gi.unicast = rps_unicast;

    globals.WritePlayerState(player);
    T_ASSERT(rps_fog_to[3] > 0); /* the whole plane, in chunks */
    T_ASSERT(level.fow.players[3].client_connected);
    T_ASSERT(!level.fow.players[3].recorded); /* a STATE is no recording of a computer */
    uint32_t const full = rps_fog_to[3];
    G_FowSendDeltas();
    T_EQ(rps_fog_to[3], full); /* nothing changed, so no delta: the STATE took no dirty row from the client */
    T_EQ(rps_fog_to[0], 0u);

    gi.Write = old_write, gi.unicast = old_unicast;
    player->client = NULL;
    G_FowShutdown();
}
#endif
