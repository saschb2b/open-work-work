#ifdef BZ_TESTS
#include "t_utils.h"

static edict_t *smi_footman(uint32_t owner, int32_t event_weight, float x) {
    edict_t *unit = alloc_test_unit(FS_SLKKey("hfoo"), x, 64.0f);
    unit->s.player = owner;
    unit->user_data = event_weight;
    unit->svflags |= SVF_MONSTER;
    return unit;
}

static void smi_click(edict_t *player, edict_t *anchor, edict_t *const *peers) {
    char clicked[16], first[16], second[16];
    snprintf(clicked, sizeof(clicked), "%u", (unsigned)anchor->s.number);
    if (peers) {
        snprintf(first, sizeof(first), "%u", (unsigned)peers[0]->s.number);
        snprintf(second, sizeof(second), "%u", (unsigned)peers[1]->s.number);
        G_ClientCommand(player, 5, (cstring_t[]){ "select", clicked, "sametype", first, second });
    } else {
        G_ClientCommand(player, 2, (cstring_t[]){ "select", clicked });
    }
    G_RunEvents();
    jass_runevents(level.vm);
}

TEST(wc3_sametype_inspection, foreign_anchor_stays_selected_and_emits_its_own_events) {
    reset_entities();
    setup_test_world();
    edict_t *player = G_GetPlayerEntityByNumber(0);
    gameClient_t *client = player->client;
    player_t *ally_player = G_GetPlayerByNumber(1);
    player_t *enemy_player = G_GetPlayerByNumber(2);
    edict_t *enemy = smi_footman(2, 1, 96.0f);
    edict_t *ally = smi_footman(1, 10, 128.0f);
    edict_t *own[] = { smi_footman(0, 100, 160.0f), smi_footman(0, 1000, 192.0f) };
    G_SetPlayerAlliance(&client->ps, ally_player, ALLIANCE_PASSIVE, true);
    G_SetPlayerAlliance(ally_player, &client->ps, ALLIANCE_PASSIVE, true);
    G_SetPlayerAlliance(&client->ps, ally_player, ALLIANCE_SHARED_CONTROL, true);
    G_SetPlayerAlliance(ally_player, &client->ps, ALLIANCE_SHARED_CONTROL, false);
    G_SetPlayerAlliance(&client->ps, enemy_player, ALLIANCE_PASSIVE, false);
    client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 0;
    client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 0;

    /* A unit's tag contributes to a different decimal column so a duplicate
     * event or a selected event for the wrong Footman changes the result. */
    T_ASSERT(run_test_jass(
        "function onSelect takes nothing returns nothing\n"
        "  call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD) + GetUnitUserData(GetTriggerUnit()))\n"
        "endfunction\n"
        "function onDeselect takes nothing returns nothing\n"
        "  call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER, GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_LUMBER) + GetUnitUserData(GetTriggerUnit()))\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local trigger selected = CreateTrigger()\n"
        "  local trigger deselected = CreateTrigger()\n"
        "  call TriggerRegisterPlayerUnitEvent(selected, Player(0), EVENT_PLAYER_UNIT_SELECTED, null)\n"
        "  call TriggerRegisterPlayerUnitEvent(deselected, Player(0), EVENT_PLAYER_UNIT_DESELECTED, null)\n"
        "  call TriggerAddAction(selected, function onSelect)\n"
        "  call TriggerAddAction(deselected, function onDeselect)\n"
        "endfunction\n"));
    T_ASSERT(G_UnitCanBeSelected(client, enemy));
    T_ASSERT(G_UnitCanBeSelected(client, ally));
    T_ASSERT(!G_UnitCanControl(client, enemy) && !G_UnitCanControl(client, ally));

    smi_click(player, enemy, own); /* Ctrl-click */
    T_ASSERT(G_IsEntitySelected(client, enemy));
    T_ASSERT(!G_IsEntitySelected(client, own[0]) && !G_IsEntitySelected(client, own[1]));
    T_EQ(client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 1);
    T_EQ(client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER], 0);

    smi_click(player, ally, NULL);
    T_ASSERT(G_IsEntitySelected(client, ally));
    T_EQ(client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 11);
    T_EQ(client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER], 1);
    smi_click(player, ally, own); /* the second click emits SELECT again */
    T_ASSERT(G_IsEntitySelected(client, ally));
    T_ASSERT(!G_IsEntitySelected(client, own[0]) && !G_IsEntitySelected(client, own[1]));
    T_EQ(client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 21);
    T_EQ(client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER], 1);

    enemy->s.flags |= EF_NOT_SELECTABLE;
    smi_click(player, enemy, own);
    T_ASSERT(G_IsEntitySelected(client, ally));
    T_EQ(client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 21);
    T_EQ(client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER], 1);

    smi_click(player, own[0], own);
    T_ASSERT(!G_IsEntitySelected(client, ally));
    T_ASSERT(G_IsEntitySelected(client, own[0]) && G_IsEntitySelected(client, own[1]));
    T_EQ(client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 1121);
    T_EQ(client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER], 11);

    G_SetPlayerAlliance(ally_player, &client->ps, ALLIANCE_SHARED_CONTROL, true);
    T_ASSERT(G_UnitCanControl(client, ally));
    smi_click(player, ally, own);
    T_ASSERT(G_IsEntitySelected(client, ally));
    T_ASSERT(!G_IsEntitySelected(client, own[0]) && !G_IsEntitySelected(client, own[1]));
    T_EQ(client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 1131);
    T_EQ(client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER], 1111);
}
#endif
