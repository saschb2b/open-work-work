/* test_menu_lobby_chat.c — the LAN lobby's chat is GameChatroom.fdf's TEXTAREA "ChatTextArea" (issue #524), as in
 * retail 1.29.2: whole lines on TextAreaLineHeight + TextAreaLineGap, the newest at the bottom of the box once it is
 * full, older ones scrolled up and back in with ChatScrollBar and the wheel, at most TextAreaMaxLines kept. The
 * renderer here measures a text as its line count times the line advance it is given, so a line's place is exact. */
#include <string.h>

#include "test.h"
#include "../menu/menu_local.h"
#include "../menu/menu_screen.h"

void test_glue_setup(void);
void test_glue_tick(uint32_t msec);
extern char captured_command[8192];

static refExport_t mlch_renderer, *mlch_base;
static drawText_t mlch_drawn; /* the last DrawText of a text holding "Line " */
static uint32_t mlch_draws;

static uint32_t mlch_lines(cstring_t text) {
    uint32_t n = 1;
    for (cstring_t p = text; p && *p; p++) n += *p == '\n';
    return n;
}

static vec2_t mlch_text_size(drawText_t const *dt) {
    if (dt->lineAdvance > 0.0f && dt->text && *dt->text) return MAKE(vec2_t, dt->textWidth, mlch_lines(dt->text) * dt->lineAdvance);
    return mlch_base->GetTextSize(dt);
}

static void mlch_draw_text(drawText_t const *dt) {
    if (dt->text && strstr(dt->text, "Line ")) mlch_drawn = *dt, mlch_draws++;
    mlch_base->DrawText(dt);
}

static refExport_t *mlch_get_renderer(void) { return &mlch_renderer; }

/* The y where the drawn text puts its line `index` (0 = the oldest kept). */
static float mlch_line_y(uint32_t index) { return mlch_drawn.rect.y + index * mlch_drawn.lineAdvance; }

static bool mlch_line_shown(uint32_t index) {
    float const y = mlch_line_y(index);
    return y >= mlch_drawn.clip.y - 0.0001f && y + mlch_drawn.lineAdvance <= mlch_drawn.clip.y + mlch_drawn.clip.h + 0.0001f;
}

static void mlch_draw(void) {
    mlch_draws = 0;
    UI_DrawFrame(UI_FindFrame("GameChatroom"));
}

/* Wheel ticks over a frame, through the menu's own mouse dispatch. */
static void mlch_wheel(frameDef_t const *frame, int ticks) {
    rect_t box, scene = mlch_renderer.GetUISceneRect();
    size2_t const win = mlch_renderer.GetWindowSize();

    T_ASSERT(UI_FrameLaidOutRect(frame, &box));
    M_MouseEvent(MENU_MOUSE_SCROLL, (int)((box.x + box.w * 0.5f - scene.x) / scene.w * win.width),
                 (int)((box.y + box.h * 0.5f - scene.y) / scene.h * win.height), MENU_MOUSE_PARAM(0, ticks), 0);
}

