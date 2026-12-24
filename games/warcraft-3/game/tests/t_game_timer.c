#ifdef BZ_TESTS
/*
 * t_game_timer.c — the optional elapsed-game timer under the day/night clock (issue #564, as Reforged 2.0 added).
 *
 * On until the player turns it off, with the Options row (cl_game_timer, which the client tells the game as "userinfo
 * cl_game_timer <0|1>") or "/time" typed into chat. While it is on the console carries one text frame bound to
 * UI_STAT_GAME_CLOCK_TEXT, and the player's UI_PLAYERSTAT_GAME_CLOCK holds the game's elapsed seconds, the simulation
 * frames run (level.framenum), so it follows game speed, stands still while paused and survives a save.
 */
#include "test.h"
#include "t_utils.h"
#include "t_options_dialog.h"

void setup_test_world(void);
bool WriteGame(cstring_t filename);
bool ReadGame(cstring_t filename);
bool run_test_jass(cstring_t src);

static uint32_t gtm_clock_frames; /* frames bound to UI_STAT_GAME_CLOCK_TEXT in the last console write */
static uint32_t gtm_consoles; /* the consoles the server sent of itself: each has the minimap's frame */
static uint32_t gtm_notices; /* the upkeep notices in them: the only text as wide as the screen */
static float gtm_clock_top, gtm_notice_bottom; /* where the last of each began and ended, FDF units down from the top */

static void gtm_write(pfWriteType_t type, void const *value) {
    uiFrame_t const *frame = type == PF_UIFRAME ? value : NULL;
    if (!frame) return;
    float const top = -frame->points.y[FPP_MIN].offset / UI_FRAMEPOINT_SCALE;
    if (frame->stat == UI_STAT_GAME_CLOCK_TEXT) gtm_clock_frames++, gtm_clock_top = top;
    if (frame->flags.type == FT_STRING && frame->size.width == UI_BASE_WIDTH) gtm_notices++, gtm_notice_bottom = top + frame->size.height;
    gtm_consoles += frame->flags.type == FT_MINIMAP;
}
static void gtm_unicast(edict_t *ent) { (void)ent; }

/* The console as G_RefreshResourceBar writes it for player 0; returns the timer frames it carried. */
static uint32_t gtm_console(edict_t *ent) {
    __typeof__(gi.Write) write = gi.Write;
    __typeof__(gi.unicast) unicast = gi.unicast;
    gi.Write = gtm_write, gi.unicast = gtm_unicast, gtm_clock_frames = 0;
    UI_LoadHudConsole();
    UI_WriteStart(LAYER_CONSOLE);
    UI_WriteConsoleBackdrop(ent->client, 0, 0);
    UI_WriteEnd(ent);
    gi.Write = write, gi.unicast = unicast;
    return gtm_clock_frames;
}

static edict_t *gtm_setup(void) {
    edict_t *ent;
    setup_test_world();
    UI_ResetHud();
    ent = G_GetPlayerEntityByNumber(0);
    ent->client->connected = true;
    level.started = level.scriptsStarted = true;
    T_ASSERT(run_test_jass("function main takes nothing returns nothing\nendfunction\n")); /* G_RunFrame runs the VM */
    G_ClientCommand(ent, 3, (cstring_t[]){ "userinfo", "cl_game_timer", "0" });
    return ent;
}

TEST(wc3_game_timer, turned_off_the_console_shows_no_timer) {
    edict_t *ent = gtm_setup();
    T_EQ(gtm_console(ent), 0u);
    level.framenum = 100;
    G_RunFrame();
    T_EQ(ent->client->ps.stats[UI_PLAYERSTAT_GAME_CLOCK], 0u);
}

/* The Options row on: one timer frame under the clock, and the elapsed seconds of the frames the game ran. */
TEST(wc3_game_timer, the_option_shows_the_elapsed_game_time) {
    edict_t *ent = gtm_setup();
    G_ClientCommand(ent, 3, (cstring_t[]){ "userinfo", "cl_game_timer", "1" });
    T_EQ(gtm_console(ent), 1u);
    level.framenum = 3725 * 1000 / FRAMETIME - 1; /* the next frame ends 1:02:05 into the game */
    G_RunFrame();
    T_EQ(ent->client->ps.stats[UI_PLAYERSTAT_GAME_CLOCK], 3725u);
    G_ClientCommand(ent, 3, (cstring_t[]){ "userinfo", "cl_game_timer", "0" });
    T_EQ(gtm_console(ent), 0u);
}

/* No timer under an open window: the Game Menu's art is see-through, and the time stood behind the title of every Options
 * page. The window alone sends the console again, since it stops a single player's ticks (UI_HudBlockedChanged). */
TEST(wc3_game_timer, an_open_window_hides_the_timer) {
    edict_t *ent = gtm_setup();
    __typeof__(gi.Write) const write = gi.Write;
    __typeof__(gi.unicast) const unicast = gi.unicast;
    G_ClientCommand(ent, 3, (cstring_t[]){ "userinfo", "cl_game_timer", "1" });
    T_EQ(gtm_console(ent), 1u);
    FOR_LOOP(shut, 2) {
        gi.Write = gtm_write, gi.unicast = gtm_unicast, gtm_clock_frames = gtm_consoles = 0;
        G_ClientCommand(ent, 2, (cstring_t[]){ "pause", shut ? "0" : "1" }); /* the client's signal for a modal window */
        gi.Write = write, gi.unicast = unicast;
        T_EQ(gtm_consoles, 1u);
        T_EQ(gtm_clock_frames, shut ? 1u : 0u);
    }
    G_ClientCommand(ent, 3, (cstring_t[]){ "userinfo", "cl_game_timer", "0" });
}

