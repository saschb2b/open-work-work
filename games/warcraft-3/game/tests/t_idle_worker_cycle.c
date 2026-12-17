#ifdef BZ_TESTS
#include "t_utils.h"

static uint32_t iwc_hud_flags;
static uint32_t iwc_hud_hint;

static void iwc_write(pfWriteType_t type, void const *data) {
    if (type != PF_UIFRAME) return;
    uiFrame_t const *frame = data;
    if (frame->onclick && !strncmp(frame->onclick, "idleworker ", 11)) {
        iwc_hud_flags = frame->flagsvalue;
        iwc_hud_hint = (uint32_t)strtoul(frame->onclick + 11, NULL, 10);
    }
}

static void iwc_unicast(edict_t *recipient) { (void)recipient; }

static edict_t *iwc_worker(float x, float y) {
    edict_t *worker = alloc_test_unit(FS_SLKKey("hpea"), x, y);
    worker->s.player = 0;
    worker->svflags |= SVF_MONSTER;
    worker->stand = unit_stand;
    unit_stand(worker);
    return worker;
}

static edict_t *iwc_unit(uint32_t id, float x, float y) {
    edict_t *unit = alloc_test_unit(id, x, y);
    unit->s.player = 0;
    unit->svflags |= SVF_MONSTER;
    unit->stand = unit_stand;
    unit_stand(unit);
    return unit;
}

static void iwc_cmd(edict_t *player, edict_t const *hint, bool shift) {
    char argument[16];
    cstring_t argv[3];
    uint32_t argc = 0;

    argv[argc++] = "idleworker";
    if (hint) {
        snprintf(argument, sizeof(argument), "%u", (unsigned)hint->s.number);
        argv[argc++] = argument;
    }
    if (shift) argv[argc++] = "queue";
    G_ClientCommand(player, argc, argv);
}

static void iwc_expect_single(edict_t *player, edict_t const *expected) {
    uint32_t count = 0;
    FOR_SELECTED_UNITS(player->client, ent) { (void)ent; count++; }
    T_EQ(count, 1);
    T_ASSERT(G_IsEntitySelected(player->client, (edict_t *)expected));
    T_FEQ(player->client->camera.state.position.x, expected->s.origin2.x, 0.001f);
    T_FEQ(player->client->camera.state.position.y, expected->s.origin2.y, 0.001f);
}

TEST(wc3_idle_worker_cycle, hud_and_f8_cycle_within_one_second_and_wrap) {
    reset_entities();
    setup_test_world();
    level.time = 5000;
    edict_t *player = G_GetPlayerEntityByNumber(0);
    edict_t *w1 = iwc_worker(64, 64);
    edict_t *w2 = iwc_worker(256, 96);
    edict_t *w3 = iwc_worker(512, 128);

    /* Repeated HUD clicks within 1000 ms cycle W1 -> W2 -> W3 -> W1 even with the same stale button hint. */
    iwc_cmd(player, w1, false);
    iwc_expect_single(player, w1);
    level.time += 400;
    iwc_cmd(player, w1, false);
    iwc_expect_single(player, w2);
    level.time += 400;
    iwc_cmd(player, w1, false);
    iwc_expect_single(player, w3);
    level.time += 400;
    iwc_cmd(player, w1, false);
    iwc_expect_single(player, w1);

    /* F8 shares the same cursor and timer with HUD clicks and continues W2 -> W3 -> W1 -> W2. */
    level.time += 400;
    iwc_cmd(player, NULL, false);
    iwc_expect_single(player, w2);
    level.time += 900;
    iwc_cmd(player, NULL, false);
    iwc_expect_single(player, w3);
    level.time += 250;
    iwc_cmd(player, NULL, false);
    iwc_expect_single(player, w1);
}

