#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "../skills/s_skills.h"

/* #1972: 1.29.2 refuses a player's own build placement on ground the player has never explored ("Must explore there
 * first.", the Cantsee error): nothing is ordered or paid (tools/parity/probes/explore-place.j with its driver). A
 * site explored but fogged was accepted, as was one with its centre explored. JASS IssueBuildOrderById ignores
 * exploration: masked, fogged and visible spots answered alike (build-explore.j). */

bool build_menu_send_builder(edict_t *clent, vec2_t const *location);
void build_menu_selectlocation(edict_t *clent, uint32_t building_id);

static uint32_t const bex_barracks = MAKEFOURCC('h', 'b', 'a', 'r');

/* Player 0's Peasant placing a Barracks (the fixture's Farm costs nothing), the black mask and fog on, nothing
 * explored yet. */
static edict_t *bex_begin(edict_t **out) {
    static UnitProfile_t const profile = { .builds = "hbar" };
    edict_t *clent = &g_edicts[0], *worker;

    reset_entities();
    setup_test_world();
    G_FowInit();
    G_FowConnectPlayer(0);
    clent->inuse = true;
    clent->client->connected = true;
    clent->client->ps.number = 0;
    clent->client->ps.rdflags &= ~(RDF_NOFOG | RDF_NOFOGMASK);
    clent->client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 1000;
    clent->client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 1000;
    clent->client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = 100;
    worker = alloc_test_unit(MAKEFOURCC('h', 'p', 'e', 'a'), -256.0f, -256.0f);
    worker->data.UnitProfile = &profile;
    worker->s.player = 0;
    worker->svflags |= SVF_MONSTER;
    worker->stand = unit_stand;
    G_SelectEntity(clent->client, worker);
    build_menu_selectlocation(clent, bex_barracks);
    *out = clent;
    return worker;
}

TEST(wc3_build_explore, a_player_cannot_place_on_unexplored_ground) {
    edict_t *clent, *worker = bex_begin(&clent);
    vec2_t site = { 512.0f, 512.0f };

    T_EQ(G_FowPointState(0, &site), WC3_FOG_STATE_MASKED);
    T_ASSERT(!build_menu_send_builder(clent, &site));
    T_EQ(worker->orders ? worker->orders->build_project : 0, 0);
    T_EQ(clent->client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 1000);
}

/* Known ground without sight (the black mask off here, as an explored site in fog) takes the order and its cost. */
TEST(wc3_build_explore, a_player_places_on_explored_fogged_ground) {
    edict_t *clent, *worker = bex_begin(&clent);
    vec2_t site = { 512.0f, 512.0f };

    clent->client->ps.rdflags |= RDF_NOFOGMASK;
    T_EQ(G_FowPointState(0, &site), WC3_FOG_STATE_FOGGED);
    T_ASSERT(build_menu_send_builder(clent, &site));
    T_EQ(worker->orders->build_project, bex_barracks);
    T_ASSERT(clent->client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] < 1000);
}

TEST(wc3_build_explore, a_script_build_order_ignores_exploration) {
    edict_t *clent, *worker = bex_begin(&clent);
    vec2_t site = { 512.0f, 512.0f };

    T_EQ(G_FowPointState(0, &site), WC3_FOG_STATE_MASKED);
    T_ASSERT(G_IssueBuildOrder(worker, bex_barracks, &site));
    T_EQ(worker->orders->build_project, bex_barracks);
}
#endif