/* 1.29.2 names a new upkeep tier for 13 seconds right under the clock, where the timer hangs, and the time stood in the
 * middle of its letters. The timer goes below it in both consoles and is back in its place once it has faded. The game
 * sends each of these consoles by itself. */
TEST(wc3_game_timer, the_timer_makes_room_for_a_new_upkeep_tier) {
    static struct { uint32_t after, notices; } const moments[] = { { 0, 1 }, { 11500, 1 }, { 13000, 0 } }; /* new, fading, gone */
    edict_t *ent = gtm_setup();
    __typeof__(gi.Write) const write = gi.Write;
    __typeof__(gi.unicast) const unicast = gi.unicast;
    G_ClientCommand(ent, 3, (cstring_t[]){ "userinfo", "cl_game_timer", "1" });
    T_EQ(gtm_console(ent), 1u);
    T_FEQ(gtm_clock_top, TIME_OF_DAY_HOVER_Y + TIME_OF_DAY_HOVER_H, 0.0001f);
    FOR_LOOP(modern, 2) {
        UI_SetClientModernHud(ent->client, modern != 0);
        level.time = modern ? 60000 : 1000;
        T_ASSERT(run_test_jass(modern ? "function main takes nothing returns nothing\n"
                                        "  call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_FOOD_USED, 81)\nendfunction\n"
                                      : "function main takes nothing returns nothing\n"
                                        "  call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_FOOD_USED, 51)\nendfunction\n"));
        FOR_LOOP(i, sizeof(moments) / sizeof(*moments)) {
            level.time += moments[i].after - (i ? moments[i - 1].after : 0);
            gi.Write = gtm_write, gi.unicast = gtm_unicast, gtm_clock_frames = gtm_consoles = gtm_notices = 0;
            G_UpdateClientResourceBars();
            gi.Write = write, gi.unicast = unicast;
            T_EQ(gtm_consoles, 1u);
            T_EQ(gtm_clock_frames, 1u);
            T_EQ(gtm_notices, moments[i].notices);
            if (moments[i].notices) {
                T_ASSERT(gtm_notice_bottom >= 0.0708f); /* where its letters end in 1.29.2 */
                T_ASSERT(gtm_clock_top >= gtm_notice_bottom - 0.0001f);
            } else {
                T_FEQ(gtm_clock_top, TIME_OF_DAY_HOVER_Y + TIME_OF_DAY_HOVER_H, 0.0001f);
            }
        }
    }
    UI_SetClientModernHud(ent->client, false);
    G_ClientCommand(ent, 3, (cstring_t[]){ "userinfo", "cl_game_timer", "0" });
}

/* "/time" (any case) toggles it for the player who typed it, and the line is no chat: it drives no chat trigger
 * (g_chat_text is the last line that did). Other text with it is chat. */
TEST(wc3_game_timer, slash_time_toggles_the_timer) {
    edict_t *ent = gtm_setup();
    g_chat_text[0] = '\0';
    G_PlayerChat(ent, "/time", true);
    T_EQ(gtm_console(ent), 1u);
    G_PlayerChat(ent, "/TIME", true);
    T_EQ(gtm_console(ent), 0u);
    T_STREQ(g_chat_text, "");
    G_PlayerChat(ent, "/time please", true);
    T_STREQ(g_chat_text, "/time please");
    T_EQ(gtm_console(ent), 0u);
}

/* A loaded game shows the time it was saved at: the clock is the saved frame count, not the process's. */
TEST(wc3_game_timer, the_time_survives_a_save) {
    cstring_t path = Test_TempPath("wc3-game-timer.sav");
    edict_t *ent = gtm_setup();
    G_ClientCommand(ent, 3, (cstring_t[]){ "userinfo", "cl_game_timer", "1" });
    level.framenum = 600 * 1000 / FRAMETIME - 1;
    G_RunFrame();
    T_EQ(ent->client->ps.stats[UI_PLAYERSTAT_GAME_CLOCK], 600u);
    T_ASSERT(WriteGame(path));
    level.framenum = 0;
    T_ASSERT(ReadGame(path));
    ent = G_GetPlayerEntityByNumber(0);
    ent->client->connected = true;
    G_RunFrame();
    T_EQ(ent->client->ps.stats[UI_PLAYERSTAT_GAME_CLOCK], 600u); /* 600.1 s: whole seconds */
    remove(path);
    G_ClientCommand(ent, 3, (cstring_t[]){ "userinfo", "cl_game_timer", "0" });
}
/* Esc, Options, Interface: a checkbox sets the client's cl_game_timer in a game, as the main menu's does (issue #560's
 * settings, on their own page since #1214); the client then tells the game, which writes the console with or without
 * the timer. */
TEST(wc3_game_timer, the_ingame_interface_page_offers_the_option) {
    optDialog_t d;
    T_ASSERT(opt_dialog_begin(&d));
    opt_dialog_command(&d, "wc3_menu_options_interface");
    frameDef_t const *page = UI_GameMenuOptionsPanel(&hud.options, MENU_OPTIONS_INTERFACE);
    frameDef_t const *box = opt_action(page, UI_WINDOW_CVAR_CHECKBOX_PREFIX "cl_game_timer"), *words = opt_beside(page, box);
    T_ASSERT(box && words && !box->disabled);
    if (words) T_STREQ(words->Text, "Elapsed game time");
    opt_dialog_end(&d);
}
#endif