TEST(wc3_idle_worker_cycle, interval_at_one_second_resets_to_first_eligible_worker) {
    reset_entities();
    setup_test_world();
    level.time = 5000;
    edict_t *player = G_GetPlayerEntityByNumber(0);
    edict_t *w1 = iwc_worker(64, 64);
    edict_t *w2 = iwc_worker(256, 96);
    edict_t *w3 = iwc_worker(512, 128);

    iwc_cmd(player, NULL, false);
    iwc_expect_single(player, w1);

    /* 999 ms is still inside the 1.29.2 cycle window (< 1000 ms). */
    level.time += 999;
    iwc_cmd(player, NULL, false);
    iwc_expect_single(player, w2);

    /* Exactly 1000 ms resets back to the first eligible idle worker. */
    level.time += 1000;
    iwc_cmd(player, NULL, false);
    iwc_expect_single(player, w1);

    /* 1200 ms (#2006's input-groups spacing) also stays on the first eligible worker. */
    level.time += 1200;
    iwc_cmd(player, NULL, false);
    iwc_expect_single(player, w1);

    /* Making W1 busy and W2 hidden leaves W3 as the first eligible worker. */
    T_ASSERT(unit_issueorder(w1, "patrol", &MAKE(vec2_t, 320, 320)));
    w2->s.renderfx |= RF_HIDDEN;
    level.time += 1200;
    iwc_cmd(player, w1, false);
    iwc_expect_single(player, w3);

    /* Once W1 stops, resetting after >= 1000 ms returns to W1. */
    T_ASSERT(unit_issueimmediateorder(w1, "stop"));
    level.time += 1200;
    iwc_cmd(player, w3, false);
    iwc_expect_single(player, w1);
}

TEST(wc3_idle_worker_cycle, initial_and_intervening_selection_follow_1292) {
    reset_entities();
    setup_test_world();
    level.time = 5000;
    edict_t *player = G_GetPlayerEntityByNumber(0);
    edict_t *w1 = iwc_worker(64, 64);
    edict_t *w2 = iwc_worker(256, 96);
    edict_t *w3 = iwc_worker(512, 128);
    edict_t *foot = iwc_unit(FS_SLKKey("hfoo"), 128, 256);

    /* W2 already selected before any idle-worker activation: first press picks W1, then W2, then W3. */
    G_SelectEntity(player->client, w2);
    iwc_cmd(player, NULL, false);
    iwc_expect_single(player, w1);
    level.time += 400;
    iwc_cmd(player, NULL, false);
    iwc_expect_single(player, w2);

    /* Selecting another unit mid-cycle does not reset the cursor within < 1000 ms. */
    G_DeselectEntity(player->client, w2);
    G_SelectEntity(player->client, foot);
    level.time += 400;
    iwc_cmd(player, NULL, false);
    iwc_expect_single(player, w3);

    /* All three workers selected after timeout: first click replaces with W1 alone, then W2 alone. */
    level.time += 1500;
    G_SelectEntity(player->client, w1);
    G_SelectEntity(player->client, w2);
    G_SelectEntity(player->client, w3);
    iwc_cmd(player, w1, false);
    iwc_expect_single(player, w1);
    level.time += 400;
    iwc_cmd(player, w1, false);
    iwc_expect_single(player, w2);

    /* W1 already selected with camera moved away: activation after >= 1000 ms re-centers on W1. */
    level.time += 1500;
    G_DeselectEntity(player->client, w2);
    G_SelectEntity(player->client, w1);
    player->client->camera.state.position = (vec2_t){ 900.0f, 900.0f };
    iwc_cmd(player, NULL, false);
    iwc_expect_single(player, w1);
}

TEST(wc3_idle_worker_cycle, mid_cycle_busy_new_worker_and_coop_views) {
    reset_entities();
    setup_test_world();
    level.time = 5000;
    edict_t *player = G_GetPlayerEntityByNumber(0);
    edict_t *w1 = iwc_worker(64, 64);
    edict_t *w2 = iwc_worker(256, 96);
    edict_t *w3 = iwc_worker(512, 128);

    /* W1 selected, then W2 goes on patrol mid-cycle: next click within < 1000 ms skips W2 to W3. */
    iwc_cmd(player, w1, false);
    iwc_expect_single(player, w1);
    T_ASSERT(unit_issueorder(w2, "patrol", &MAKE(vec2_t, 400, 400)));
    level.time += 400;
    iwc_cmd(player, w1, false);
    iwc_expect_single(player, w3);
    level.time += 400;
    iwc_cmd(player, w1, false);
    iwc_expect_single(player, w1);

    /* W2 stops and W4 spawns: full cycle visits W1 -> W2 -> W3 -> W4 -> W1 in roster order. */
    T_ASSERT(unit_issueimmediateorder(w2, "stop"));
    edict_t *w4 = iwc_worker(768, 160);
    level.time += 400;
    iwc_cmd(player, NULL, false);
    iwc_expect_single(player, w2);
    level.time += 400;
    iwc_cmd(player, NULL, false);
    iwc_expect_single(player, w3);
    level.time += 400;
    iwc_cmd(player, NULL, false);
    iwc_expect_single(player, w4);
    level.time += 400;
    iwc_cmd(player, NULL, false);
    iwc_expect_single(player, w1);

    /* A shared-seat co-op guest view cycles independently from view 0. */
    G_ClientView(player, 1, CLIENT_VIEW_ENTER);
    iwc_cmd(player, NULL, false);
    iwc_expect_single(player, w1);
    level.time += 400;
    iwc_cmd(player, NULL, false);
    iwc_expect_single(player, w2);
    G_ClientView(player, 1, CLIENT_VIEW_EXIT);
    T_EQ(G_GetMainSelectedUnit(player->client), w1);

    /* When all workers become busy, activation clears the cycle cursor and leaves selection alone. */
    T_ASSERT(unit_issueorder(w1, "patrol", &MAKE(vec2_t, 400, 400)));
    T_ASSERT(unit_issueorder(w2, "patrol", &MAKE(vec2_t, 400, 400)));
    T_ASSERT(unit_issueorder(w3, "patrol", &MAKE(vec2_t, 400, 400)));
    T_ASSERT(unit_issueorder(w4, "patrol", &MAKE(vec2_t, 400, 400)));
    level.time += 400;
    iwc_cmd(player, NULL, false);
    T_EQ(player->client->shortcuts.last_idle_worker, 0);
    T_ASSERT(G_IsEntitySelected(player->client, w1));
    G_ResetClientViews();
}