TEST(menu_lobby_chat, the_newest_line_stays_in_the_box_and_older_ones_scroll) {
    menuImport_t saved = mi;
    lobbyState_t state = { .active = true, .map_path = "Maps\\Transport.w3m", .slot_count = 1, .local_slot = 0,
        .slots = { { .visible = true, .occupied = true, .client = 0, .type = LOBBY_SLOT_HUMAN, .handicap = 100,
                     .name = "Host" } } };
    menuExport_t api;
    frameDef_t *area, *bar;
    char line[32];

    test_glue_setup();
    mlch_base = mi.GetRenderer();
    mlch_renderer = *mlch_base;
    mlch_renderer.GetTextSize = mlch_text_size;
    mlch_renderer.DrawText = mlch_draw_text;
    mi.GetRenderer = mlch_get_renderer;
    Cmd_ExecuteString("menu_host_lobby");
    api = M_GetAPI(mi);
    api.UpdateLobbySetup(&state);
    test_glue_tick(667);
    test_glue_tick(1000);
    T_ASSERT(UI_GetCurrentScreen() == &gameSetupScreen);
    area = UI_FindFrame("ChatTextArea");
    bar = UI_FindFrame("ChatScrollBar");
    T_NOT_NULL(area); T_NOT_NULL(bar);
    if (!area || !bar) goto done;

    /* Three lines fill the box from its top; nothing to scroll yet. */
    for (uint32_t i = 1; i <= 3; i++) snprintf(line, sizeof(line), "Line %02u", (unsigned)i), api.LobbyChat(line, false);
    mlch_draw();
    T_ASSERT(mlch_draws > 0);
    T_FEQ(mlch_drawn.lineAdvance, 0.0115f, 0.0001f); /* TextAreaLineHeight 0.01 + TextAreaLineGap 0.0015 */
    T_ASSERT(mlch_drawn.flags & DRAW_CLIP);
    T_FEQ(mlch_line_y(0), mlch_drawn.clip.y, 0.0001f);
    T_ASSERT(bar->Slider.MaxValue <= bar->Slider.MinValue);

    /* Twenty: the box (0.094375 high) shows 8, the newest at the bottom, the first 12 scrolled up. */
    for (uint32_t i = 4; i <= 20; i++) snprintf(line, sizeof(line), "Line %02u", (unsigned)i), api.LobbyChat(line, false);
    mlch_draw();
    T_ASSERT(mlch_line_shown(19));
    T_ASSERT(mlch_line_shown(12));
    T_ASSERT(!mlch_line_shown(11));
    T_FEQ(bar->Slider.MaxValue, 12.0f, 0.001f);
    T_FEQ(bar->Slider.InitialValue, 0.0f, 0.001f); /* a vertical slider's minimum is its bottom */

    /* The wheel up over the text shows older lines; a new line then keeps the view where it is. */
    mlch_wheel(area, 3);
    mlch_draw();
    T_ASSERT(mlch_line_shown(9));
    T_ASSERT(!mlch_line_shown(17));
    api.LobbyChat("Line 21", false);
    mlch_draw();
    T_ASSERT(mlch_line_shown(9));
    T_ASSERT(!mlch_line_shown(20));

    /* Back down, and the next line follows to the bottom again. */
    mlch_wheel(area, -10);
    api.LobbyChat("Line 22", false);
    mlch_draw();
    T_ASSERT(mlch_line_shown(21));
    T_ASSERT(!mlch_line_shown(13));

    /* TextAreaMaxLines 128: the oldest go first. */
    for (uint32_t i = 23; i <= 140; i++) snprintf(line, sizeof(line), "Line %03u", (unsigned)i), api.LobbyChat(line, false);
    T_EQ(mlch_lines(area->Text), 128);
    T_NULL(strstr(area->Text, "Line 12\n"));
    T_NOT_NULL(strstr(area->Text, "Line 140"));
    mlch_draw();
    T_ASSERT(mlch_line_shown(127));

done:
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}

TEST(menu_lobby_chat, entering_lobby_focuses_chat_and_enter_keeps_focus) {
    menuImport_t saved = mi;
    lobbyState_t state = { .active = true, .map_path = "Maps\\Transport.w3m", .slot_count = 1, .local_slot = 0,
        .slots = { { .visible = true, .occupied = true, .client = 0, .type = LOBBY_SLOT_HUMAN, .handicap = 100,
                     .name = "Tester" } } };
    menuExport_t api;
    frameDef_t *edit;

    test_glue_setup();
    Cmd_ExecuteString("menu_host_lobby");
    api = M_GetAPI(mi);
    api.UpdateLobbySetup(&state);
    test_glue_tick(667);
    test_glue_tick(1000);
    T_ASSERT(UI_GetCurrentScreen() == &gameSetupScreen);
    edit = UI_FindFrame("ChatEditBox");
    T_NOT_NULL(edit);
    if (!edit) goto done;

    /* Retail 1.29.2 GameChatroom.fdf TabFocusDefault: ChatEditBox is focused on entry. */
    T_ASSERT(UI_EditHasFocus(edit));

    /* Typing and pressing Enter sends lobby_say, clears the draft, and keeps focus for consecutive lines. */
    captured_command[0] = '\0';
    api.TextInput("Hello initial");
    T_STREQ(UI_EditValue(edit), "Hello initial");
    api.KeyEvent(13, 0, true, M_Time());
    T_ASSERT(strstr(captured_command, "lobby_say \"Hello initial\"") != NULL);
    T_STREQ(UI_EditValue(edit), "");
    T_ASSERT(UI_EditHasFocus(edit));

    /* Consecutive line without re-clicking ChatEditBox. */
    captured_command[0] = '\0';
    api.TextInput("Second message");
    api.KeyEvent(13, 0, true, M_Time());
    T_ASSERT(strstr(captured_command, "lobby_say \"Second message\"") != NULL);
    T_STREQ(UI_EditValue(edit), "");
    T_ASSERT(UI_EditHasFocus(edit));

    /* Pressing Enter on an empty box sends nothing and keeps focus. */
    captured_command[0] = '\0';
    api.KeyEvent(13, 0, true, M_Time());
    T_STREQ(captured_command, "");
    T_ASSERT(UI_EditHasFocus(edit));

    /* Clicking outside ChatEditBox clears focus. */
    api.MouseEvent(MENU_MOUSE_DOWN, 1, 1, 1, 0);
    api.MouseEvent(MENU_MOUSE_UP, 1, 1, 1, 0);
    T_ASSERT(!UI_EditHasFocus(edit));

    /* Single-player skirmish hides ChatEditBox and must not focus it. */
    Cmd_ExecuteString("menu_single_player_skirmish");
    test_glue_tick(667);
    test_glue_tick(1000);
    T_ASSERT(!UI_EditHasFocus(edit));

done:
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}

