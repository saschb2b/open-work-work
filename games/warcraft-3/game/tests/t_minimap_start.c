#ifdef BZ_TESTS
#include "test.h"
#include "../g_local.h"
#include "games/warcraft-3/common/minimap.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void setup_test_world(void);
void reset_entities(void);
bool run_test_jass_reforged(cstring_t src);

/* DotA 6.83c creates and destroys a shared reveal without starting it. In 1.29.2 the absent player's
 * Barracks stays on the minimap in fog without becoming hoverable (minimap-start.j, #1096). */
TEST(wc3_minimap_start, shared_rectangle_leaves_an_explored_building) {
    reset_entities();
    setup_test_world();
    G_FowInit();
    G_FowConnectPlayer(0);
    game.clients[0].ps.rdflags &= ~(RDF_NOFOG | RDF_NOFOGMASK);
    ((mapInfo_t *)level.mapinfo)->flags |= masked_area_are_partially_visible;
    edict_t *b = alloc_test_unit(MAKEFOURCC('h','b','a','r'), 512, 512);
    b->s.player = 7;
    b->svflags |= SVF_MONSTER;
    b->s.model = 1;
    b->runtime.flags |= UNIT_BALANCE_BUILDING;
    T_ASSERT(!globals.CanSeeEntity(0, b));
    T_ASSERT(run_test_jass_reforged(
        "function main takes nothing returns nothing\n"
        "  local fogmodifier m\n"
        "  call SetPlayerAlliance(Player(6),Player(0),ALLIANCE_SHARED_VISION,true)\n"
        "  set m = CreateFogModifierRect(Player(6),FOG_OF_WAR_VISIBLE,Rect(400,400,700,700),true,true)\n"
        "  call BJassAssert(IsVisibleToPlayer(512,512,Player(0)), \"visible at creation\")\n"
        "  call DestroyFogModifier(m)\n"
        "  call BJassAssert(IsVisibleToPlayer(512,512,Player(0)), \"visible until update\")\n"
        "endfunction\n"));
    level.started = level.scriptsStarted = true;
    globals.RunFrame();
    T_EQ(G_FowPointState(0, &b->s.origin2), WC3_FOG_STATE_FOGGED);
    T_EQ(G_FowPointState(0, &(vec2_t){ -512, -512 }), WC3_FOG_STATE_MASKED);
    T_ASSERT(globals.CanSeeEntity(0, b));
    T_ASSERT(!G_FowPlayerCanHoverEntity(0, b));
    entityState_t state = b->s;
    globals.CustomizeEntity(0, b, &state);
    T_EQ(wc3_minimap_contact_get(state.effect_flags), WC3_MINIMAP_CONTACT_UNIT);
    G_FowShutdown();
}

/* No Start: creation writes once, with and without sharing. A subsequent masked write erases exploration. */
TEST(wc3_minimap_start, radius_and_location_write_once_without_start) {
    reset_entities();
    setup_test_world();
    G_FowInit();
    G_FowConnectPlayer(0);
    game.clients[0].ps.rdflags &= ~(RDF_NOFOG | RDF_NOFOGMASK);
    T_ASSERT(run_test_jass_reforged(
        "function main takes nothing returns nothing\n"
        "  call SetPlayerAlliance(Player(6),Player(0),ALLIANCE_SHARED_VISION,true)\n"
        "  call CreateFogModifierRadius(Player(6),FOG_OF_WAR_VISIBLE,512,0,128,true,true)\n"
        "  call CreateFogModifierRadius(Player(6),FOG_OF_WAR_VISIBLE,-512,0,128,false,true)\n"
        "  call CreateFogModifierRadiusLoc(Player(0),FOG_OF_WAR_VISIBLE,Location(0,512),128,false,false)\n"
        "endfunction\n"));
    G_FowUpdate();
    T_EQ(G_FowPointState(0, &(vec2_t){ 512, 0 }), WC3_FOG_STATE_FOGGED);
    T_EQ(G_FowPointState(0, &(vec2_t){ -512, 0 }), WC3_FOG_STATE_MASKED);
    T_EQ(G_FowPointState(0, &(vec2_t){ 0, 512 }), WC3_FOG_STATE_FOGGED);
    T_ASSERT(run_test_jass_reforged(
        "function main takes nothing returns nothing\n"
        "  call CreateFogModifierRect(Player(0),FOG_OF_WAR_MASKED,Rect(400,-128,700,128),true,true)\n"
        "endfunction\n"));
    T_EQ(G_FowPointState(0, &(vec2_t){ 512, 0 }), WC3_FOG_STATE_MASKED);
    G_FowShutdown();
}
#endif