TEST(wc3_idle_worker_cycle, shift_idle_worker_toggles_selection_while_cycling_and_centering) {
    reset_entities();
    setup_test_world();
    level.time = 5000;
    edict_t *player = G_GetPlayerEntityByNumber(0);
    void (*old_write)(pfWriteType_t, void const *) = gi.Write;
    void (*old_unicast)(edict_t *) = gi.unicast;
    gi.Write = iwc_write;
    gi.unicast = iwc_unicast;

    edict_t *w1 = iwc_worker(64, 64);
    edict_t *w2 = iwc_worker(256, 96);
    edict_t *w3 = iwc_worker(512, 128);
    edict_t *foot = iwc_unit(FS_SLKKey("hfoo"), 128, 256);
    edict_t *hall = iwc_unit(FS_SLKKey("htow"), 384, 384);

    /* HUD idle-worker button sets UIFLAG_ORDER_QUEUEABLE so Shift-click appends "queue". */
    iwc_hud_flags = 0;
    iwc_hud_hint = 0;
    UI_WriteUnitShortcutLayer(player);
    T_EQ(iwc_hud_hint, w1->s.number);
    T_ASSERT(iwc_hud_flags & UIFLAG_ORDER_QUEUEABLE);

    /* Starting with Footman selected, Shift+click adds W1, W2, W3, then toggles W1 off while centering on each. */
    G_SelectEntity(player->client, foot);
    iwc_cmd(player, w1, true);
    T_ASSERT(G_IsEntitySelected(player->client, foot));
    T_ASSERT(G_IsEntitySelected(player->client, w1));
    T_FEQ(player->client->camera.state.position.x, w1->s.origin2.x, 0.001f);

    level.time += 400;
    iwc_cmd(player, NULL, true);
    T_ASSERT(G_IsEntitySelected(player->client, foot));
    T_ASSERT(G_IsEntitySelected(player->client, w1));
    T_ASSERT(G_IsEntitySelected(player->client, w2));
    T_FEQ(player->client->camera.state.position.x, w2->s.origin2.x, 0.001f);

    level.time += 400;
    iwc_cmd(player, w1, true);
    T_ASSERT(G_IsEntitySelected(player->client, w3));
    T_FEQ(player->client->camera.state.position.x, w3->s.origin2.x, 0.001f);

    level.time += 400;
    iwc_cmd(player, NULL, true);
    T_ASSERT(G_IsEntitySelected(player->client, foot));
    T_ASSERT(!G_IsEntitySelected(player->client, w1));
    T_ASSERT(G_IsEntitySelected(player->client, w2));
    T_ASSERT(G_IsEntitySelected(player->client, w3));
    T_FEQ(player->client->camera.state.position.x, w1->s.origin2.x, 0.001f);

    /* Buildings and units never mix: Shift+idleworker from a Town Hall selects the worker alone. */
    level.time += 1500;
    FOR_SELECTED_UNITS(player->client, sel) G_DeselectEntity(player->client, sel);
    G_SelectEntity(player->client, hall);
    iwc_cmd(player, NULL, true);
    iwc_expect_single(player, w1);

    G_ClearUnitShortcutVitals(player->client);
    gi.Write = old_write;
    gi.unicast = old_unicast;
}
#endif
