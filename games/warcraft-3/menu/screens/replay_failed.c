/*
 * replay_failed.c — why a replay did not open (docs/architecture/replays.md#opening-a-file).
 *
 * The client answers a replay it cannot play with `menu_replay_failed <reason>` (client/cl_replay_open.c). From the View
 * Replay screen the box opens over the list, so another replay is one click away; a replay opened by its file (a double
 * click, a drop on the window) has no list to go back to, and the box opens on the main menu.
 */
#include "../menu_local.h"
#include "../menu_screen.h"

#define RF_TEXT 640 // bytes; 1.29.2's longest text of these, German's 230 letters, and a map's path (PATHSTR)

/* The client's reasons, the first also for a word this menu does not know. The file that does not load and the missing
 * map have 1.29.2's words (NetworkStrings.fdf), the map's with its file's name. Its text for another version speaks of
 * Warcraft III's, which these two programs share, and names no way out; ours say which of the two is the older. */
static struct { cstring_t reason, text; } const rf_texts[] = {
    { "file", "NETERROR_CANTLOADREPLAYFILE" },
    { "map", "NETERROR_CANTFINDREPLAYMAP" },
    { "older", "This replay was recorded with an older version of Open Work Work. Only that version can play it." },
    { "newer", "This replay was recorded with a newer version of Open Work Work. Update the game to watch it." },
};

/* menu_replay_failed [reason]; without one it closes the View Replay screen's box, whose OK runs it. */
void ReplayFailed_f(void) {
    cstring_t const reason = mi.Cmd_Argc() > 1 ? mi.Cmd_Argv(1) : NULL;
    bool const listed = UI_GetCurrentScreen() == &viewReplayScreen;
    cstring_t format = rf_texts[0].text;
    char text[RF_TEXT];
    if (!reason) {
        if (listed) ViewReplay_ShowFailure(NULL);
        return;
    }
    FOR_LOOP(i, sizeof(rf_texts) / sizeof(*rf_texts))
        if (!strcmp(reason, rf_texts[i].reason)) format = rf_texts[i].text;
    UI_EnsureFDF("UI\\FrameDef\\NetworkStrings.fdf");
    snprintf(text, sizeof(text), UI_GetString(format), mi.Cvar_String("cl_replay_map", ""));
    if (listed) {
        ViewReplay_ShowFailure(text);
        return;
    }
    mi.Cvar_Set("cl_reject_reason", text); /* the words of the main menu's box (MainMenu_ShowDisconnected) */
    UI_RequestScreen(&mainMenuScreen, mainMenuScreen.glue, MainMenu_ShowDisconnected);
}
