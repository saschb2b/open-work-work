/* test_menu_lobby_online_status.c — an Internet lobby keeps its Game Name and says the service's state in the chat
 * (issue #2910). The status replaced the name each frame, and a long one was drawn over the "Game Name:" label. */
#include <string.h>

#include "test.h"
#include "../menu/menu_local.h"
#include "../menu/menu_screen.h"

void test_glue_setup(void);
void test_glue_tick(uint32_t msec);

static cstring_t (*mlos_cvar)(cstring_t name, cstring_t fallback);
static cstring_t mlos_status;

static cstring_t mlos_cvar_string(cstring_t name, cstring_t fallback) {
    return !strcmp(name, "online_mode") ? "1" : !strcmp(name, "name") ? "hosty" : mlos_cvar(name, fallback);
}
static cstring_t mlos_online_status(void) { return mlos_status; }

/* How often text holds line. */
static uint32_t mlos_count(cstring_t text, cstring_t line) {
    uint32_t count = 0;
    for (cstring_t p = text; p && (p = strstr(p, line)) != NULL; p++) count++;
    return count;
}

TEST(menu_lobby_online_status, the_status_goes_to_the_chat_once_and_leaves_the_game_name) {
    menuImport_t saved = mi;
    lobbyState_t state = { .active = true, .map_path = "Maps\\Transport.w3m", .slot_count = 1, .local_slot = 0,
        .slots = { { .visible = true, .occupied = true, .client = 0, .type = LOBBY_SLOT_HUMAN, .handicap = 100,
                     .name = "hosty" } } };
    menuExport_t api;
    frameDef_t *area, *name;

    test_glue_setup();
    mlos_cvar = mi.Cvar_String, mi.Cvar_String = mlos_cvar_string;
    mlos_status = "Creating Internet game...", mi.Online_Status = mlos_online_status;
    Cmd_ExecuteString("menu_host_lobby");
    api = M_GetAPI(mi);
    api.UpdateLobbySetup(&state);
    test_glue_tick(667);
    test_glue_tick(1000);
    T_ASSERT(UI_GetCurrentScreen() == &gameSetupScreen);
    area = UI_FindFrame("ChatTextArea"), name = UI_FindFrame("GameNameValue");
    T_NOT_NULL(area); T_NOT_NULL(name);
    if (!area || !name) goto done;

    T_STREQ(name->Text, "Fixture Local Game (hosty)");
    T_EQ(mlos_count(area->Text, "Creating Internet game..."), 1u);
    mlos_status = "create game: EOS_NoConnection"; /* an error, which is no player's line: no speaker colour on it */
    test_glue_tick(100);
    test_glue_tick(100);
    T_STREQ(name->Text, "Fixture Local Game (hosty)");
    T_EQ(mlos_count(area->Text, "create game: EOS_NoConnection"), 1u);

    Cmd_ExecuteString("menu_startserver"); /* the next lobby says the state again in its empty chat */
    test_glue_tick(667);
    test_glue_tick(1000);
    Cmd_ExecuteString("menu_host_lobby");
    api.UpdateLobbySetup(&state);
    test_glue_tick(667);
    test_glue_tick(1000);
    T_EQ(mlos_count(area->Text, "create game: EOS_NoConnection"), 1u);

done:
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}
