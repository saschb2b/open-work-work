/* test_menu_rejoin.c — the disconnect notice's Rejoin button (issue #1237). A player whose connection to a running LAN
 * or Internet game was lost gets the notice with Rejoin when the client still holds a token for that game (client
 * "cl_rejoin_game"); Rejoin runs the client's "rejoin" and the box says so until the game loads or Cancel ends it. A
 * refusal's reason, or no token, keeps the plain OK box. */
#include <string.h>

#include "test.h"
#include "../menu/menu_local.h"
#include "../menu/menu_screen.h"

void test_glue_setup(void);
void test_glue_tick(uint32_t msec);
extern char captured_command[8192];

static cstring_t (*mrj_cvar)(cstring_t name, cstring_t fallback);
static cstring_t mrj_game = "", mrj_reason = "";

static cstring_t mrj_cvar_string(cstring_t name, cstring_t fallback) {
    if (!strcmp(name, "cl_rejoin_game")) return mrj_game;
    if (!strcmp(name, "cl_reject_reason")) return mrj_reason;
    return mrj_cvar(name, fallback);
}
static void mrj_cvar_set(cstring_t name, cstring_t value) {
    if (!strcmp(name, "cl_reject_reason") && !*value) mrj_reason = "";
}

static frameDef_t *mrj_disconnected(void) {
    Cmd_ExecuteString("menu_disconnected");
    test_glue_tick(667);
    test_glue_tick(1000);
    T_ASSERT(UI_GetCurrentScreen() == &mainMenuScreen);
    return UI_FindFrame("DialogWar3");
}

static cstring_t mrj_text(frameDef_t *dialog, cstring_t name) { return UI_FindChildFrame(dialog, name)->Text; }
static bool mrj_shown(frameDef_t *dialog, cstring_t name) { return !UI_FindChildFrame(dialog, name)->hidden; }

static void mrj_setup(cstring_t game, cstring_t reason) {
    test_glue_setup();
    mrj_cvar = mi.Cvar_String, mi.Cvar_String = mrj_cvar_string, mi.Cvar_Set = mrj_cvar_set;
    mrj_game = game, mrj_reason = reason;
}

TEST(menu_rejoin, a_lost_game_with_a_token_offers_rejoin_and_says_it_is_rejoining) {
    menuImport_t saved = mi;
    frameDef_t *dialog;
    char result[256];

    mrj_setup("00112233aabbccdd", "");
    dialog = mrj_disconnected();
    T_ASSERT(dialog && !dialog->hidden);
    if (!dialog) { mi = saved; return; }
    T_STREQ(mrj_text(dialog, "DialogText"),
            "You were disconnected from the game. Rejoin takes your slot back while the host still holds it.");
    T_ASSERT(mrj_shown(dialog, "DialogButtonYesBackdrop") && mrj_shown(dialog, "DialogButtonNoBackdrop"));
    T_ASSERT(!mrj_shown(dialog, "DialogButtonOKBackdrop"));
    T_STREQ(mrj_text(dialog, "DialogButtonYesText"), "Rejoin");
    T_STREQ(mrj_text(dialog, "DialogButtonNoText"), "Cancel");
    captured_command[0] = '\0';
    T_ASSERT(UI_ClickFrame("DialogButtonYes", 1, result, sizeof(result)));
    T_STREQ(captured_command, "menu_rejoin");

    Cmd_ExecuteString("menu_rejoin"); /* the client's rejoin connects; the box stays until the game loads */
    T_STREQ(captured_command, "rejoin\n");
    T_ASSERT(!dialog->hidden);
    T_STREQ(mrj_text(dialog, "DialogText"), "Rejoining the game...");
    T_ASSERT(mrj_shown(dialog, "DialogButtonOKBackdrop") && !mrj_shown(dialog, "DialogButtonYesBackdrop"));
    T_STREQ(mrj_text(dialog, "DialogButtonOKText"), "Cancel");
    test_glue_tick(1000); /* lays out the button the box just showed */
    T_ASSERT(UI_ClickFrame("DialogButtonOK", 1, result, sizeof(result)));
    T_STREQ(captured_command, "disconnect\nmenu_main");

    Cmd_ExecuteString("menu_quit"); /* the same box asks to quit with its own Yes and No again */
    T_STREQ(mrj_text(dialog, "DialogText"), "Do you want to Quit?");
    T_ASSERT(strcmp(mrj_text(dialog, "DialogButtonYesText"), "Rejoin"));
    T_ASSERT(strcmp(mrj_text(dialog, "DialogButtonNoText"), "Cancel"));
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}

/* No token for the lost game (an ordinary disconnect, a forgotten Internet game), or a host's refusal: the plain box. */
TEST(menu_rejoin, no_token_or_a_refusal_keeps_the_plain_notice) {
    menuImport_t saved = mi;
    frameDef_t *dialog;

    mrj_setup("", "");
    dialog = mrj_disconnected();
    T_ASSERT(dialog && !dialog->hidden);
    if (!dialog) { mi = saved; return; }
    T_STREQ(mrj_text(dialog, "DialogText"), "You were disconnected from the game.");
    T_ASSERT(mrj_shown(dialog, "DialogButtonOKBackdrop") && !mrj_shown(dialog, "DialogButtonYesBackdrop"));
    T_ASSERT(strcmp(mrj_text(dialog, "DialogButtonOKText"), "Cancel"));
    Cmd_ExecuteString("menu_ingame");

    mrj_setup("00112233aabbccdd", "This game has ended.");
    dialog = mrj_disconnected();
    T_STREQ(mrj_text(dialog, "DialogText"), "This game has ended.");
    T_ASSERT(mrj_shown(dialog, "DialogButtonOKBackdrop") && !mrj_shown(dialog, "DialogButtonYesBackdrop"));
    T_STREQ(mrj_reason, ""); /* shown once */
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}
