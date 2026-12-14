#ifdef BZ_TESTS
/*
 * t_lobby_observers.c — a lobby's observers in the game (issue #556), as 1.29.2 measured them
 * (docs/games/warcraft-3/observers.md): every player's sight together over a map that starts explored, never a
 * creep's, IsPlayerObserver and a slot that is not a playing one, no unit to order, and "Game over." at the end. The
 * lobby's side is test_menu_lobby_observers.c and test_server_lobby_picks.c; the whole path, a LAN game whose guest
 * watches, is `tools/lan_pair.py --guest native --observer`.
 */
#include "test.h"
#include "t_utils.h"
#include "../g_minimap_markers.h"
#include "../g_local.h"
#include "../hud/hud_local.h"
#include "common/game_options.h"

void reset_entities(void);
void setup_test_world(void);
bool run_test_jass(cstring_t src);
edict_t *alloc_test_unit(uint32_t class_id, float x, float y);

#define LOB_OBSERVER 2 // player number; the observer, beside players 0 and 1
#define LOB_SIGHT 128.0f // world units; each unit's sight, so the units' cells (448 apart) see only themselves

/* Players 0 and 1 play, LOB_OBSERVER watches: the stat G_InitMapPlayer gives a lobby observer. */
static void lob_seat(void) {
    reset_entities();
    setup_test_world();
    FOR_LOOP(i, LOB_OBSERVER + 1) {
        game.clients[i].ps.number = i, game.clients[i].connected = true;
        game.clients[i].ps.stats[PLAYERSTATE_OBSERVER] = i == LOB_OBSERVER;
    }
}

static void lob_end(void) { game.clients[LOB_OBSERVER].ps.stats[PLAYERSTATE_OBSERVER] = 0; }

static edict_t *lob_unit(uint32_t player, float x, float y) {
    edict_t *ent = alloc_test_unit(MAKEFOURCC('h','f','o','o'), x, y);
    T_NOT_NULL(ent);
    if (!ent) return NULL;
    ent->s.player = player;
    ent->runtime.sight_radius.day = ent->runtime.sight_radius.night = LOB_SIGHT;
    ent->health.value = ent->health.max_value = 100.0f;
    return ent;
}

static uint8_t lob_cell(uint8_t const *plane, float x, float y) {
    return plane[G_FowWorldToCellY(y) * level.fow.width + G_FowWorldToCellX(x)];
}

/* The observer sees what player 0 sees and what player 1 sees, each player only its own; a creep lends it nothing. */
TEST(wc3_lobby_observers, an_observer_sees_every_players_sight_and_no_creeps) {
    edict_t *own, *enemy, *creep;

    lob_seat();
    G_FowInit();
    FOR_LOOP(i, LOB_OBSERVER + 1) G_FowConnectPlayer(i);
    own = lob_unit(0, 96.0f, 96.0f);
    enemy = lob_unit(1, 544.0f, 96.0f);
    creep = lob_unit(PLAYER_NEUTRAL_AGGRESSIVE, 96.0f, 544.0f);
    G_FowUpdate();
    T_ASSERT(lob_cell(level.fow.players[LOB_OBSERVER].visible, 96.0f, 96.0f));
    T_ASSERT(lob_cell(level.fow.players[LOB_OBSERVER].visible, 544.0f, 96.0f));
    T_ASSERT(!lob_cell(level.fow.players[LOB_OBSERVER].visible, 96.0f, 544.0f));
    T_ASSERT(!lob_cell(level.fow.players[0].visible, 544.0f, 96.0f));
    T_ASSERT(G_SnapshotCanSeeEntity(LOB_OBSERVER, own) && G_SnapshotCanSeeEntity(LOB_OBSERVER, enemy));
    T_ASSERT(!G_SnapshotCanSeeEntity(0, enemy));
    T_ASSERT(!G_SnapshotCanSeeEntity(LOB_OBSERVER, creep));
    /* A player who watches is nobody's ally: no player sees through the observer, which owns nothing anyway. */
    T_ASSERT(G_FowPlayersShareVision(LOB_OBSERVER, 1) && !G_FowPlayersShareVision(1, LOB_OBSERVER));
    T_ASSERT(!G_FowPlayersShareVision(LOB_OBSERVER, PLAYER_NEUTRAL_AGGRESSIVE));
    G_FowShutdown();
    lob_end();
}

/* After config() the observer's map is explored (fogged, no black mask) whatever the lobby's Visibility; a player's
 * keeps Default's mask. */
