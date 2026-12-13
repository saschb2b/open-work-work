/*
 * t_dialog_pause.c -- 1.29.2 pauses a single-player game while a script dialog is shown to its player and resumes it
 * once the dialog is answered or hidden. Probe dp.w3m (BootyBay, a 200 s timer dialog, "TICK n" each second,
 * DialogDisplay at tick 30): retail stopped at tick 30 with the timer at 2:51 for the next 35 s; ours kept counting.
 * BK's Gem TD v4.0 shows its difficulty and mode dialogs at once, so retail waited at "Level 1 in... 00:00:54" while
 * ours sent the first wave. A game with two connected players does not pause.
 */
#ifdef BZ_TESTS
#include "shared/test.h"
#include "../g_local.h"
#include "jass/jass.h"

void setup_test_world(void);
bool run_test_jass(cstring_t script);
bool WriteGame(cstring_t filename);
bool ReadGame(cstring_t filename);

static bool dp_paused;
static void dp_set_paused(bool paused) { dp_paused = paused; }
static void dp_write(pfWriteType_t type, void const *data) { (void)type; (void)data; }
static void dp_unicast(edict_t *ent) { (void)ent; }

static char const dp_script[] =
    "globals\n"
    " dialog route = null\n"
    " button choice = null\n"
    " integer picked = 0\n"
    "endglobals\n"
    "function onPick takes nothing returns nothing\n"
    " set picked = picked + 1\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    " local trigger t = CreateTrigger()\n"
    " set route = DialogCreate()\n"
    " set choice = DialogAddButton(route, \"Classic\", 0)\n"
    " call TriggerRegisterDialogEvent(t, route)\n"
    " call TriggerAddAction(t, function onPick)\n"
    "endfunction\n"
    "function show takes nothing returns nothing\n"
    " call DialogDisplay(Player(0), route, true)\n"
    "endfunction\n"
    "function hide takes nothing returns nothing\n"
    " call DialogDisplay(Player(0), route, false)\n"
    "endfunction\n"
    "function clear takes nothing returns nothing\n"
    " call DialogClear(route)\n"
    "endfunction\n"
    "function verify takes nothing returns nothing\n"
    " call BJassAssert(picked == 1, \"the choice still runs its trigger\")\n"
    "endfunction\n";

/* Player 0's client connected (and player 1's when `two`), the dialog's natives compiled, the sends stubbed. */
static void dp_begin(bool two) {
    setup_test_world();
    gi.SetPaused = dp_set_paused; gi.Write = dp_write; gi.unicast = dp_unicast;
    dp_paused = false;
    FOR_LOOP(i, 2) game.clients[i].ps.number = i, g_edicts[i].client = game.clients + i;
    G_SetClientConnected(g_edicts, true);
    if (two) G_SetClientConnected(g_edicts + 1, true);
    T_ASSERT(run_test_jass(dp_script));
}

static void dp_end(void (*set_paused)(bool), void (*write)(pfWriteType_t, void const *), void (*unicast)(edict_t *)) {
    G_SetClientConnected(g_edicts, false); G_SetClientConnected(g_edicts + 1, false);
    gi.SetPaused = set_paused; gi.Write = write; gi.unicast = unicast;
}

TEST(wc3_dialog_pause, a_shown_dialog_pauses_a_single_player_game_until_answered) {
    void (*old_paused)(bool) = gi.SetPaused;
    void (*old_write)(pfWriteType_t, void const *) = gi.Write;
    void (*old_unicast)(edict_t *) = gi.unicast;
    jassDialog_t *dialog;
    jassDialogButton_t *button;

    dp_begin(false);
    T_ASSERT(!dp_paused);
    jass_callbyname(level.vm, "show", false);
    T_ASSERT(dp_paused);
    dialog = G_JassDialog(level.dialogs); button = G_JassDialogButton(level.dialog_buttons);
    T_NOT_NULL(dialog); T_NOT_NULL(button);
    G_JassDialogClick(g_edicts, dialog->id, button->id);
    T_ASSERT(!dp_paused);
    G_RunEvents();
    jass_runevents(level.vm);
    jass_callbyname(level.vm, "verify", false);
    T_ASSERT(!jass_rterror_pending(level.vm));

    jass_callbyname(level.vm, "show", false);
    T_ASSERT(dp_paused);
    jass_callbyname(level.vm, "hide", false);
    T_ASSERT(!dp_paused);
    jass_callbyname(level.vm, "show", false);
    jass_callbyname(level.vm, "clear", false);
    T_ASSERT(!dp_paused);
    dp_end(old_paused, old_write, old_unicast);
}

TEST(wc3_dialog_pause, a_shown_dialog_does_not_pause_a_two_player_game) {
    void (*old_paused)(bool) = gi.SetPaused;
    void (*old_write)(pfWriteType_t, void const *) = gi.Write;
    void (*old_unicast)(edict_t *) = gi.unicast;

    dp_begin(true);
    jass_callbyname(level.vm, "show", false);
    T_ASSERT(!dp_paused);
    G_SetClientConnected(g_edicts + 1, false);
    T_ASSERT(dp_paused);
    dp_end(old_paused, old_write, old_unicast);
}

/* The client's modal flags are not saved: the dialog a load restores on ClientBegin pauses the game again. */
TEST(wc3_dialog_pause, a_loaded_game_with_a_shown_dialog_is_paused_again) {
    cstring_t filename = Test_TempPath("wc3-dialog-pause-save.bin");
    void (*old_paused)(bool) = gi.SetPaused;
    void (*old_write)(pfWriteType_t, void const *) = gi.Write;
    void (*old_unicast)(edict_t *) = gi.unicast;

    dp_begin(false);
    jass_callbyname(level.vm, "show", false);
    T_ASSERT(WriteGame(filename));
    G_SetClientConnected(g_edicts, false);
    T_ASSERT(!dp_paused);
    T_ASSERT(ReadGame(filename));
    game.clients[0].connected = true;
    globals.ClientBegin(g_edicts);
    T_ASSERT(dp_paused);
    remove(filename);
    dp_end(old_paused, old_write, old_unicast);
}

#endif
