#ifdef BZ_TESTS
/*
 * t_fifth_hero_key.c — F5 is the fifth Hero's key, as in 1.29.2 (#3146, input-hero-shared.j stage s40). It reset the
 * zoom here, which it still does for a player without a fifth Hero.
 */
#include "t_utils.h"

#define FHK_HEROES 5 // Heroes; F1 to F5
#define FHK_ZOOMED 1200.0f // world units; a camera pulled closer than the default 1650

static edict_t *fhk_clent;

static void fhk_begin(uint32_t heroes) {
    reset_entities(); setup_test_world();
    fhk_clent = &g_edicts[0], fhk_clent->client = &game.clients[0];
    game.clients[0].ps.number = 0, game.clients[0].connected = false, game.clients[0].no_control = false;
    level.camera_preferences[0].valid = false;
    game.clients[0].camera.state.target_distance = FHK_ZOOMED;
    FOR_LOOP(i, heroes) {
        edict_t *hero = alloc_test_unit(MAKEFOURCC('H','p','a','l'), 64.0f + i * 64.0f, 64.0f);
        hero->svflags |= SVF_MONSTER, hero->s.player = 0;
    }
    level.time = 100000;
}

static void fhk_press(void) { G_ClientCommand(fhk_clent, 3, (cstring_t[]){ "herokey", "4", "zoom" }); }

TEST(wc3_fifth_hero_key, f5_selects_the_fifth_hero) {
    edict_t *fifth;
    fhk_begin(FHK_HEROES);
    fifth = &g_edicts[globals.num_edicts - 1];
    fhk_press();
    T_ASSERT(G_IsEntitySelected(&game.clients[0], fifth));
    T_FEQ(game.clients[0].camera.state.target_distance, FHK_ZOOMED, 0.01f);
    reset_entities();
}

TEST(wc3_fifth_hero_key, without_one_f5_resets_the_zoom) {
    fhk_begin(1);
    fhk_press();
    T_ASSERT(!G_IsEntitySelected(&game.clients[0], &g_edicts[globals.num_edicts - 1]));
    T_FEQ(game.clients[0].camera.state.target_distance, WC3_CAMERA_DEFAULT_DISTANCE, 0.01f);
    /* Another Hero key without a Hero does nothing, as in 1.29.2. */
    game.clients[0].camera.state.target_distance = FHK_ZOOMED;
    G_ClientCommand(fhk_clent, 2, (cstring_t[]){ "herokey", "3" });
    T_FEQ(game.clients[0].camera.state.target_distance, FHK_ZOOMED, 0.01f);
    reset_entities();
}
#endif
