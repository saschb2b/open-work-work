#ifdef BZ_TESTS
/* #1874: 1.29.2 shows a Cancel button (CmdCancel, bottom right of the card) while a building trains or researches
 * (tools/parity/probes/input-hud.j stage 5, a Barracks with three trainings queued; shot hud05-barracks-queue), and
 * pressing it cancels the last queued item as the Cancel order does (#1677). The card offered Cancel only for a
 * reviving Hero, and the button's command ignored a training queue. */
#include "t_utils.h"

void unit_build(edict_t *self, uint32_t class_id); /* skills/s_train.c */

static bool cbt_has_cancel(edict_t *ent, gameCommandButton_t *found) {
    gameCommandButton_t buttons[12];
    uint8_t count = G_GetCommandButtons(ent, buttons, 12);
    FOR_LOOP(i, count) if (!strcmp(buttons[i].command, STR_CmdCancel)) return *found = buttons[i], true;
    return false;
}

TEST(wc3_cancel_button, a_training_barracks_shows_cancel_and_it_drops_the_last_unit) {
    edict_t *clent = G_GetPlayerEntityByNumber(0);
    gameClient_t *client = &game.clients[0];
    edict_t *bar;
    gameCommandButton_t cancel;
    uint32_t cancels = 0;

    reset_entities(); setup_test_world();
    client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = 100;
    client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 1000;
    bar = alloc_test_unit(MAKEFOURCC('h','b','a','r'), 0, 0);
    bar->s.player = client->ps.number;
    bar->s.flags |= EF_BUILDING;
    bar->runtime.flags |= UNIT_BALANCE_BUILDING;
    T_ASSERT(!cbt_has_cancel(bar, &cancel));

    FOR_LOOP(i, 3) unit_build(bar, MAKEFOURCC('h','f','o','o'));
    T_ASSERT(cbt_has_cancel(bar, &cancel)); /* its cell is CommandFunc.txt's ButtonPos (3,2 in 1.29.2's data) */

    G_SelectEntity(client, bar);
    level.events.read = level.events.write = 0;
    CMD_CancelCommand(clent);
    T_EQ(G_ProductionQueueCount(bar), 2);
    for (uint32_t i = 0; i < level.events.write; i++) cancels += G_QueuedEvent(i)->type == EVENT_PLAYER_UNIT_TRAIN_CANCEL;
    T_EQ(cancels, 1);
    reset_entities(); setup_test_world();
}
#endif
