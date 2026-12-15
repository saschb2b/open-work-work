#ifdef BZ_TESTS
#include "t_utils.h"

static char order_error_text[128];
static unsigned order_error_sounds;
static bool order_error_layer;

static char const order_error_script[] =
    "function ScriptTrain takes unit barracks, integer unitId returns boolean\n"
    "    return IssueImmediateOrderById(barracks, unitId)\n"
    "endfunction\n"
    "function ScriptPickup takes unit hero, item target returns boolean\n"
    "    return IssueTargetOrder(hero, \"smart\", target)\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    "endfunction\n";

static bool order_error_script_train(edict_t *barracks, uint32_t type) {
    jass_pushfunction(level.vm, jass_functionbyname(level.vm, "ScriptTrain"));
    jass_pushlighthandle(level.vm, barracks, "unit");
    jass_pushinteger(level.vm, type);
    jass_call(level.vm, 2);
    T_ASSERT(!jass_rterror_pending(level.vm));
    return jass_popboolean(level.vm);
}

static bool order_error_script_pickup(edict_t *hero, edict_t *item) {
    jass_pushfunction(level.vm, jass_functionbyname(level.vm, "ScriptPickup"));
    jass_pushlighthandle(level.vm, hero, "unit");
    jass_pushlighthandle(level.vm, item, "item");
    jass_call(level.vm, 2);
    T_ASSERT(!jass_rterror_pending(level.vm));
    return jass_popboolean(level.vm);
}

static void order_error_write(pfWriteType_t type, void const *value) {
    if (type == PF_BYTE) order_error_layer = *(int32_t const *)value == WC3_LAYER_COMMAND_ERROR;
    if (type != PF_UIFRAME || !order_error_layer) return;
    uiFrame_t const *frame = value;
    if (frame->text && frame->text[0])
        strlcpy(order_error_text, frame->text, sizeof(order_error_text));
    order_error_layer = false;
}

static void order_error_unicast(edict_t *recipient) { (void)recipient; }

static void order_error_sound(edict_t *ent, int channel, int sound, float volume, float attenuation, float offset) {
    if (ent == g_edicts && channel == (CHAN_OWNER | CHAN_RELIABLE)) order_error_sounds++;
}

static void order_error_policy(vec3_t const *origin, edict_t *ent, int channel, int sound, float volume,
                               float attenuation, float offset, soundPolicy_t const *policy) {
    order_error_sound(ent, channel, sound, volume, attenuation, offset);
}

static void order_error_clear(void) {
    order_error_text[0] = 0;
    order_error_sounds = 0;
    order_error_layer = false;
}

typedef struct {
    __typeof__(gi.Write) write;
    __typeof__(gi.unicast) unicast;
    gameTestMedia_t media;
} orderErrorHooks_t;

static orderErrorHooks_t order_error_setup(void) {
    orderErrorHooks_t const hooks = { gi.Write, gi.unicast, game_test_media };
    reset_entities();
    setup_test_world();
    level.time = 1000;
    g_edicts[0].inuse = true;
    g_edicts[0].client->connected = true;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    gi.Write = order_error_write;
    gi.unicast = order_error_unicast;
    game_test_media.Sound = order_error_sound;
    game_test_media.SoundPolicy = order_error_policy;
    order_error_clear();
    return hooks;
}

static void order_error_restore(orderErrorHooks_t const *hooks) {
    gi.Write = hooks->write;
    gi.unicast = hooks->unicast;
    game_test_media = hooks->media;
    G_CommandErrorReset();
}

TEST(wc3_script_order_feedback, immediate_script_refusal_keeps_mouse_and_hotkey_feedback) {
    static UnitProfile_t const profile = { .trains = "hfoo" };
    static char const balance[] =
        "C;Y1;X1;K\"unitBalanceID\"\nC;X2;K\"goldcost\"\nC;X3;K\"realHP\"\n"
        "C;Y2;X1;K\"hfoo\"\nC;X2;K135\nC;X3;K420\nE\n";
    orderErrorHooks_t const hooks = order_error_setup();
    slkTestData_t *rows = parse_slk_string(balance);
    slkTestData_t *old = G_SetSLKRows("UnitBalance", rows);
    edict_t *player = g_edicts;
    edict_t *barracks = alloc_test_unit(MAKEFOURCC('h','b','a','r'), 0, 0);
    uint32_t const footman = MAKEFOURCC('h','f','o','o');
    barracks->data.UnitProfile = &profile;
    barracks->svflags |= SVF_MONSTER;
    barracks->s.flags |= EF_BUILDING;
    barracks->runtime.flags |= UNIT_BALANCE_BUILDING;
    barracks->targtype = TARG_STRUCTURE;
    player->client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = 20;
    player->client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 4680;
    T_ASSERT(run_test_jass(order_error_script));
    T_ASSERT(!order_error_script_train(barracks, MAKEFOURCC('R','h','m','e')));
    T_STREQ(order_error_text, "");
    T_EQ(order_error_sounds, 0u);

    player->client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 0;
    T_EQ(G_GetTrainCommandState(player->client, barracks, footman, NULL, 0), BUILD_COMMAND_UNAFFORDABLE);
    T_ASSERT(!order_error_script_train(barracks, footman));
    T_STREQ(order_error_text, "");
    T_EQ(order_error_sounds, 0u);

    G_SelectEntity(player->client, barracks);
    T_ASSERT(G_FocusSelectedUnit(player->client, barracks));
    order_error_clear();
    G_ClientCommand(player, 2, (cstring_t[]){ "button", "hfoo" });
    T_STREQ(order_error_text, "Not enough gold.");
    T_EQ(order_error_sounds, 1u);

    order_error_clear();
    G_ClientCommand(player, 6, (cstring_t[]){ "quickcast", "-", "-", "-", "button", "hfoo" });
    T_STREQ(order_error_text, "Not enough gold.");
    T_EQ(order_error_sounds, 1u);
    T_NULL(barracks->build);
    G_SetSLKRows("UnitBalance", old);
    free_slk_rows(rows);
    order_error_restore(&hooks);
}

