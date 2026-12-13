/*
 * t_minimap_neutral_hero.c -- 1.29.2 draws a neutral player's Hero as an ordinary unit contact, not with the Hero
 * symbol. Probe mm2.w3m (BootyBay, fog and mask off, six Paladins: Player 1's running and paused, Neutral Passive's
 * and Neutral Hostile's running and paused): retail drew the Hero glow only on Player 1's two; ours put six white
 * diamonds up. Hero Arena X's 57 Neutral Passive Heroes in the selection stalls are small dots in retail and were a
 * white blob of diamonds in ours.
 */
#ifdef BZ_TESTS
#include "test.h"
#include "../g_local.h"
#include "games/warcraft-3/common/minimap.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void setup_test_world(void);
void reset_entities(void);

static wc3MinimapContact_t nh_contact(uint32_t player) {
    static UnitBalance_t const paladin = { .strength = 22, .agility = 13, .intelligence = 17 };
    edict_t *hero = alloc_test_unit(MAKEFOURCC('H','p','a','l'), 0.0f, 0.0f);
    hero->s.player = player; hero->svflags |= SVF_MONSTER;
    hero->health.value = hero->health.max_value = 100.0f;
    hero->data.UnitBalance = &paladin; hero->data.UnitUI = NULL;
    return G_WC3_MinimapMarkerForEntity(hero, &hero->s);
}

TEST(wc3_minimap_neutral_hero, only_a_players_hero_has_the_hero_contact) {
    reset_entities(); setup_test_world();
    T_EQ(nh_contact(0), WC3_MINIMAP_CONTACT_HERO);
    T_EQ(nh_contact(23), WC3_MINIMAP_CONTACT_HERO);
    T_EQ(nh_contact(PLAYER_NEUTRAL_AGGRESSIVE), WC3_MINIMAP_CONTACT_UNIT);
    T_EQ(nh_contact(PLAYER_NEUTRAL_VICTIM), WC3_MINIMAP_CONTACT_UNIT);
    T_EQ(nh_contact(PLAYER_NEUTRAL_EXTRA), WC3_MINIMAP_CONTACT_UNIT);
    T_EQ(nh_contact(PLAYER_NEUTRAL_PASSIVE), WC3_MINIMAP_CONTACT_UNIT);
    reset_entities(); setup_test_world();
}

#endif