static char mlch_sent[256]; /* what a guest's client was told to send to the host */
static void mlch_server_command(cstring_t text) { snprintf(mlch_sent, sizeof(mlch_sent), "%s", text); }

static cstring_t (*mlch_cvar)(cstring_t name, cstring_t fallback);
static cstring_t mlch_guest_cvar(cstring_t name, cstring_t fallback) {
    return !strcmp(name, "connect") ? "10.0.0.7" : mlch_cvar(name, fallback);
}

/* "/mute NAME" stays on this machine (#2970, client/cl_mute.c): neither the host nor a guest sends it. It went out as a
 * line for everybody in the lobby, the muted player too. */
TEST(menu_lobby_chat, a_mute_is_no_line_for_the_lobby) {
    static struct { cstring_t typed, command; } const lines[] = {
        { "/mute Foe", "mute \" Foe\"\n" },
        { "/UNMUTE Ben Two", "unmute \" Ben Two\"\n" },
        { "/mute", "mute \"\"\n" },
    };
    menuImport_t saved = mi;
    lobbyState_t state = { .active = true, .map_path = "Maps\\Transport.w3m", .slot_count = 1, .local_slot = 0,
        .slots = { { .visible = true, .occupied = true, .client = 0, .type = LOBBY_SLOT_HUMAN, .handicap = 100,
                     .name = "Tester" } } };
    menuExport_t api;
    frameDef_t *edit;

    test_glue_setup();
    Cmd_ExecuteString("menu_host_lobby");
    api = M_GetAPI(mi);
    api.UpdateLobbySetup(&state);
    test_glue_tick(667);
    test_glue_tick(1000);
    edit = UI_FindFrame("ChatEditBox");
    T_ASSERT(edit && UI_EditHasFocus(edit));
    mlch_cvar = mi.Cvar_String, mi.ServerCommand = mlch_server_command, mlch_sent[0] = '\0';
    FOR_LOOP(guest, 2) {
        if (guest) mi.Cvar_String = mlch_guest_cvar;
        FOR_LOOP(i, sizeof(lines) / sizeof(*lines)) {
            captured_command[0] = '\0';
            api.TextInput(lines[i].typed);
            api.KeyEvent(13, 0, true, M_Time());
            T_STREQ(captured_command, lines[i].command);
            T_STREQ(mlch_sent, "");
            T_STREQ(UI_EditValue(edit), "");
        }
    }
    api.TextInput("/muted");
    api.KeyEvent(13, 0, true, M_Time());
    T_STREQ(mlch_sent, "lobby_say \"/muted\"\n");
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}

