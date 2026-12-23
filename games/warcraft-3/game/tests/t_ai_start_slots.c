#ifdef BZ_TESTS
#include "t_utils.h"

enum { MELEE_START_SLOT_COUNT = 5 };

/* Training refreshes the HUD, but this fixture has no running server or message buffer. */
static void ai_start_slots_write(pfWriteType_t type, void const *value) {
    (void)type;
    (void)value;
}

static void ai_start_slots_unicast(edict_t *ent) { (void)ent; }

static void ai_start_slots_setup(void) {
    reset_entities();
    setup_test_world();
    InitUnitData();
    mapInfo_t *map = (mapInfo_t *)level.mapinfo;
    FOR_LOOP(i, MELEE_START_SLOT_COUNT) {
        gameClient_t *client = game.clients + i;
        client->mapplayer = &map->players[i];
        client->jass.controller = i == 1 || i == 4 ? 1 : 0;
        client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 10000;
        client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 10000;
        client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = 200;
    }
    map->players[0].playerType = kPlayerTypeHuman;
    map->players[1].playerType = kPlayerTypeComputer;
}

TEST(wc3_ai_start_slots, only_the_playing_computer_enters_melee_ai_in_the_measured_slots) {
    static UnitProfile_t const profile = { .trains = "hfoo" };
    edict_t *barracks[MELEE_START_SLOT_COUNT];
    __typeof__(gi.Write) const write = gi.Write;
    __typeof__(gi.unicast) const unicast = gi.unicast;
    ai_start_slots_setup();
    FOR_LOOP(i, MELEE_START_SLOT_COUNT) {
        barracks[i] = alloc_test_unit(MAKEFOURCC('h','b','a','r'), i * 256.0f, 0.0f);
        barracks[i]->s.player = i;
        barracks[i]->svflags |= SVF_MONSTER;
        barracks[i]->data.UnitProfile = &profile;
        barracks[i]->health.value = barracks[i]->health.max_value = 1000;
    }
    gi.Write = ai_start_slots_write;
    gi.unicast = ai_start_slots_unicast;
    T_ASSERT(run_test_jass(
        "function CheckSlot takes integer i, integer controller, integer slot returns nothing\n"
        "  call BJassAssert(GetHandleId(GetPlayerController(Player(i))) == controller, \"controller matches fixture\")\n"
        "  call BJassAssert(GetHandleId(GetPlayerSlotState(Player(i))) == slot, \"seat matches fixture\")\n"
        "  call SetPlayerName(Player(i), \"before\")\n"
        "  call StartMeleeAI(Player(i), \"test_melee_start_slots.ai\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  call CheckSlot(0, 0, 1)\n"
        "  call CheckSlot(1, 1, 1)\n"
        "  call CheckSlot(2, 0, 0)\n"
        "  call CheckSlot(3, 0, 0)\n"
        "  call CheckSlot(4, 1, 0)\n"
        "endfunction\n"));
    FOR_LOOP(i, MELEE_START_SLOT_COUNT) {
        T_STREQ(game.clients[i].jass.name, i == 1 ? "AI-main-entered" : "before");
        T_EQ(G_ProductionQueueCount(barracks[i]), i == 1 ? 1u : 0u);
        T_ASSERT((level.bots[i].vm != NULL) == (i == 1));
    }
    G_BotRunFrame();
    T_NULL(level.bots[0].vm);
    T_NULL(level.bots[2].vm);
    T_NULL(level.bots[3].vm);
    T_NULL(level.bots[4].vm);
    gi.Write = write;
    gi.unicast = unicast;
}

TEST(wc3_ai_start_slots, campaign_native_and_direct_melee_entry_keep_running) {
    ai_start_slots_setup();
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  call StartCampaignAI(Player(0), \"test_melee_start_slots.ai\")\n"
        "endfunction\n"));
    T_STREQ(game.clients[0].jass.name, "AI-main-entered");
    T_ASSERT(G_BotStart(&game.clients[2].ps, "test_melee_start_slots.ai", BOT_MELEE));
    G_BotRunNow(&game.clients[2].ps);
    T_STREQ(game.clients[2].jass.name, "AI-main-entered");
}

TEST(wc3_ai_start_slots, left_slots_and_other_controllers_keep_their_existing_melee_entry) {
    ai_start_slots_setup();
    game.clients[2].jass.left = true;
    game.clients[3].jass.controller = 3; /* MAP_CONTROL_NEUTRAL */
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  call StartMeleeAI(Player(2), \"test_melee_start_slots.ai\")\n"
        "  call StartMeleeAI(Player(3), \"test_melee_start_slots.ai\")\n"
        "endfunction\n"));
    T_STREQ(game.clients[2].jass.name, "AI-main-entered");
    T_STREQ(game.clients[3].jass.name, "AI-main-entered");
}
#endif
