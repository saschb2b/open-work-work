#ifdef BZ_TESTS
#include "t_utils.h"
#include "../player/selection_prefs.h"

static edict_t *sma_unit(uint32_t type, int32_t event_tag, float x) {
    edict_t *unit = alloc_test_unit(type, x, 64.0f);
    unit->s.player = 0;
    unit->user_data = event_tag;
    unit->svflags |= SVF_MONSTER;
    return unit;
}

static void sma_dispatch(edict_t *player, uint32_t argc, cstring_t *argv) {
    G_ClientCommand(player, argc, argv);
    G_RunEvents();
    jass_runevents(level.vm);
}

static edict_t *sma_setup(void) {
    reset_entities();
    setup_test_world();
    edict_t *player = G_GetPlayerEntityByNumber(0);
    player->client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 0;
    player->client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 0;
    /* Append the unit's tag to the event counter to record both order and multiplicity. */
    T_ASSERT(run_test_jass(
        "function onSelect takes nothing returns nothing\n"
        "  call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD) * 10 + GetUnitUserData(GetTriggerUnit()))\n"
        "endfunction\n"
        "function onDeselect takes nothing returns nothing\n"
        "  call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER, GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER) * 10 + GetUnitUserData(GetTriggerUnit()))\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local trigger selected = CreateTrigger()\n"
        "  local trigger deselected = CreateTrigger()\n"
        "  call TriggerRegisterPlayerUnitEvent(selected, Player(0), EVENT_PLAYER_UNIT_SELECTED, null)\n"
        "  call TriggerRegisterPlayerUnitEvent(deselected, Player(0), EVENT_PLAYER_UNIT_DESELECTED, null)\n"
        "  call TriggerAddAction(selected, function onSelect)\n"
        "  call TriggerAddAction(deselected, function onDeselect)\n"
        "endfunction\n"));
    return player;
}

TEST(wc3_sametype_add, additive_gather_preserves_unrelated_member_and_reselects_its_peers) {
    edict_t *player = sma_setup();
    gameClient_t *client = player->client;
    uint32_t const rifle = FS_SLKKey("hrif");
    edict_t *footman = sma_unit(FS_SLKKey("hfoo"), 1, 96.0f);
    edict_t *first = sma_unit(rifle, 2, 128.0f);
    edict_t *second = sma_unit(rifle, 3, 160.0f);
    edict_t *third = sma_unit(rifle, 4, 192.0f);
    edict_t *offscreen = sma_unit(rifle, 5, 800.0f);
    edict_t *hidden = sma_unit(rifle, 6, 224.0f);
    char footman_num[16], first_num[16], second_num[16], third_num[16], hidden_num[16];
    snprintf(footman_num, sizeof(footman_num), "%u", (unsigned)footman->s.number);
    snprintf(first_num, sizeof(first_num), "%u", (unsigned)first->s.number);
    snprintf(second_num, sizeof(second_num), "%u", (unsigned)second->s.number);
    snprintf(third_num, sizeof(third_num), "%u", (unsigned)third->s.number);
    snprintf(hidden_num, sizeof(hidden_num), "%u", (unsigned)hidden->s.number);
    hidden->s.renderfx |= RF_HIDDEN;
    cstring_t select_footman[] = { "select", footman_num };
    cstring_t first_click[] = { "select", first_num, "queue" };
    cstring_t expansion[] = { "select", first_num, "sametype", second_num, third_num, second_num,
                             footman_num, hidden_num, "queue" };
    cstring_t singleton[] = { "select", first_num, "sametype", "queue" };

    sma_dispatch(player, 2, select_footman);
    sma_dispatch(player, 3, first_click);
    T_ASSERT(G_IsEntitySelected(client, footman) && G_IsEntitySelected(client, first));
    T_EQ(client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 12);
    sma_dispatch(player, 4, singleton);
    T_ASSERT(G_IsEntitySelected(client, first));
    T_EQ(client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 122);
    T_EQ(client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER], 0);

    client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 0;
    sma_dispatch(player, sizeof(expansion) / sizeof(*expansion), expansion);
    T_ASSERT(G_IsEntitySelected(client, footman) && G_IsEntitySelected(client, first));
    T_ASSERT(G_IsEntitySelected(client, second) && G_IsEntitySelected(client, third));
    T_ASSERT(!G_IsEntitySelected(client, offscreen) && !G_IsEntitySelected(client, hidden));
    T_EQ(client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 234);
    T_EQ(client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER], 0);

    client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 0;
    sma_dispatch(player, 3, first_click);
    T_ASSERT(!G_IsEntitySelected(client, first));
    T_EQ(client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER], 2);
    sma_dispatch(player, sizeof(expansion) / sizeof(*expansion), expansion);
    T_ASSERT(G_IsEntitySelected(client, footman) && G_IsEntitySelected(client, first));
    T_ASSERT(G_IsEntitySelected(client, second) && G_IsEntitySelected(client, third));
    T_EQ(client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 234);
    T_EQ(client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER], 2);
}

TEST(wc3_sametype_add, expansion_does_not_emit_for_a_capped_out_candidate) {
    edict_t *player = sma_setup();
    gameClient_t *client = player->client;
    uint32_t const rifle = FS_SLKKey("hrif");
    edict_t *first = sma_unit(rifle, 2, 64.0f);
    edict_t *overflow = sma_unit(rifle, 3, 96.0f);
    char first_num[16], overflow_num[16];
    snprintf(first_num, sizeof(first_num), "%u", (unsigned)first->s.number);
    snprintf(overflow_num, sizeof(overflow_num), "%u", (unsigned)overflow->s.number);
    uint32_t const limit = G_SelectionLimit(client);
    FOR_LOOP(i, limit - 1) G_SelectEntity(client, sma_unit(FS_SLKKey("hfoo"), 1, 128.0f + i * 32.0f));
    G_SelectEntity(client, first);

    sma_dispatch(player, 5, (cstring_t[]){ "select", first_num, "sametype", overflow_num, "queue" });
    T_ASSERT(G_IsEntitySelected(client, first));
    T_ASSERT(!G_IsEntitySelected(client, overflow));
    T_EQ(client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 2);
    T_EQ(client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER], 0);
    edict_t *selected[WC3_SELECTION_MAX];
    T_EQ(G_GetOrderedSelectedUnits(client, selected, WC3_SELECTION_MAX), limit);
}
#endif
