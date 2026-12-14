#ifdef BZ_TESTS
/*
 * t_arrow_key_events.c — the arrow keys fire EVENT_PLAYER_ARROW_* (common.j 261 to 268) for the player who pressed
 * them, as 1.29.2 does (issue #865, tools/parity/probes/arrow-keys.j): a press fires the key's DOWN event and a
 * release its UP. The client forwards its camera keys as `camera key <west|east|south|north> <1|0>`. Nothing fired
 * them before, so maps steered by the arrow keys (Troll And Elves' map choice, racing and snake maps) did nothing.
 */
#include "../g_local.h"
#include "t_utils.h"
#include "shared/test.h"

bool run_test_jass(cstring_t src);
void reset_entities(void);
void setup_test_world(void);

/* Each event appends its digit to player 0's gold: LEFT 1/2, RIGHT 3/4, DOWN 5/6, UP 7/8 (down/up). */
static const char ake_jass[] =
    "function Add takes integer d returns nothing\n"
    "  call BJassAssert(GetTriggerPlayer() == Player(0), \"the trigger player is the one who pressed\")\n"
    "  call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD) * 10 + d)\n"
    "endfunction\n"
    "function E1 takes nothing returns nothing\n  call Add(1)\nendfunction\n"
    "function E2 takes nothing returns nothing\n  call Add(2)\nendfunction\n"
    "function E3 takes nothing returns nothing\n  call Add(3)\nendfunction\n"
    "function E4 takes nothing returns nothing\n  call Add(4)\nendfunction\n"
    "function E5 takes nothing returns nothing\n  call Add(5)\nendfunction\n"
    "function E6 takes nothing returns nothing\n  call Add(6)\nendfunction\n"
    "function E7 takes nothing returns nothing\n  call Add(7)\nendfunction\n"
    "function E8 takes nothing returns nothing\n  call Add(8)\nendfunction\n"
    "function On takes integer e, code c returns nothing\n"
    "  local trigger t = CreateTrigger()\n"
    "  call TriggerRegisterPlayerEvent(t, Player(0), ConvertPlayerEvent(e))\n"
    "  call TriggerAddAction(t, c)\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    "  call On(261, function E1)\n  call On(262, function E2)\n  call On(263, function E3)\n"
    "  call On(264, function E4)\n  call On(265, function E5)\n  call On(266, function E6)\n"
    "  call On(267, function E7)\n  call On(268, function E8)\n"
    "endfunction\n";

static void ake_key(int32_t player, cstring_t dir, cstring_t down) {
    G_ClientCommand(G_GetPlayerEntityByNumber(player), 4, (cstring_t[]){ "camera", "key", dir, down });
    G_RunEvents();
    jass_runevents(level.vm);
}

TEST(wc3_arrow_key_events, each_press_and_release_fires_its_event) {
    gameClient_t *human = &game.clients[0];
    int32_t gold = human->ps.stats[PLAYERSTATE_RESOURCE_GOLD];
    reset_entities();
    setup_test_world();
    human->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 0;
    T_ASSERT(run_test_jass(ake_jass));
    jass_runevents(level.vm);
    ake_key(0, "west", "1"), ake_key(0, "west", "0"), ake_key(0, "east", "1"), ake_key(0, "east", "0");
    T_EQ(human->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 1234);
    human->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 0;
    ake_key(0, "south", "1"), ake_key(0, "north", "1"), ake_key(0, "north", "0"), ake_key(0, "south", "0");
    T_EQ(human->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 5786);
    T_ASSERT(!jass_rterror_pending(level.vm));
    human->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = gold;
}

/* A trigger registered for Player(0) hears Player(0)'s keys only, and a word that names no key fires nothing. */
TEST(wc3_arrow_key_events, another_player_s_keys_do_not_fire_them) {
    gameClient_t *human = &game.clients[0];
    int32_t gold = human->ps.stats[PLAYERSTATE_RESOURCE_GOLD];
    reset_entities();
    setup_test_world();
    human->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 0;
    T_ASSERT(run_test_jass(ake_jass));
    jass_runevents(level.vm);
    T_NOT_NULL(G_GetPlayerEntityByNumber(1));
    ake_key(1, "west", "1"), ake_key(1, "west", "0"), ake_key(0, "left", "1"), ake_key(0, "west", "2");
    T_EQ(human->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 0);
    human->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = gold;
}
#endif
