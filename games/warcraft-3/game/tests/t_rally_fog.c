#ifdef BZ_TESTS
/*
 * t_rally_fog.c — an entity rally's flag follows its target only while the owner sees it (#2200, #2138,
 * docs/architecture/fog-leaks.md). The flag is owner-only, RF_NO_FOGOFWAR and MOVETYPE_LINKed to the target, so its
 * owner saw a rallied enemy walk through fog and invisibility, and the Rally button took any entity number, seen or
 * not.
 */
#include "t_utils.h"
#include "../skills/s_skills.h"

#define RLF_SIGHT 600.0f // world units; the viewer's one unit sees this far from the origin
#define RLF_NEAR 256.0f // world units; inside that sight
#define RLF_FAR 2000.0f // world units; far outside it

static UnitProfile_t const rlf_trains = { .trains = "hpea" };

static edict_t *rlf_unit(uint32_t class_id, uint32_t player, float x, float sight) {
    edict_t *unit = alloc_test_unit(class_id, x, 0);
    unit->svflags |= SVF_MONSTER, unit->s.player = player;
    unit->health.value = unit->health.max_value = 100;
    unit->runtime.sight_radius.day = unit->runtime.sight_radius.night = sight;
    return unit;
}

/* Player 0 with a Barracks that sees RLF_SIGHT around the origin, selected. */
static edict_t *rlf_begin(gameClient_t **out) {
    gameClient_t *client = &game.clients[0];
    edict_t *producer;
    reset_entities(); setup_test_world(); level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    client->connected = true, client->ps.number = 0, g_edicts[0].inuse = true, g_edicts[0].client = client;
    G_FowInit(); G_FowConnectPlayer(0);
    producer = rlf_unit(MAKEFOURCC('h','b','a','r'), 0, 0, RLF_SIGHT);
    producer->data.UnitProfile = &rlf_trains;
    G_SelectEntity(client, producer);
    *out = client;
    return producer;
}

static void rlf_end(gameClient_t *client) { client->connected = false; G_FowShutdown(); }

TEST(wc3_rally_fog, the_flag_on_an_enemy_hides_when_the_fog_takes_it) {
    gameClient_t *client;
    edict_t *producer = rlf_begin(&client), *enemy = rlf_unit(MAKEFOURCC('h','f','o','o'), 1, RLF_NEAR, 0);
    edict_t *flag;
    G_FowUpdate();
    T_ASSERT(G_SetRallyEntity(producer, enemy)); /* a right-click on the enemy while it was seen */
    flag = client->rally_indicator;
    T_NOT_NULL(flag);
    T_ASSERT(flag->goalentity == enemy);
    T_ASSERT(globals.CanSeeEntity(0, flag));
    enemy->s.origin.x = enemy->s.origin2.x = RLF_FAR;
    G_FowUpdate();
    G_RunEntity(flag);
    T_ASSERT(!globals.CanSeeEntity(0, enemy));
    T_ASSERT(!globals.CanSeeEntity(0, flag)); /* it was sent, and stood on the enemy in the fog */
    T_ASSERT(!globals.CanSeeEntity(1, flag)); /* still nobody else's */
    rlf_end(client);
}

TEST(wc3_rally_fog, the_flag_on_an_own_unit_stays) {
    gameClient_t *client;
    edict_t *producer = rlf_begin(&client), *own = rlf_unit(MAKEFOURCC('h','f','o','o'), 0, RLF_FAR, 0);
    G_FowUpdate();
    T_ASSERT(G_SetRallyEntity(producer, own));
    T_NOT_NULL(client->rally_indicator);
    T_ASSERT(globals.CanSeeEntity(0, client->rally_indicator));
    rlf_end(client);
}

TEST(wc3_rally_fog, the_rally_button_refuses_a_hidden_target) {
    gameClient_t *client;
    edict_t *producer = rlf_begin(&client), *enemy = rlf_unit(MAKEFOURCC('h','f','o','o'), 1, RLF_FAR, 0);
    edict_t *resolved = NULL;
    G_FowUpdate();
    CAbilityRally(&g_edicts[0], A_COMMAND, NULL);
    T_NOT_NULL(client->menu.on_entity_selected);
    if (client->menu.on_entity_selected)
        T_ASSERT(!client->menu.on_entity_selected(&g_edicts[0], enemy)); /* a forged entity number */
    T_EQ(G_ResolveRallyTarget(producer, NULL, &resolved), RALLY_TARGET_SELF);
    rlf_end(client);
}

#endif
