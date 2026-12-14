#ifdef BZ_TESTS
/*
 * t_handle_id_enum.c — GetHandleId of a converted enum is its integer, as 1.29.2 answers it (issue #836):
 * GetHandleId(GetGameSpeed()) is 2 at Fast and 0 at Slow, GetHandleId(GetGameDifficulty()) 1 at Normal. Maps store
 * enums in hashtables by it. It returned a handle number (-1802477094 for both in one run).
 */
#include "../g_local.h"
#include "t_utils.h"
#include "shared/test.h"

bool run_test_jass(cstring_t src);
void reset_entities(void);
void setup_test_world(void);

static const char hie_jass[] =
    "function check takes integer got, integer want, string what returns nothing\n"
    "  call BJassAssert(got == want, what)\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    "  call check(GetHandleId(GetGameSpeed()), 2, \"the game speed, Fast\")\n"
    "  call check(GetHandleId(GetGameDifficulty()), 1, \"the game difficulty, Normal\")\n"
    "  call check(GetHandleId(MAP_SPEED_SLOWEST), 0, \"a gamespeed constant\")\n"
    "  call check(GetHandleId(ConvertGameSpeed(4)), 4, \"ConvertGameSpeed\")\n"
    "  call check(GetHandleId(ConvertGameDifficulty(3)), 3, \"ConvertGameDifficulty\")\n"
    "  call check(GetHandleId(ConvertPlayerColor(11)), 11, \"ConvertPlayerColor\")\n"
    "  call check(GetHandleId(GetPlayerColor(Player(5))), 9, \"GetPlayerColor\")\n"
    "  call check(GetHandleId(ConvertRace(4)), 4, \"ConvertRace\")\n"
    "  call check(GetHandleId(ConvertAllianceType(7)), 7, \"ConvertAllianceType\")\n"
    "  call check(GetHandleId(ConvertPlayerState(25)), 25, \"ConvertPlayerState\")\n"
    "  call check(GetHandleId(ConvertPlayerUnitEvent(274)), 274, \"ConvertPlayerUnitEvent\")\n"
    "  call check(GetHandleId(EVENT_GAME_VICTORY), 0, \"zero gameevent\")\n"
    "  call check(GetHandleId(EVENT_GAME_TIMER_EXPIRED), 4, \"timer expired gameevent\")\n"
    "  call check(GetHandleId(ConvertAttackType(6)), 6, \"ConvertAttackType\")\n"
    "  call check(GetHandleId(ConvertDamageType(26)), 26, \"ConvertDamageType\")\n"
    "  call check(GetHandleId(ConvertWeaponType(23)), 23, \"ConvertWeaponType\")\n"
    "  call check(GetHandleId(ConvertPathingType(7)), 7, \"ConvertPathingType\")\n"
    "  call check(GetHandleId(ConvertFogState(4)), 4, \"ConvertFogState\")\n"
    "  call check(GetHandleId(ConvertUnitType(26)), 26, \"ConvertUnitType\")\n"
    "  call check(GetHandleId(ConvertAIDifficulty(2)), 2, \"ConvertAIDifficulty\")\n"
    "  call check(GetHandleId(ConvertPlayerScore(24)), 24, \"ConvertPlayerScore\")\n"
    "endfunction\n";

TEST(wc3_handle_id_enum, a_converted_enum_s_id_is_its_integer) {
    uint32_t speed = level.setup.speed, diff = level.setup.difficulty, color;
    player_t *five;
    reset_entities();
    setup_test_world();
    five = G_GetPlayerByNumber(5), color = five->color;
    level.setup.speed = 2, level.setup.difficulty = 1, five->color = 9;
    T_ASSERT(run_test_jass(hie_jass));
    level.setup.speed = speed, level.setup.difficulty = diff, five->color = color;
}

/* GetTriggerEventId's eventid answers the event's integer too: EVENT_PLAYER_CHAT is 16. */
TEST(wc3_handle_id_enum, a_trigger_s_event_id_is_its_integer) {
    gameClient_t *human = &game.clients[0];
    int32_t gold = human->ps.stats[PLAYERSTATE_RESOURCE_GOLD];
    bool conn = human->connected;
    reset_entities();
    setup_test_world();
    human->ps.number = 0, human->connected = true;
    T_ASSERT(run_test_jass(
        "function said takes nothing returns nothing\n"
        "  call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, GetHandleId(GetTriggerEventId()))\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local trigger t = CreateTrigger()\n"
        "  call TriggerRegisterPlayerChatEvent(t, Player(0), \"-id\", true)\n"
        "  call TriggerAddAction(t, function said)\n"
        "endfunction\n"));
    jass_runevents(level.vm);
    G_PlayerChat(G_GetPlayerEntityByNumber(0), "-id", false);
    jass_runevents(level.vm);
    T_ASSERT(!jass_rterror_pending(level.vm));
    T_EQ(human->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 16);
    human->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = gold, human->connected = conn;
}

/* Only the enum types answer their integer: a player is an agent and keeps its handle number, 0x100000 up as in
 * 1.29.2. */
TEST(wc3_handle_id_enum, an_agent_s_id_is_still_its_handle_number) {
    reset_entities();
    setup_test_world();
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  call BJassAssert(GetHandleId(Player(0)) >= 0x100000, \"a player's id is a handle number\")\n"
        "endfunction\n"));
}
#endif
