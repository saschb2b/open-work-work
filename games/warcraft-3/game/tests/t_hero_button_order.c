#ifdef BZ_TESTS
/* The Hero buttons' order (#797). Measured 2026-12-13 in 1.29.2: a script created H002, H000, H003 (then set to
 * level 3), H001, H004, Hpal and H004 again, and the buttons stacked in exactly that order from the top, F1 the first;
 * not by level, type or rawcode. We ordered them as the multiselect panel does (priority, level, rawcode descending),
 * which put H003 above H002. See docs/games/warcraft-3/unit-shortcuts.md#hero-roster. */
#include "test.h"
#include "../g_local.h"
#include "../player/shortcuts.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);

TEST(wc3_hero_button_order, f_keys_follow_the_order_the_heroes_came_into_play) {
    gameClient_t *client = &game.clients[0];
    UnitData_t data[3] = { { .priority = 3 }, { .priority = 1 }, { .priority = 2 } }; /* multiselect: 0, 2, 1 */
    uint32_t const born[3] = { 3000, 1000, 2000 }; /* edict serials: the lowest edict came last, as a reused slot does */
    edict_t *heroes[3], *clent;

    reset_entities(); setup_test_world();
    client->ps.number = 0, client->connected = false;
    clent = &g_edicts[0], clent->client = client;
    FOR_LOOP(i, 3) {
        heroes[i] = alloc_test_unit(MAKEFOURCC('H','p','a','l'), 64.0f + i * 32.0f, 64.0f);
        heroes[i]->svflags |= SVF_MONSTER, heroes[i]->s.player = 0;
        heroes[i]->data.UnitData = &data[i], heroes[i]->serial = born[i];
        T_ASSERT(G_UnitShowsHeroShortcut(client, heroes[i]));
    }
    heroes[0]->unit_state->hero.level = 3;
    level.time = 100000;
    G_ActivateHeroKey(clent, 0);
    T_ASSERT(G_IsEntitySelected(client, heroes[1]) && !G_IsEntitySelected(client, heroes[0]));
    level.time += 1000;
    G_ActivateHeroKey(clent, 1);
    T_ASSERT(G_IsEntitySelected(client, heroes[2]) && !G_IsEntitySelected(client, heroes[1]));
    level.time += 1000;
    G_ActivateHeroKey(clent, 2);
    T_ASSERT(G_IsEntitySelected(client, heroes[0]) && !G_IsEntitySelected(client, heroes[2]));
    clent->client = NULL;
    reset_entities(); setup_test_world();
}

TEST(wc3_hero_button_order, heroes_of_one_frame_keep_the_order_they_were_made) {
    edict_t *a, *b;

    reset_entities(); setup_test_world();
    a = alloc_test_unit(MAKEFOURCC('H','p','a','l'), 64.0f, 64.0f);
    b = alloc_test_unit(MAKEFOURCC('H','a','m','g'), 96.0f, 64.0f);
    a->spawn_time = b->spawn_time = 500;
    T_ASSERT(a < b && a->serial < b->serial);
    T_EQ(G_CompareHeroShortcutOrder(a, b), -1);
    T_EQ(G_CompareHeroShortcutOrder(b, a), 1);
    T_EQ(G_CompareHeroShortcutOrder(a, a), 0);
    reset_entities(); setup_test_world();
}

#endif
