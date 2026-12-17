#ifdef BZ_TESTS
#include "t_utils.h"

static uint32_t iwf_hud_hint;

static void iwf_write(pfWriteType_t type, void const *data) {
    if (type != PF_UIFRAME) return;
    uiFrame_t const *frame = data;
    if (frame->onclick && !strncmp(frame->onclick, "idleworker ", 11))
        iwf_hud_hint = (uint32_t)strtoul(frame->onclick + 11, NULL, 10);
}

static void iwf_unicast(edict_t *recipient) { (void)recipient; }

static edict_t *iwf_worker(float x, float y) {
    edict_t *worker = alloc_test_unit(FS_SLKKey("hpea"), x, y);
    worker->s.player = 0;
    worker->svflags |= SVF_MONSTER;
    worker->stand = unit_stand;
    unit_stand(worker);
    return worker;
}

static void iwf_activate(edict_t *player, edict_t *hint, edict_t *expected) {
    char argument[16];
    snprintf(argument, sizeof(argument), "%u", (unsigned)(hint ? hint->s.number : 0));
    level.time += 1200; /* >= 1000 ms resets the 1.29.2 cycle window to the first eligible worker (#2006, #2762). */
    G_ClientCommand(player, hint ? 2 : 1, (cstring_t[]){ "idleworker", argument });
    T_EQ(G_GetMainSelectedUnit(player->client), expected);
    T_FEQ(player->client->camera.state.position.x, expected->s.origin2.x, 0.001f);
    T_FEQ(player->client->camera.state.position.y, expected->s.origin2.y, 0.001f);
}

TEST(wc3_idle_worker_first, function_key_and_hud_choose_the_first_current_eligible_worker) {
    reset_entities();
    setup_test_world();
    level.time = 5000;
    edict_t *player = G_GetPlayerEntityByNumber(0);
    G_ResetClientViews();
    uint32_t const old_worker = player->client->shortcuts.last_idle_worker;
    player->client->shortcuts.last_idle_worker = 0;
    void (*old_write)(pfWriteType_t, void const *) = gi.Write;
    void (*old_unicast)(edict_t *) = gi.unicast;
    gi.Write = iwf_write;
    gi.unicast = iwf_unicast;
    edict_t *first = iwf_worker(64, 64);
    edict_t *second = iwf_worker(160, 96);
    edict_t *third = iwf_worker(320, 128);
    T_ASSERT(G_UnitShowsIdleWorkerShortcut(player->client, first));
    T_ASSERT(G_UnitShowsIdleWorkerShortcut(player->client, second));
    T_ASSERT(G_UnitShowsIdleWorkerShortcut(player->client, third));

    iwf_activate(player, NULL, first);
    iwf_activate(player, NULL, first);
    iwf_activate(player, first, first);
    iwf_activate(player, second, first);
    iwf_hud_hint = 0;
    UI_WriteUnitShortcutLayer(player);
    T_EQ(iwf_hud_hint, first->s.number);

    T_ASSERT(unit_issueorder(first, "patrol", &MAKE(vec2_t, 320, 320)));
    T_ASSERT(!G_UnitShowsIdleWorkerShortcut(player->client, first));
    iwf_activate(player, first, second);
    iwf_activate(player, NULL, second);

    second->s.renderfx |= RF_HIDDEN;
    T_ASSERT(!G_UnitShowsIdleWorkerShortcut(player->client, second));
    iwf_activate(player, second, third);
    iwf_activate(player, NULL, third);
    iwf_hud_hint = 0;
    UI_WriteUnitShortcutLayer(player);
    T_EQ(iwf_hud_hint, third->s.number);

    T_ASSERT(unit_issueimmediateorder(first, "stop"));
    T_ASSERT(G_UnitShowsIdleWorkerShortcut(player->client, first));
    iwf_activate(player, third, first);
    G_DeselectEntity(player->client, first);
    G_SelectEntity(player->client, third);
    G_ClientView(player, 1, CLIENT_VIEW_ENTER);
    iwf_activate(player, NULL, first);
    G_ClientView(player, 1, CLIENT_VIEW_EXIT);
    T_EQ(G_GetMainSelectedUnit(player->client), third);

    player->client->shortcuts.last_idle_worker = old_worker;
    gi.Write = old_write;
    gi.unicast = old_unicast;
    G_ResetClientViews();
    reset_entities();
}
#endif