TEST(menu_lobby_chat, chat_lines_match_retail_colors_and_join_leave_notices) {
    menuImport_t saved = mi;
    lobbyState_t state = { .active = true, .map_path = "Maps\\Transport.w3m", .slot_count = 2, .local_slot = 0,
        .slots = {
            { .visible = true, .occupied = true, .client = 0, .map_player = 0, .type = LOBBY_SLOT_HUMAN,
              .handicap = 100, .name = "Tester" },
            { .visible = true, .occupied = false, .client = MAX_CLIENTS, .map_player = 1, .type = LOBBY_SLOT_OPEN,
              .handicap = 100, .name = "Open" },
        } };
    menuExport_t api;
    frameDef_t *area;

    test_glue_setup();
    Cmd_ExecuteString("menu_host_lobby");
    api = M_GetAPI(mi);
    api.UpdateLobbySetup(&state);
    test_glue_tick(667);
    test_glue_tick(1000);
    T_ASSERT(UI_GetCurrentScreen() == &gameSetupScreen);
    area = UI_FindFrame("ChatTextArea");
    T_NOT_NULL(area);
    if (!area) goto done;

    /* Retail 1.29.2 colors both own and remote player chat as "|CFFFED312<speaker>:|R <message>". */
    api.LobbyChat("Tester: Hello initial", true);
    api.LobbyChat("Guest: Ready to play", false);
    T_NOT_NULL(strstr(area->Text, "|CFFFED312Tester:|R Hello initial|r"));
    T_NOT_NULL(strstr(area->Text, "|CFFFED312Guest:|R Ready to play|r"));

    /* Unprefixed status notices use CHATCOLOR_INFO_MESSAGE instead of player gold/white. */
    api.LobbyChat("Guest has the map.", false);
    T_NOT_NULL(strstr(area->Text, "|CFF80D8FFGuest has the map.|r"));

    /* Pre-colored countdown lines keep their leading color code without an extra outer color wrapper. */
    state.starting = true;
    state.countdown = 5;
    api.UpdateLobbySetup(&state);
    T_NOT_NULL(strstr(area->Text, "\n|Cffff0000Fixture starting in |R5|Cffff0000 ...|r"));
    state.starting = false;
    state.countdown = 0;

    /* A remote player joining, moving seats, and leaving emits retail grey NETMESSAGE_PLAYERJOINED / LEFT only on join/leave. */
    state.slots[1].occupied = true;
    state.slots[1].client = 1;
    state.slots[1].type = LOBBY_SLOT_HUMAN;
    snprintf(state.slots[1].name, sizeof(state.slots[1].name), "Guest");
    api.UpdateLobbySetup(&state);
    T_NOT_NULL(strstr(area->Text, "|CFFAAAAAAGuest has joined the game.|r"));

    /* Moving the same client to another slot must not emit spurious leave/join notices. */
    state.slot_count = 3;
    state.slots[2] = state.slots[1];
    state.slots[2].map_player = 2;
    state.slots[1].occupied = false;
    state.slots[1].client = MAX_CLIENTS;
    state.slots[1].type = LOBBY_SLOT_OPEN;
    snprintf(state.slots[1].name, sizeof(state.slots[1].name), "Open");
    api.UpdateLobbySetup(&state);
    T_NULL(strstr(area->Text, "Guest has left the game."));

    /* Leaving emits NETMESSAGE_PLAYERLEFT. */
    state.slots[2].occupied = false;
    state.slots[2].client = MAX_CLIENTS;
    state.slots[2].type = LOBBY_SLOT_OPEN;
    snprintf(state.slots[2].name, sizeof(state.slots[2].name), "Open");
    api.UpdateLobbySetup(&state);
    T_NOT_NULL(strstr(area->Text, "|CFFAAAAAAGuest has left the game.|r"));

done:
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}

TEST(menu_lobby_chat, fresh_lobby_clears_prior_chat_history_and_draft) {
    menuImport_t saved = mi;
    lobbyState_t state = { .active = true, .map_path = "Maps\\Transport.w3m", .slot_count = 1, .local_slot = 0,
        .slots = { { .visible = true, .occupied = true, .client = 0, .type = LOBBY_SLOT_HUMAN, .handicap = 100,
                     .name = "Tester" } } };
    menuExport_t api;
    frameDef_t *area, *bar, *edit;

    test_glue_setup();
    Cmd_ExecuteString("menu_host_lobby");
    api = M_GetAPI(mi);
    api.UpdateLobbySetup(&state);
    test_glue_tick(667);
    test_glue_tick(1000);
    T_ASSERT(UI_GetCurrentScreen() == &gameSetupScreen);
    area = UI_FindFrame("ChatTextArea");
    bar = UI_FindFrame("ChatScrollBar");
    edit = UI_FindFrame("ChatEditBox");
    T_NOT_NULL(area); T_NOT_NULL(bar); T_NOT_NULL(edit);
    if (!area || !bar || !edit) goto done;

    /* Fill chat history past one page and leave an unsent draft in ChatEditBox. */
    for (uint32_t i = 0; i < 12; i++) api.LobbyChat("Tester: Stale history line", true);
    UI_SetEditValue(edit, "unsent draft");
    T_NOT_NULL(area->Text);
    T_ASSERT(strstr(area->Text, "Stale history line") != NULL);
    T_STREQ(UI_EditValue(edit), "unsent draft");

    /* Leave the lobby and host a fresh one: both ChatTextArea and ChatEditBox must start empty. */
    Cmd_ExecuteString("menu_startserver");
    test_glue_tick(667);
    test_glue_tick(1000);
    Cmd_ExecuteString("menu_host_lobby");
    api.UpdateLobbySetup(&state);
    test_glue_tick(667);
    test_glue_tick(1000);
    T_ASSERT(UI_GetCurrentScreen() == &gameSetupScreen);
    T_ASSERT(!area->Text || !area->Text[0]);
    T_FEQ(bar->Slider.MaxValue, 0.0f, 0.001f);
    T_FEQ(bar->Slider.InitialValue, 0.0f, 0.001f);
    T_STREQ(UI_EditValue(edit), "");
    T_ASSERT(UI_EditHasFocus(edit));

done:
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}
