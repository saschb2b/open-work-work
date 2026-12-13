/*
 * t_minimap_neutral_building_owner.c -- 1.29.2 draws the neutral-building icon (UnitUI nbmmIcon) only for Neutral
 * Passive's units. Probes nbm.w3m and nbm2.w3m (2026-12-13, BootyBay, fog and mask off, Goblin Merchants and Taverns
 * of Player 1, Player 2, Neutral Hostile, players 13 and 14, and Neutral Passive): retail drew the yellow house only
 * for Neutral Passive's and plain squares for the rest; ours drew the house for all of them. BattleShips PRO 1.187's
 * Red-owned shops are red squares on retail's minimap and were yellow houses on ours.
 */
#ifdef BZ_TESTS
#include "test.h"
#include "../g_local.h"
#include "games/warcraft-3/common/minimap.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void setup_test_world(void);
void reset_entities(void);

static wc3MinimapContact_t nb_contact(uint32_t player) {
    static UnitUI_t const merchant = { .neutralBuildingMinimapIcon = true };
    edict_t *shop = alloc_test_unit(MAKEFOURCC('n','g','m','e'), 0.0f, 0.0f);
    shop->s.player = player; shop->svflags |= SVF_MONSTER;
    shop->health.value = shop->health.max_value = 100.0f;
    shop->data.UnitUI = &merchant;
    return G_WC3_MinimapMarkerForEntity(shop, &shop->s);
}

TEST(wc3_minimap_neutral_building_owner, only_neutral_passive_has_the_neutral_building_icon) {
    reset_entities(); setup_test_world();
    T_EQ(nb_contact(PLAYER_NEUTRAL_PASSIVE), WC3_MINIMAP_CONTACT_NEUTRAL_BUILDING);
    T_EQ(nb_contact(0), WC3_MINIMAP_CONTACT_UNIT);
    T_EQ(nb_contact(1), WC3_MINIMAP_CONTACT_UNIT);
    T_EQ(nb_contact(PLAYER_NEUTRAL_AGGRESSIVE), WC3_MINIMAP_CONTACT_UNIT);
    T_EQ(nb_contact(PLAYER_NEUTRAL_VICTIM), WC3_MINIMAP_CONTACT_UNIT);
    T_EQ(nb_contact(PLAYER_NEUTRAL_EXTRA), WC3_MINIMAP_CONTACT_UNIT);
    reset_entities(); setup_test_world();
}

#endif
