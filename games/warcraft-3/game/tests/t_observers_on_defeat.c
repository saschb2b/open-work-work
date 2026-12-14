#ifdef BZ_TESTS
/*
 * t_observers_on_defeat.c - Observers on Defeat (issue #556), as 1.29.2 measured it (docs/games/warcraft-3/observers.md):
 * a player removed with PLAYER_GAME_RESULT_DEFEAT under Observers on Defeat or Full Observers watches from then on:
 * IsPlayerObserver, its slot LEFT, every player's sight; the bar shows its own gold and lumber while nothing is
 * selected and the owner's with a unit selected; it keeps its score screen row. A defeated player was no observer, so
 * Blizzard.j's Continue Observing left it with its own fogged view.
 */
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "../hud/hud_local.h"
#include "common/game_options.h"

void reset_entities(void);
void setup_test_world(void);
edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
bool run_test_jass(cstring_t src);

#define OOD_LOSER 1 // player number; the one defeated, beside player 0

/* Two humans play under the lobby's `options`, each with its own economy. */
static void ood_seat(uint32_t options) {
    static char names[2][16] = { "hosty", "guesty" };
    mapInfo_t *info;

    reset_entities();
    setup_test_world();
    UI_ResetHud();
    UI_LoadHudConsole();
    info = (mapInfo_t *)level.mapinfo;
    FOR_LOOP(i, OOD_LOSER + 1) {
        gameClient_t *client = game.clients + i;
        info->players[i] = (mapPlayer_t){ .used = true, .playerType = kPlayerTypeHuman, .lobbyResolved = true };
        g_edicts[i].client = client, client->mapplayer = &info->players[i];
        client->ps.number = i, client->connected = true, client->ps.name = names[i];
        memset(client->ps.stats, 0, sizeof(client->ps.stats));
        client->jass.removed = false;
    }
    game.clients[0].ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 750;
    game.clients[OOD_LOSER].ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 500;
    game.clients[OOD_LOSER].ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 150;
    level.setup.map_flags = options;
}

static void ood_end(void) {
    FOR_LOOP(i, OOD_LOSER + 1) {
        gameClient_t *client = game.clients + i;
        memset(client->ps.stats, 0, sizeof(client->ps.stats));
        client->jass.removed = false, client->ps.name = NULL, client->mapplayer = NULL;
        ((mapInfo_t *)level.mapinfo)->players[i] = (mapPlayer_t){ 0 };
    }
    level.setup.map_flags = 0;
}

/* Blizzard.j's MeleeDoDefeat removes the loser with RemovePlayer (RemovePlayerPreserveUnitsBJ). */
static void ood_defeat(void) {
    T_ASSERT(run_test_jass("function main takes nothing returns nothing\n"
                           "  call RemovePlayer(Player(1), ConvertPlayerGameResult(1))\n"
                           "endfunction\n"));
}

/* Each choice of the Observers popup: a defeat makes an observer where its flags carry MAP_OBSERVERS_ON_DEATH (Full
 * Observers and Observers on Defeat), and nowhere else; the winner plays on. */
TEST(wc3_observers_on_defeat, a_defeat_makes_an_observer_where_the_lobby_says_so) {
    FOR_LOOP(i, sizeof(wc3_option_observers) / sizeof(*wc3_option_observers)) {
        bool const watches = wc3_option_observers[i].flags & WC3_MAP_OBSERVERS_ON_DEATH;
        ood_seat(wc3_option_observers[i].flags);
        ood_defeat();
        T_EQ(G_PlayerIsObserver(OOD_LOSER), watches);
        T_ASSERT(!G_PlayerIsObserver(0));
        T_EQ(G_ObserverSharesVision(OOD_LOSER, 0), watches);
        ood_end();
    }
}

/* What a script asks of the defeated player under Observers on Defeat: an observer, PLAYER_STATE_OBSERVER 1 and its
 * slot LEFT, as 1.29.2's report said right after MeleeDoDefeat. A victory makes no observer. */
TEST(wc3_observers_on_defeat, jass_sees_the_defeated_player_observe) {
    ood_seat(WC3_MAP_OBSERVERS_ON_DEATH);
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  call RemovePlayer(Player(0), ConvertPlayerGameResult(0))\n"
        "  call RemovePlayer(Player(1), ConvertPlayerGameResult(1))\n"
        "  call BJassAssert(IsPlayerObserver(Player(1)), \"the defeated observes\")\n"
        "  call BJassAssert(GetPlayerState(Player(1), ConvertPlayerState(11)) == 1, \"observer state\")\n"
        "  call BJassAssert(GetPlayerSlotState(Player(1)) == PLAYER_SLOT_STATE_LEFT, \"the slot is left\")\n"
        "  call BJassAssert(not IsPlayerObserver(Player(0)), \"the winner does not\")\n"
        "endfunction\n"));
    T_ASSERT(!jass_rterror_pending(level.vm));
    ood_end();
}

/* The defeated observer's bar: its own gold and lumber with nothing selected, bound to its own stats with its upkeep
 * (1.29.2: 500, 150, 0, No Upkeep), and the owner's once a player's unit is selected; a lobby observer's reads
 * nobody's. Its row stays on the score screen, which lists no lobby observer. */
TEST(wc3_observers_on_defeat, the_defeated_observer_keeps_its_own_bar_and_score_row) {
    gameClient_t *loser = &game.clients[OOD_LOSER];
    edict_t *peasant;

    ood_seat(WC3_MAP_OBSERVERS_ON_DEATH);
    ood_defeat();
    T_ASSERT(G_PlayerIsObserver(OOD_LOSER));
    T_ASSERT(G_ResourceBarClient(loser) == loser);
    UI_WriteStart(LAYER_CONSOLE);
    UI_WriteConsoleBackdrop(loser, 0, 0);
    UI_WriteEnd(&g_edicts[OOD_LOSER]);
    T_EQ(hud.res.ResourceBarGoldText->Stat, (uint32_t)PLAYERSTATE_RESOURCE_GOLD);
    T_EQ(hud.res.ResourceBarLumberText->Stat, (uint32_t)PLAYERSTATE_RESOURCE_LUMBER);
    T_ASSERT(G_ScorePlayerEligible(loser));
    peasant = alloc_test_unit(MAKEFOURCC('h','p','e','a'), 96.0f, 96.0f);
    T_NOT_NULL(peasant);
    if (peasant) {
        peasant->s.player = 0, peasant->health.value = peasant->health.max_value = 100.0f;
        G_SelectEntity(loser, peasant);
        T_ASSERT(G_ResourceBarClient(loser) == &game.clients[0]);
        G_DeselectEntity(loser, peasant);
    }
    /* A lobby observer still reads nobody's economy and has no score row. */
    loser->jass.removed = false, loser->ps.stats[PLAYERSTATE_GAME_RESULT] = 0;
    T_ASSERT(G_ResourceBarClient(loser) == NULL);
    T_ASSERT(!G_ScorePlayerEligible(loser));
    ood_end();
}
#endif
