#ifdef BZ_TESTS
#include "test.h"
#include "../g_local.h"

void reset_entities(void);
void setup_test_world(void);
bool run_test_jass_reforged(cstring_t script);

static void init_modifier_world(void) {
    reset_entities();
    setup_test_world();
    G_FowInit();
    G_FowConnectPlayer(0);
    game.clients[0].ps.rdflags &= ~(RDF_NOFOG | RDF_NOFOGMASK);
}

/* The three rows of fog-modifier-create.j, no Start or Destroy. The middle row begins in sight. */
TEST(wc3_fog_modifier, creation_writes_all_states_for_all_shapes) {
    init_modifier_world();
    T_ASSERT(run_test_jass_reforged(
        "function Row takes real y, fogstate s returns nothing\n"
        "  call CreateFogModifierRect(Player(0),s,Rect(-640,y-128,-384,y+128),false,false)\n"
        "  call CreateFogModifierRadius(Player(0),s,0,y,128,true,true)\n"
        "  call CreateFogModifierRadiusLoc(Player(0),s,Location(512,y),128,false,false)\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  call SetFogStateRect(Player(0),FOG_OF_WAR_VISIBLE,Rect(-768,-128,768,128),false)\n"
        "  call Row(-512,FOG_OF_WAR_FOGGED)\n"
        "  call Row(0,FOG_OF_WAR_MASKED)\n"
        "  call Row(512,FOG_OF_WAR_VISIBLE)\n"
        "endfunction\n"));
    FOR_LOOP(step, 2) {
        for (int x = -512; x <= 512; x += 512) {
            T_EQ(G_FowPointState(0, &(vec2_t){ x, -512 }), WC3_FOG_STATE_FOGGED);
            T_EQ(G_FowPointState(0, &(vec2_t){ x, 0 }), WC3_FOG_STATE_MASKED);
            T_EQ(G_FowPointState(0, &(vec2_t){ x, 512 }), step ? WC3_FOG_STATE_FOGGED : WC3_FOG_STATE_VISIBLE);
        }
        G_FowUpdate();
    }
    G_FowShutdown();
}

/* A 102x204 modifier centred on the origin lights the south-west tile, excluding its own centre.
 * The same probe started in the north-east remains visible only up to the open upper edge. */
TEST(wc3_fog_modifier, rectangles_cover_whole_tiles_up_to_the_exclusive_end) {
    init_modifier_world();
    T_ASSERT(run_test_jass_reforged(
        "function main takes nothing returns nothing\n"
        "  call CreateFogModifierRect(Player(0),FOG_OF_WAR_VISIBLE,Rect(-51,-102,51,102),true,false)\n"
        "  call FogModifierStart(CreateFogModifierRect(Player(0),FOG_OF_WAR_VISIBLE,Rect(320,256,512,768),true,true))\n"
        "  call CreateFogModifierRect(Player(0),FOG_OF_WAR_VISIBLE,Rect(-480,256,-400,768),true,false)\n"
        "endfunction\n"));
    FOR_LOOP(step, 2) {
        T_EQ(G_FowPointState(0, &(vec2_t){ -128, -128 }), step ? WC3_FOG_STATE_FOGGED : WC3_FOG_STATE_VISIBLE);
        T_EQ(G_FowPointState(0, &(vec2_t){ 0, 0 }), WC3_FOG_STATE_MASKED);
        T_EQ(G_FowPointState(0, &(vec2_t){ 256, 256 }), WC3_FOG_STATE_VISIBLE);
        T_EQ(G_FowPointState(0, &(vec2_t){ 512, 512 }), WC3_FOG_STATE_MASKED);
        T_EQ(G_FowPointState(0, &(vec2_t){ -440, 512 }), WC3_FOG_STATE_MASKED);
        G_FowUpdate();
    }
    G_FowShutdown();
}
#endif
