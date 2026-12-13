#ifdef BZ_TESTS
#include "test.h"
#include "../g_local.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);

static edict_t *unseen_barracks(void) {
    edict_t *b = alloc_test_unit(MAKEFOURCC('h','b','a','r'), 512, 512);
    b->s.player = 1;
    b->svflags |= SVF_MONSTER;
    b->s.model = 1;
    b->runtime.flags |= UNIT_BALANCE_BUILDING;
    return b;
}

static void field_state(uint32_t state) {
    G_FowSetStateRect(&(fogWrite_t){ 0, state, false }, &(box2_t){ .min = { 256, 256 }, .max = { 768, 768 } });
}

/* unseen-building.j (#1108). The shroud can hide an already remembered Barracks. Exploring
 * the terrain without actual sight never records the building or any later replacement. */
TEST(wc3_fog_buildings, terrain_exploration_and_building_memory_are_distinct) {
    reset_entities();
    setup_test_world();
    G_FowInit();
    G_FowConnectPlayer(0);
    G_FowConnectPlayer(2);
    game.clients[0].ps.rdflags &= ~(RDF_NOFOG | RDF_NOFOGMASK);
    game.clients[2].ps.rdflags &= ~(RDF_NOFOG | RDF_NOFOGMASK);
    edict_t *b = unseen_barracks();
    T_ASSERT(!globals.CanSeeEntity(0, b));
    game.clients[0].ps.rdflags |= RDF_NOFOGMASK;
    T_ASSERT(!globals.CanSeeEntity(0, b));
    game.clients[0].ps.rdflags &= ~RDF_NOFOGMASK;
    field_state(WC3_FOG_STATE_FOGGED);
    G_FowUpdate();
    T_EQ(G_FowPointState(0, &b->s.origin2), WC3_FOG_STATE_FOGGED);
    T_ASSERT(!globals.CanSeeEntity(0, b));
    field_state(WC3_FOG_STATE_VISIBLE);
    field_state(WC3_FOG_STATE_FOGGED);
    G_FowUpdate();
    T_ASSERT(!globals.CanSeeEntity(0, b));
    field_state(WC3_FOG_STATE_VISIBLE);
    T_ASSERT(globals.CanSeeEntity(0, b));
    G_FowUpdate();
    T_ASSERT(globals.CanSeeEntity(0, b));
    T_ASSERT(!G_FowPlayerCanHoverEntity(0, b));
    field_state(WC3_FOG_STATE_MASKED);
    T_ASSERT(!globals.CanSeeEntity(0, b));
    field_state(WC3_FOG_STATE_FOGGED);
    T_ASSERT(globals.CanSeeEntity(0, b));
    T_ASSERT(!globals.CanSeeEntity(0, unseen_barracks()));
    G_FowSetStateRadius(&(fogWrite_t){ 2, WC3_FOG_STATE_FOGGED, false }, &b->s.origin2, 256);
    T_ASSERT(!globals.CanSeeEntity(2, b));
    G_FowShutdown();
}
#endif