TEST(wc3_lobby_observers, an_observers_map_starts_explored) {
    static char config_marker[] = "function config takes nothing returns nothing\n";
    mapInfo_t *info;

    lob_seat();
    memset(&level.setup, 0, sizeof(level.setup));
    level.scriptsConfigured = false;
    G_FowInit();
    info = (mapInfo_t *)level.mapinfo;
    info->lobbyOptions = WC3_GAME_OPTIONS_DEFAULT | WC3_MAP_OBSERVERS | WC3_MAP_OBSERVERS_ON_DEATH;
    G_GameOptionsInitMap(info);
    T_ASSERT(run_test_jass("function config takes nothing returns nothing\nendfunction\n"
                           "function main takes nothing returns nothing\nendfunction\n"));
    info->mapscript = config_marker;
    G_RunMapConfig();
    info->mapscript = NULL;
    T_ASSERT(level.scriptsConfigured);
    T_ASSERT(lob_cell(level.fow.players[LOB_OBSERVER].explored, 544.0f, 544.0f));
    T_ASSERT(!lob_cell(level.fow.players[LOB_OBSERVER].visible, 544.0f, 544.0f));
    T_ASSERT(!lob_cell(level.fow.players[0].explored, 544.0f, 544.0f));
    G_FowShutdown();
    lob_end();
}

/* JASS knows the observer (Blizzard.j's melee end gives it Game over through IsPlayerObserver), its slot is not a
 * playing one (MeleeStartingUnits gives it nothing), and it controls no player's unit. */
TEST(wc3_lobby_observers, an_observer_is_known_to_jass_and_orders_nothing) {
    mapInfo_t *info;
    edict_t *footman;

    lob_seat();
    info = (mapInfo_t *)level.mapinfo;
    info->players[0] = (mapPlayer_t){ .used = true, .playerType = kPlayerTypeHuman, .lobbyResolved = true };
    info->players[LOB_OBSERVER] = (mapPlayer_t){ .playerType = kPlayerTypeNone, .lobbyResolved = true,
                                                 .lobbyObserver = true };
    game.clients[0].mapplayer = &info->players[0];
    game.clients[LOB_OBSERVER].mapplayer = &info->players[LOB_OBSERVER];
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  call BJassAssert(IsPlayerObserver(Player(2)), \"observer\")\n"
        "  call BJassAssert(not IsPlayerObserver(Player(0)), \"player\")\n"
        "  call BJassAssert(GetPlayerState(Player(2), ConvertPlayerState(11)) == 1, \"observer state\")\n"
        "  call BJassAssert(GetPlayerSlotState(Player(2)) == PLAYER_SLOT_STATE_EMPTY, \"observer slot\")\n"
        "  call BJassAssert(GetPlayerSlotState(Player(0)) == PLAYER_SLOT_STATE_PLAYING, \"player slot\")\n"
        "endfunction\n"));
    T_ASSERT(!jass_rterror_pending(level.vm));
    footman = lob_unit(0, 96.0f, 96.0f);
    T_ASSERT(G_UnitCanControl(&game.clients[0], footman));
    T_ASSERT(!G_UnitCanControl(&game.clients[LOB_OBSERVER], footman));
    game.clients[0].mapplayer = game.clients[LOB_OBSERVER].mapplayer = NULL;
    info->players[0] = info->players[LOB_OBSERVER] = (mapPlayer_t){ 0 };
    lob_end();
}

/* A melee game's end removes each observer with the neutral result (MeleeRemoveObservers): 1.29.2 shows it "Game
 * over." over one OK button, and its score screen lists only the players. */
TEST(wc3_lobby_observers, the_end_shows_an_observer_game_over_and_no_score_row) {
    GameResultDialog_t *res = &hud.result;
    edict_t *watcher = &g_edicts[LOB_OBSERVER];

    lob_seat();
    UI_ResetHud();
    watcher->client = &game.clients[LOB_OBSERVER];
    res->GameResultDialog = UI_Spawn(FT_FRAME, NULL);
    res->GameResultText = UI_Spawn(FT_TEXT, res->GameResultDialog);
    FOR_LOOP(i, 3) {
        frameDef_t **button = (frameDef_t **[]){ &res->GameResultContinueButton, &res->GameResultRestartButton,
                                                 &res->GameResultQuitButton }[i];
        frameDef_t **text = (frameDef_t **[]){ &res->GameResultContinueButtonText, &res->GameResultRestartButtonText,
                                               &res->GameResultQuitButtonText }[i];
        *button = UI_Spawn(FT_GLUETEXTBUTTON, res->GameResultDialog), *text = UI_Spawn(FT_TEXT, *button);
    }
    T_ASSERT(G_ScorePlayerEligible(&game.clients[0]) && !G_ScorePlayerEligible(&game.clients[LOB_OBSERVER]));
    T_ASSERT(run_test_jass("function main takes nothing returns nothing\n"
                           "  call RemovePlayer(Player(2), PLAYER_GAME_RESULT_NEUTRAL)\n"
                           "endfunction\n"));
    T_EQ(game.clients[LOB_OBSERVER].jass.pending_game_result, 4);
    UI_FlushPendingGameResults();
    T_STREQ(res->GameResultText->Text, "Game over.");
    T_STREQ(res->GameResultQuitButtonText->Text, "OK");
    T_ASSERT(!res->GameResultQuitButton->hidden);
    T_ASSERT(res->GameResultContinueButton->hidden && res->GameResultRestartButton->hidden);
    watcher->client = NULL;
    UI_ResetHud();
    lob_end();
}
#endif
