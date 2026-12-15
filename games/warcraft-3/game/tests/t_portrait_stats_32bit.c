#ifdef BZ_TESTS
/* The portrait's hit points and mana under the selected unit come from playerState.stats[], 32-bit since protocol
 * 33. Battle Tanks AI Evolution's weapon shops have 100000 hit points and 1.29.2 shows "100000 / 100000"; the game
 * clamped the authored stats to 65535 and the portrait read "65535 / 65535". */
#include "test.h"
#include "../g_local.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void setup_test_world(void);
void reset_entities(void);

TEST(wc3_game, portrait_live_stats_keep_values_above_16_bits) {
    gameClient_t *client = &game.clients[0];
    edict_t *player = &g_edicts[0];
    edict_t *shop;

    reset_entities(); setup_test_world();
    player->client = client;
    client->ps.number = 0;
    client->connected = true;
    shop = alloc_test_unit(MAKEFOURCC('h','b','a','r'), 0, 0);
    shop->s.player = 0;
    shop->health.value = 99999.7f; /* 1.29.2 rounds current life up, including on buildings. */
    shop->health.max_value = 100000.0f;
    shop->mana.value = 70000.0f;
    shop->mana.max_value = 123456.0f;
    G_SelectEntity(client, shop);

    G_RefreshInfoPanel(player);
    T_EQ(client->ps.stats[UI_PLAYERSTAT_SELECTION_HEALTH], 100000);
    shop->health.value = 99998.7f;
    G_RefreshInfoPanel(player);
    T_EQ(client->ps.stats[UI_PLAYERSTAT_SELECTION_HEALTH], 99999);
    T_EQ(client->ps.stats[UI_PLAYERSTAT_SELECTION_MAX_HEALTH], 100000);
    T_EQ(client->ps.stats[UI_PLAYERSTAT_SELECTION_MANA], 70000);
    T_EQ(client->ps.stats[UI_PLAYERSTAT_SELECTION_MAX_MANA], 123456);
}

#endif
