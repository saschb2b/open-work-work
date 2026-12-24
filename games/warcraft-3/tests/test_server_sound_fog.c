/* test_server_sound_fog.c — a world sound reaches only the clients that see its source (#2203, #2138,
 * docs/architecture/fog-leaks.md). Every sound without CHAN_OWNER went to every spawned client with its entity number
 * or its position: a unit's death, a combat impact, a chop or a spell's one-shot in the fog told every machine what
 * happened there and where. */
#include <string.h>

#include "test.h"
#include "common/shared.h"
#include "common/replay.h"
#include "server/server.h"

#define SSF_SEEN_X 1000.0f // world units; player 0 sees points west of this, player 1 points east of it

static struct game_export ssf_ge;
static edict_t ssf_edicts[5];
static gameClient_t ssf_players[2];

/* Edict 3 is a unit only player 0 sees, edict 4 one both see. */
static bool ssf_can_see(uint32_t player, edict_t const *ent) {
    return player == BZ_REPLAY_OBSERVER || ent == &ssf_edicts[4] || (ent == &ssf_edicts[3] && player == 0);
}

static bool ssf_can_see_point(uint32_t player, vec3_t const *point) {
    return player == BZ_REPLAY_OBSERVER || (player == 0) == (point->x < SSF_SEEN_X);
}

/* Clients 0 and 1, spawned, play players 0 and 1 on edicts 0 and 1. */
static void ssf_setup(void) {
    memset(&svs, 0, sizeof(svs)), memset(&sv, 0, sizeof(sv)), memset(ssf_edicts, 0, sizeof(ssf_edicts));
    ssf_ge = (struct game_export){ .edicts = ssf_edicts, .edict_size = sizeof(edict_t), .CanSeeEntity = ssf_can_see,
                                   .CanSeePoint = ssf_can_see_point };
    ge = &ssf_ge;
    SZ_Init(&sv.multicast, sv.multicast_buf, sizeof(sv.multicast_buf));
    svs.num_clients = 2;
    FOR_LOOP(p, 2) {
        ssf_players[p] = (gameClient_t){ .ps.number = p }, ssf_edicts[p].client = &ssf_players[p];
        svs.clients[p].state = cs_spawned, svs.clients[p].playernum = p, svs.clients[p].edict = &ssf_edicts[p];
        SZ_Init(&svs.clients[p].netchan.message, svs.clients[p].netchan.message_buf, MAX_MSGLEN);
    }
}

static bool ssf_got(uint32_t client) {
    bool const got = svs.clients[client].netchan.message.cursize > 0;
    SZ_Clear(&svs.clients[client].netchan.message);
    return got;
}

TEST(server_sound_fog, a_units_sound_reaches_only_the_players_that_see_it) {
    ssf_setup();
    SV_StartSound(NULL, &ssf_edicts[3], CHAN_BODY, 1, 1.0f, 1.0f, 0.0f);
    T_ASSERT(ssf_got(0));
    T_ASSERT(!ssf_got(1)); /* it had the unit's number, and played its death in the fog */
    SV_StartSound(NULL, &ssf_edicts[4], CHAN_BODY, 1, 1.0f, 1.0f, 0.0f);
    T_ASSERT(ssf_got(0));
    T_ASSERT(ssf_got(1));
    svs.clients[1].full_vision = true; /* an observer's, or a replay's, full view hears everything */
    SV_StartSound(NULL, &ssf_edicts[3], CHAN_BODY, 1, 1.0f, 1.0f, 0.0f);
    T_ASSERT(ssf_got(1));
}

TEST(server_sound_fog, a_sound_at_a_point_reaches_only_the_players_that_see_the_point) {
    vec3_t const west = { SSF_SEEN_X - 200.0f, 0, 0 }, east = { SSF_SEEN_X + 200.0f, 0, 0 };
    ssf_setup();
    SV_StartSound(&west, NULL, CHAN_AUTO, 1, 1.0f, 1.0f, 0.0f); /* a spell's one-shot at its target point */
    T_ASSERT(ssf_got(0));
    T_ASSERT(!ssf_got(1));
    SV_StartSound(&east, NULL, CHAN_AUTO, 1, 1.0f, 1.0f, 0.0f);
    T_ASSERT(!ssf_got(0));
    T_ASSERT(ssf_got(1));
}

TEST(server_sound_fog, a_sound_with_neither_unit_nor_spot_reaches_everyone) {
    ssf_setup();
    SV_StartSound(NULL, NULL, CHAN_AUTO, 1, 1.0f, 0.0f, 0.0f); /* a map's own 2D sound */
    T_ASSERT(ssf_got(0));
    T_ASSERT(ssf_got(1));
}

/* MULTICAST_PVS is for who sees the spot: an Earthquake's shaking ground (#2206). It went to every machine with the
 * spot in it. MULTICAST_ALL still does. */
TEST(server_sound_fog, a_multicast_for_who_sees_a_spot_reaches_only_them) {
    vec3_t const west = { SSF_SEEN_X - 200.0f, 0, 0 };
    ssf_setup();
    svs.num_clients = 3, svs.clients[2].state = cs_connected; /* signing on: no player of the game yet, so no sight */
    SZ_Init(&svs.clients[2].netchan.message, svs.clients[2].netchan.message_buf, MAX_MSGLEN);
    MSG_WriteByte(&sv.multicast, svc_temp_entity);
    SV_Multicast(&west, MULTICAST_PVS);
    T_ASSERT(ssf_got(0));
    T_ASSERT(!ssf_got(1));
    T_ASSERT(!ssf_got(2));
    T_EQ(sv.multicast.cursize, 0u);
    MSG_WriteByte(&sv.multicast, svc_temp_entity);
    SV_Multicast(&west, MULTICAST_ALL);
    FOR_LOOP(i, 3) T_ASSERT(ssf_got(i));
}
