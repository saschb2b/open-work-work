#ifdef BZ_TESTS
/*
 * t_control_lock.c - while the script holds the player's control, no key plays (issue #2961). In 1.29.2 the number
 * pad, F1, F8, a group's digit, Hold's H, Tab and Space all did nothing under EnableUserControl(false), in cinematic
 * mode and with the interface hidden alone (input-no-control.j). Ours took every one of them, so a player could spend
 * a Hero's potion or walk its units out of a cutscene. Escape still skips it. The same holds under a script's
 * PauseGame (input-pause-orders.j, #2994), where ours kept the keys and played them once the game went on.
 */
#include "t_utils.h"

typedef enum { CTL_FREE, CTL_NO_CONTROL, CTL_HIDDEN, CTL_PAUSED, CTL_STATES } ctlState_t;

static void ctl_set(gameClient_t *client, ctlState_t state) {
    client->no_control = state == CTL_NO_CONTROL;
    client->ps.client_ui_state = state == CTL_HIDDEN ? CLIENT_UI_CINEMATIC : CLIENT_UI_GAME;
    level.script_paused = state == CTL_PAUSED;
}

TEST(wc3_control_lock, no_key_uses_an_item_or_selects_while_the_script_holds_control) {
    FOR_LOOP(state, CTL_STATES) {
        char number[16];
        setup_test_world();
        edict_t *player = &g_edicts[0];
        gameClient_t *client = player->client;
        edict_t *hero = alloc_test_unit(FS_SLKKey("Hpal"), 0, 0), *other = alloc_test_unit(FS_SLKKey("hfoo"), 200, 0);
        hero->s.player = other->s.player = client->ps.number;
        hero->svflags |= SVF_MONSTER, other->svflags |= SVF_MONSTER;
        hero->targtype = other->targtype = TARG_GROUND;
        hero->health.value = hero->health.max_value = other->health.value = other->health.max_value = 100;
        edict_t *scroll = alloc_test_unit(FS_SLKKey("spro"), 0, 0);
        SP_SpawnItem(scroll), gi.LinkEntity(scroll);
        T_ASSERT(G_AddItemToSlot(hero, scroll, 0));
        uint32_t const charges = G_ItemCharges(scroll);
        G_SelectEntity(client, hero);
        snprintf(number, sizeof(number), "%u", (unsigned)other->s.number);

        ctl_set(client, (ctlState_t)state);
        G_ClientCommand(player, 2, (cstring_t[]){ "inventory", "0" });
        bool const used = G_InventoryItem(hero, 0) != scroll || G_ItemCharges(scroll) < charges;
        T_EQ(used, state == CTL_FREE);
        G_ClientCommand(player, 2, (cstring_t[]){ "select", number });
        T_EQ(G_IsEntitySelected(client, other), state == CTL_FREE);
        ctl_set(client, CTL_FREE);
    }
}

TEST(wc3_control_lock, escape_is_still_heard) {
    edict_t *player = &g_edicts[0];
    setup_test_world();
    for (ctlState_t state = CTL_NO_CONTROL; state < CTL_PAUSED; state++) {
        ctl_set(player->client, state);
        T_ASSERT(!G_ControlRefuses(player, 1, (cstring_t[]){ "cancel" }));
        T_ASSERT(!G_ControlRefuses(player, 2, (cstring_t[]){ "button", "CmdCancel" })); /* the card's Escape */
        T_ASSERT(!G_ControlRefuses(player, 2, (cstring_t[]){ "say", "hello" }));
        T_ASSERT(G_ControlRefuses(player, 2, (cstring_t[]){ "button", "CmdHoldPos" }));
        T_ASSERT(G_ControlRefuses(player, 1, (cstring_t[]){ "quickcamera" }));
    }
    ctl_set(player->client, CTL_PAUSED);
    T_ASSERT(!G_PauseRefuses(player, 1, (cstring_t[]){ "cancel" }));
    T_ASSERT(!G_PauseRefuses(player, 2, (cstring_t[]){ "button", "CmdCancel" }));
    T_ASSERT(!G_PauseRefuses(player, 2, (cstring_t[]){ "say", "hello" }));
    T_ASSERT(G_PauseRefuses(player, 2, (cstring_t[]){ "button", "CmdHoldPos" }));
    ctl_set(player->client, CTL_FREE);
    T_ASSERT(!G_ControlRefuses(player, 2, (cstring_t[]){ "button", "CmdHoldPos" }));
    T_ASSERT(!G_PauseRefuses(player, 2, (cstring_t[]){ "button", "CmdHoldPos" }));
}
#endif
