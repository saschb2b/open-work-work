#ifdef BZ_TESTS
#include "shared/test.h"
#include "../g_local.h"

void setup_test_world(void);
bool run_test_jass(cstring_t script);

/* A result callback can clear the dialog and reuse the button slot during the click. */
TEST(wc3_dialog_quit, defeat_choice_keeps_its_score_flag_across_callbacks) {
    setup_test_world();
    strlcpy(level.map_path, "Maps/Melee/Test.w3m", sizeof(level.map_path));
    game.clients[0].ps.number = 0;
    g_edicts[0].client = game.clients;
    T_ASSERT(run_test_jass(
        "globals\n"
        " dialog d = null\n"
        "endglobals\n"
        "function picked takes nothing returns nothing\n"
        " call DialogClear(d)\n"
        " call DialogAddButton(d, \"Again\", 0)\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        " local trigger t = CreateTrigger()\n"
        " set d = DialogCreate()\n"
        " call TriggerRegisterDialogButtonEvent(t, DialogAddQuitButton(d, true, \"Quit Game\", 0))\n"
        " call TriggerAddAction(t, function picked)\n"
        "endfunction\n"));
    T_ASSERT(G_RemovePlayerWithResult(0, 1));
    jassDialog_t *dialog = level.dialogs;
    jassDialogButton_t *button = level.dialog_buttons;
    T_ASSERT(button->quit && button->score_screen);
    dialog->visible_players = 1;
    level.script_paused = true;
    G_JassDialogClick(g_edicts, dialog->id, button->id);
    level.script_paused = false;
    T_STREQ(button->text, "Again");
    T_ASSERT(G_ScoreTransitionPending());
}

static int dq_returns;
static void dq_return(sessionAction_t action, cstring_t target) {
    T_EQ(action, SESSION_MENU);
    T_STREQ(target, "menu_game_ended");
    ++dq_returns;
}

/* EndGame is session-wide. One player's choice must never send a second human back to the menu. */
TEST(wc3_dialog_quit, only_a_visible_single_player_quit_can_skip_scores) {
    void (*request)(sessionAction_t, cstring_t) = gi.RequestSession;
    mapInfo_t map = { 0 };
    setup_test_world();
    strlcpy(level.map_path, "Maps/Melee/Test.w3m", sizeof(level.map_path));
    mapInfo_t const *saved = level.mapinfo;
    level.mapinfo = &map;
    FOR_LOOP(i, 2) {
        map.players[i].used = true;
        map.players[i].playerType = kPlayerTypeHuman;
    }
    game.clients[0].ps.number = 0;
    g_edicts[0].client = game.clients;
    jassDialog_t *d = G_JassDialogCreate();
    jassDialogButtonOptions_t opts = { .quit = true };
    jassDialogButton_t *quit = G_JassDialogAddButton(d, "Exit", &opts);
    jassDialogButton_t *stay = G_JassDialogAddButton(d, "Exit", NULL);
    gi.RequestSession = dq_return;
    dq_returns = 0;
    d->visible_players = 1;
    G_JassDialogClick(g_edicts, d->id, quit->id);
    T_EQ(dq_returns, 0);
    map.players[1].used = false;
    d->visible_players = 1;
    G_JassDialogClick(g_edicts, d->id, stay->id);
    G_JassDialogClick(g_edicts, d->id, quit->id);
    T_EQ(dq_returns, 0);
    d->visible_players = 1;
    G_JassDialogClick(g_edicts, d->id, quit->id);
    G_JassDialogClick(g_edicts, d->id, quit->id);
    gi.RequestSession = request;
    level.mapinfo = saved;
    T_ASSERT(!G_ScoreTransitionPending());
    T_EQ(dq_returns, 1);
}
#endif