static edict_t *order_error_item(float x) {
    edict_t *item = alloc_test_unit(MAKEFOURCC('r','a','t','c'), x, 0);
    item->s.model = 1;
    item->movetype = MOVETYPE_NONE;
    item->targtype = TARG_ITEM;
    G_AddItem(item);
    G_GetItem(item)->inventory_slot = -1;
    G_GetItem(item)->in_world = true;
    gi.LinkEntity(item);
    return item;
}

static void order_error_player_pickup(edict_t *hero, edict_t *item) {
    char number[16];
    edict_t *player = g_edicts;
    G_SelectEntity(player->client, hero);
    T_ASSERT(G_FocusSelectedUnit(player->client, hero));
    snprintf(number, sizeof(number), "%d", item->s.number);
    G_ClientCommand(player, 4, (cstring_t[]){ "smart", number, "400", "0" });
}

static void order_error_walk_tick(edict_t *hero) {
    float const x = hero->s.origin2.x;
    level.time += FRAMETIME;
    T_NOT_NULL(hero->currentmove);
    if (hero->currentmove && hero->currentmove->think) hero->currentmove->think(hero);
    T_ASSERT(hero->s.origin2.x > x);
}

static void order_error_saved_pickup(bool scripted, cstring_t file) {
    orderErrorHooks_t const hooks = order_error_setup();
    edict_t *hero = alloc_test_unit(MAKEFOURCC('H','p','a','l'), 0, 0);
    edict_t *item = order_error_item(400);
    int const hero_number = hero->s.number, item_number = item->s.number;
    hero->s.model = 1;
    hero->movetype = MOVETYPE_STEP;
    hero->collision = 16.0f;
    hero->unitinfo.MoveSpeed = 270.0f;
    hero->stand = unit_stand;
    unit_stand(hero);
    gi.LinkEntity(hero);
    T_EQ(G_InventoryCapacity(hero), 6);
    FOR_LOOP(i, 5) T_ASSERT(G_AddItemToSlot(hero, order_error_item(0), i));

    T_ASSERT(run_test_jass(order_error_script));
    if (scripted) T_ASSERT(order_error_script_pickup(hero, item));
    else order_error_player_pickup(hero, item);
    order_error_walk_tick(hero);
    T_ASSERT(hero->goalentity == item);
    T_EQ(G_FindFreeInventorySlot(hero), 5);
    T_ASSERT(WriteGame(file));
    T_ASSERT(ReadGame(file));
    hero = g_edicts + hero_number;
    item = g_edicts + item_number;
    order_error_walk_tick(hero);
    T_ASSERT(hero->goalentity == item);
    T_ASSERT(G_AddItemToSlot(hero, order_error_item(0), 5));

    order_error_clear();
    T_NOT_NULL(hero->currentmove);
    if (hero->currentmove && hero->currentmove->think) hero->currentmove->think(hero);
    T_NULL(hero->goalentity);
    T_ASSERT(G_GetItem(item)->in_world);
    T_STREQ(order_error_text, scripted ? "" : "Inventory is full.");
    T_EQ(order_error_sounds, scripted ? 0u : 1u);

    order_error_clear();
    order_error_player_pickup(hero, item);
    T_STREQ(order_error_text, "Inventory is full.");
    T_EQ(order_error_sounds, 1u);
    T_ASSERT(G_GetItem(item)->in_world);

    if (scripted) {
        T_ASSERT(G_DropItemAtScripted(hero, 5, &hero->s.origin2));
        T_ASSERT(order_error_script_pickup(hero, item));
        T_ASSERT(hero->goalentity == item);
        order_error_player_pickup(hero, item);
        T_ASSERT(hero->goalentity == item);
        T_ASSERT(G_AddItemToSlot(hero, order_error_item(0), 5));
        order_error_clear();
        if (hero->currentmove && hero->currentmove->think) hero->currentmove->think(hero);
        T_NULL(hero->goalentity);
        T_STREQ(order_error_text, "Inventory is full.");
        T_EQ(order_error_sounds, 1u);
    }

    remove(file);
    order_error_restore(&hooks);
}

TEST(wc3_script_order_feedback, a_deferred_script_pickup_stays_quiet_after_loading) {
    order_error_saved_pickup(true, Test_TempPath("wc3-refused-script-pickup.bin"));
}

TEST(wc3_script_order_feedback, a_deferred_mouse_pickup_keeps_feedback_after_loading) {
    order_error_saved_pickup(false, Test_TempPath("wc3-refused-mouse-pickup.bin"));
}
#endif
