/*
 * hud_game_timer.c — the optional elapsed-game timer under the day/night clock (issue #564). 1.29.2 has none;
 * Reforged 2.0 added one, toggled in Options or with "/time" (docs/games/warcraft-3/time-of-day.md#game-timer).
 *
 * Each player's own choice, on until they turn it off: the Options row's cl_game_timer, which the client tells the
 * game as "userinfo cl_game_timer <0|1>" before begin and at each change (CVAR_USERINFO), or "/time" typed into chat,
 * which flips it for this game. The console of each machine that has it on carries one text frame, and
 * the player's UI_PLAYERSTAT_GAME_CLOCK holds the elapsed seconds, so the layout is written once and the snapshots
 * move the value. The seconds are the simulation frames run (level.framenum, which the save keeps): they follow the
 * game speed, stand still while the game is paused and come back with a loaded game.
 */
#include "hud_local.h"
#include "hud_window_state.h"
#include "mine_workers.h"
#include "upkeep_notice.h"
#include "player/ally_plans.h"
#include "player/autocast_pref.h"
#include "player/chat_squelch.h"
#include "player/quick_cast.h"
#include "player/selection_prefs.h"

#define GAME_TIMER_CVAR "cl_game_timer" // the client's Options checkbox (common/options_controls.h) the timer follows
#define GAME_TIMER_HEIGHT 0.012f // FDF units; one line of the resource bar's font, right under the clock's listener

static uint32_t game_timer_machines; /* the machines (G_ClientViewBit) that show the timer. A preference, never saved:
                                      * the client sends it again before each begin. By player, a co-op guest's choice
                                      * put the timer on the host's screen too or took it away (#3303) */

static bool UI_GameTimerOn(gameClient_t const *client) { return client && game_timer_machines & G_ClientViewBit(client); }

/* The console is written again on the next resource-bar refresh (G_RefreshResourceBar), with or without the timer. */
static void UI_SetGameTimer(edict_t *ent, bool on) {
    if (UI_GameTimerOn(ent->client) == on) return;
    game_timer_machines ^= G_ClientViewBit(ent->client);
    ent->client->resourcebar.gold = -1;
}

/* "userinfo <cvar> <value>": a preference of the player's own the client sends (CVAR_USERINFO). Each is kept by the
 * machine that sent it, as two machines may play one player (core/machine.h). */
void G_UserinfoCommand(edict_t *ent, uint32_t argc, cstring_t argv[]) {
    if (!ent || !ent->client || argc < 3) return;
    if (!strcmp(argv[1], GAME_TIMER_CVAR)) UI_SetGameTimer(ent, atoi(argv[2]) != 0);
    else if (!strcmp(argv[1], "cl_subtitles")) UI_HideSubtitles(ent->client, !atoi(argv[2])); /* hud_cinematic.c */
    else if (!strcmp(argv[1], "cl_reforged_hud")) UI_SetReforgedHud(ent, atoi(argv[2]) != 0); /* hud_write.c */
    else if (!strcmp(argv[1], "cl_mine_workers")) G_SetMineWorkers(ent, atoi(argv[2]) != 0); /* hud_mine_workers.c */
    else if (!strcmp(argv[1], "cl_quick_cast")) G_SetQuickCast(ent, atoi(argv[2]) != 0); /* player/g_quick_cast.c */
    else if (!strcmp(argv[1], "cl_selection_limit")) G_SetSelectionLimit(ent, atoi(argv[2])); /* player/selection_prefs.c */
    else if (!strcmp(argv[1], "cl_box_army")) G_SetBoxArmy(ent, atoi(argv[2]) != 0);
    else if (!strcmp(argv[1], "cl_autocast_on")) G_SetAutocastOn(ent, atoi(argv[2]) != 0); /* player/autocast_pref.c */
    else if (!strcmp(argv[1], "cl_chat_from")) G_SetChatFrom(ent, atoi(argv[2])); /* player/chat_squelch.c */
    else if (!G_SetPlanOption(ent, argv[1], atoi(argv[2]) != 0)) /* player/g_ally_plans.c */
        fprintf(stderr, "userinfo: player %u sent %s, which the game does not use\n", (unsigned)ent->client->ps.number, argv[1]);
}

/* "/time" flips the timer for the player who typed it, for this game; the line reaches no one. The Options row stays
 * what each game starts with. */
bool UI_ChatGameTimer(edict_t *ent, cstring_t text) {
    if (!ent || !ent->client || strcasecmp(text, "/time")) return false;
    UI_SetGameTimer(ent, !UI_GameTimerOn(ent->client));
    return true;
}

/* Each frame: the elapsed seconds for every player with a machine that shows the timer, 0 (no snapshot traffic) for the
 * rest. */
void UI_UpdateGameTimers(void) {
    uint32_t const seconds = (uint32_t)((uint64_t)level.framenum * FRAMETIME / 1000);
    FOR_LOOP(i, MIN((uint32_t)game.max_clients, (uint32_t)MAX_CLIENTS)) {
        bool const shown = game_timer_machines & G_ClientSelectionMask(&game.clients[i]);
        game.clients[i].ps.stats[UI_PLAYERSTAT_GAME_CLOCK] = shown ? seconds : 0;
    }
}

/* The h:mm:ss text, centred under the clock in the resource bar's font and shadow, where the player already looks for
 * the time (game-design interface: a non-diegetic overlay kept beside the information of the same kind). Not while a
 * window is open: the Game Menu's art is see-through, and the time stood in the middle of an Options page's title.
 * UI_HudBlockedChanged sends the console again as one opens or closes.
 * 1.29.2 names a new upkeep tier at this very place for 13 seconds, and the time stood in the middle of its letters. The
 * tier is retail's and stays, so the time starts below it until it has faded. Each step of the notice sends the console
 * again (UI_UpdateUpkeepNotice), so nothing more has to. */
void UI_WriteGameTimer(gameClient_t const *client, uint32_t parent) {
    frameDef_t const *font = hud.res.ResourceBarGoldText;
    uiFrame_t frame = { .flags.type = FT_TEXT, .color = COLOR32_WHITE, .stat = UI_STAT_GAME_CLOCK_TEXT };
    uiLabel_t label = { .textalignx = FONT_JUSTIFYCENTER, .textaligny = FONT_JUSTIFYTOP };

    if (!UI_GameTimerOn(client) || UI_HudBlocked(client) || !parent) return;
    if (!font) {
        fprintf(stderr, "WC3 HUD: no ResourceBarGoldText to take the game timer's font from\n");
        return;
    }
    label.font = UI_LiveFont(font->Font.Index);
    label.shadowx = (int16_t)(font->Font.ShadowOffset.x * UI_FRAMEPOINT_SCALE);
    label.shadowy = (int16_t)(font->Font.ShadowOffset.y * UI_FRAMEPOINT_SCALE);
    label.shadow = font->Font.ShadowColor;
    float const top = MAX(TIME_OF_DAY_HOVER_Y + TIME_OF_DAY_HOVER_H, UI_UpkeepNoticeBottom(client));
    UI_SetFrameRect(&frame, TIME_OF_DAY_HOVER_X, top, TIME_OF_DAY_HOVER_W, GAME_TIMER_HEIGHT);
    frame.points.x[FPP_MIN].relativeTo = frame.points.y[FPP_MIN].relativeTo = UI_PARENT;
    UI_WriteProxyFrameToParent(&frame, &label, sizeof(label), parent);
}
