#ifdef BZ_TESTS
/*
 * t_game_timer.c — the optional elapsed-game timer under the day/night clock (issue #564, as Reforged 2.0 added).
 *
 * Off by default, so the HUD stays 1.29.2's. The player's Options row (cl_game_timer, which the client tells the game
 * as "userinfo cl_game_timer <0|1>") or "/time" typed into chat turns it on: the console then carries one text frame
 * bound to UI_STAT_GAME_CLOCK_TEXT, and the player's UI_PLAYERSTAT_GAME_CLOCK holds the game's elapsed seconds, the
 * simulation frames run (level.framenum), so it follows game speed, stands still while paused and survives a save.
 */
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "../hud/hud_local.h"

void setup_test_world(void);
bool WriteGame(cstring_t filename);
bool ReadGame(cstring_t filename);
bool run_test_jass(cstring_t src);
bool opt_gameplay_load(EscMenuOptionsPanel_t *o);

static uint32_t gtm_clock_frames; /* frames bound to UI_STAT_GAME_CLOCK_TEXT in the last console write */

static void gtm_write(pfWriteType_t type, void const *value) {
    if (type == PF_UIFRAME && value && ((uiFrame_t const *)value)->stat == UI_STAT_GAME_CLOCK_TEXT) gtm_clock_frames++;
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

TEST(wc3_game_timer, off_by_default_the_console_shows_no_timer) {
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
/* Esc, Options, Gameplay: a Game Timer row (OFF, ON) sets the client's cl_game_timer in a game, as the main menu's does
 * (issue #560's rows); the client then tells the game, which writes the console with or without the timer. */
TEST(wc3_game_timer, the_ingame_gameplay_page_offers_the_row) {
    EscMenuOptionsPanel_t old_options = hud.options, *o = &hud.options;
    uint32_t const old_rows = hud.options_gameplay_rows;
    frameDef_t const *tree[128], *popup = NULL, *menu;
    uint32_t count;

    setup_test_world();
    T_ASSERT(opt_gameplay_load(o));
    UI_ConfigureGameMenuGameplay(o);
    count = UI_CollectFrameTree(o->GameplayPanel, tree, 128);
    FOR_LOOP(i, count) if (!strcmp(tree[i]->OnClick, UI_WINDOW_CVAR_POPUP_PREFIX "cl_game_timer 0 1")) popup = tree[i];
    T_NOT_NULL(popup);
    menu = popup ? UI_PopupMenuFrame(popup) : NULL;
    T_NOT_NULL(menu);
    if (menu) {
        T_EQ(menu->Menu.ItemCount, 2);
        T_STREQ(menu->Menu.Items[0].text, "OFF");
        T_STREQ(menu->Menu.Items[1].text, "ON");
    }
    UI_ClearTemplates();
    hud.options = old_options, hud.options_gameplay_rows = old_rows;
}
#endif
