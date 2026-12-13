#ifdef BZ_TESTS
/* Monolith before and after SetPlayerTeam in main, with both editor versions (#1151, #1154). */
#include "test.h"
#include "../g_local.h"

void reset_entities(void);
void setup_test_world(void);
bool run_test_jass(cstring_t src);

static void team_probe(bool wide) {
    reset_entities();
    setup_test_world();
    mapInfo_t *info = (mapInfo_t *)level.mapinfo;
    info->editorVersion = wide ? MAP_WIDE_EDITOR : 0;
    info->flags = use_custom_forces;
    FOR_LOOP(i, MAX_PLAYERS) {
        mapPlayer_t *slot = &info->players[i];
        *slot = (mapPlayer_t){ .used = i < 5 };
        if (i == 0) slot->playerType = kPlayerTypeHuman;
        if (i == 1) slot->playerType = kPlayerTypeNeutral;
        if (i == 4) slot->playerType = kPlayerTypeComputer;
        G_InitMapPlayer(g_edicts + i, info, i);
        game.clients[i].ps.team = i == 4 || i == 3;
    }
    game.clients[1].jass.controller = 3;
    game.clients[2].jass.controller = 0;
    game.clients[3].jass.controller = 1;
    G_GameOptionsAfterConfig();
}

TEST(wc3_player_teams, empty_slots_start_unassigned_but_can_change_team) {
    FOR_LOOP(wide, 2) {
        team_probe(wide);
        T_ASSERT(run_test_jass(
            "function main takes nothing returns nothing\n"
            "  call BJassAssert(GetPlayerTeam(Player(0)) == 0, \"human\")\n"
            "  call BJassAssert(GetPlayerTeam(Player(4)) == 1, \"computer\")\n"
            "  call BJassAssert(GetPlayerTeam(Player(1)) == -1, \"neutral map slot\")\n"
            "  call BJassAssert(GetPlayerTeam(Player(2)) == -1, \"empty user\")\n"
            "  call BJassAssert(GetPlayerTeam(Player(3)) == -1, \"empty computer\")\n"
            "  call BJassAssert(GetPlayerTeam(Player(11)) == -1, \"unused slot\")\n"
            "  call BJassAssert(GetPlayerTeam(Player(23)) == -1, \"last ordinary slot\")\n"
            "  if PLAYER_NEUTRAL_PASSIVE == 27 then\n"
            "    call BJassAssert(GetPlayerTeam(Player(12)) == -1, \"wide slot\")\n"
            "    call SetPlayerTeam(Player(12), 3)\n"
            "    call BJassAssert(GetPlayerTeam(Player(12)) == 3, \"wide slot reassigned\")\n"
            "  endif\n"
            "  call SetPlayerTeam(Player(2), 3)\n"
            "  call BJassAssert(GetPlayerTeam(Player(2)) == 3, \"reassigned empty slot\")\n"
            "  call SetPlayerTeam(Player(4), 3)\n"
            "  call BJassAssert(GetPlayerTeam(Player(4)) == 3, \"reassigned computer\")\n"
            "endfunction\n"));
    }
}

TEST(wc3_player_teams, built_in_neutrals_ignore_team_changes_in_both_layouts) {
    FOR_LOOP(wide, 2) {
        team_probe(wide);
        T_ASSERT(run_test_jass(
            "function main takes nothing returns nothing\n"
            "  local integer i = PLAYER_NEUTRAL_PASSIVE - 3\n"
            "  loop\n"
            "    exitwhen i > PLAYER_NEUTRAL_PASSIVE\n"
            "    call SetPlayerTeam(Player(i), 3)\n"
            "    call BJassAssert(GetPlayerTeam(Player(i)) == 0, \"built-in neutral\")\n"
            "    set i = i + 1\n"
            "  endloop\n"
            "endfunction\n"));
    }
}
#endif
