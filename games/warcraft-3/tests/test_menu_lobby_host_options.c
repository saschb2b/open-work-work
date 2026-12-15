/* Guest updates reuse one lobby display, including when a host restores the defaults (#2295). */
#include <string.h>
#include "test.h"
#include "../menu/menu_local.h"
#include "../menu/menu_screen.h"
#include "../common/game_options.h"

void test_glue_setup(void);
void test_glue_tick(uint32_t msec);

static cstring_t (*lho_cvar)(cstring_t name, cstring_t fallback);

static cstring_t lho_guest(cstring_t name, cstring_t fallback) {
    return !strcmp(name, "connect") ? "192.0.2.1" : lho_cvar(name, fallback);
}

static void lho_row(frameDef_t *display, cstring_t name, cstring_t expected) {
    char key[64];
    snprintf(key, sizeof(key), "%sLabel", name);
    frameDef_t *label = UI_FindChildFrame(display, key);
    snprintf(key, sizeof(key), "%sValue", name);
    frameDef_t *value = label ? UI_FindChildFrame(label, key) : NULL;
    T_ASSERT(label && value && label->hidden == !expected);
    if (expected && value) {
        T_ASSERT(!value->hidden);
        T_STREQ(value->Text, expected);
    }
}

TEST(menu_lobby_summary, guest_host_options) {
    menuImport_t saved = mi;
    lobbyState_t state = { .active = true, .map_path = "Maps\\SlotList-plain.w3m", .slot_count = 2,
        .teams = 2, .local_slot = 1, .options = WC3_GAME_OPTIONS_DEFAULT | WC3_MAP_HOST_SAVES,
        .slots = {
            { .visible = true, .occupied = true, .type = LOBBY_SLOT_HUMAN, .name = "Host", .handicap = 100 },
            { .visible = true, .occupied = true, .type = LOBBY_SLOT_HUMAN, .name = "Guest", .handicap = 100,
              .client = 1, .team = 1, .map_player = 1, .color = 1 },
        } };

    test_glue_setup();
    lho_cvar = mi.Cvar_String;
    mi.Cvar_String = lho_guest;
    Cmd_ExecuteString("menu_main");
    test_glue_tick(1000);
    menuExport_t api = M_GetAPI(mi);
    api.UpdateLobbySetup(&state);
    test_glue_tick(667);
    test_glue_tick(1000);
    frameDef_t *root = UI_FindFrame("GameChatroom");
    frameDef_t *box = UI_FindChildFrame(root, "AdvancedOptionsContainer");
    frameDef_t *display = UI_FindChildFrame(box, "AdvancedOptionsDisplay");
    T_ASSERT(display && !display->hidden);
    lho_row(display, "HostKeepsSaves", "Fixture Yes");
    state.options |= WC3_MAP_OBSERVERS | WC3_MAP_OBSERVERS_ON_DEATH | WC3_MAP_OBSERVERS_JOIN |
                     (2u << WC3_MAP_OBSERVERS_DELAY_SHIFT);
    api.UpdateLobbySetup(&state);
    lho_row(display, "JoinInProgress", "Fixture Yes");
    lho_row(display, "ObserverDelay", "2 Minutes");
    lho_row(display, "HostKeepsSaves", "Fixture Yes");
    UI_DrawFrame(root);
    rect_t panel, previous, row;
    T_ASSERT(UI_FrameLaidOutRect(box, &panel));
    T_ASSERT(UI_FrameLaidOutRect(UI_FindChildFrame(display, "MapVisibilityLabel"), &previous));
    cstring_t const names[] = { "JoinInProgressValue", "ObserverDelayValue", "HostKeepsSavesValue" };
    FOR_LOOP(i, sizeof(names) / sizeof(*names)) {
        bool const laid = UI_FrameLaidOutRect(UI_FindChildFrame(display, names[i]), &row);
        T_ASSERT(laid);
        if (!laid) break;
        T_ASSERT(row.y >= previous.y + previous.h - 0.0001f && row.h > 0);
        T_FEQ(row.w, panel.w, 0.0001f);
        T_ASSERT(row.y + row.h <= panel.y + panel.h + 0.0001f);
        previous = row;
    }
    state.options &= ~(WC3_MAP_HOST_SAVES | WC3_MAP_OBSERVERS_DELAY);
    api.UpdateLobbySetup(&state);
    lho_row(display, "JoinInProgress", "Fixture Yes");
    lho_row(display, "ObserverDelay", NULL);
    lho_row(display, "HostKeepsSaves", NULL);
    state.options = WC3_GAME_OPTIONS_DEFAULT | WC3_MAP_RANDOM_HERO;
    api.UpdateLobbySetup(&state);
    lho_row(display, "JoinInProgress", NULL);
    T_ASSERT(!display->hidden);
    UI_DrawFrame(root);
    T_ASSERT(UI_FrameLaidOutRect(UI_FindChildFrame(display, "LockTeamsLabel"), &previous));
    T_ASSERT(UI_FrameLaidOutRect(UI_FindChildFrame(display, "TeamsTogetherLabel"), &row));
    T_FEQ(row.y, previous.y + previous.h + 0.002f, 0.0001f);
    state.options = WC3_GAME_OPTIONS_DEFAULT;
    api.UpdateLobbySetup(&state);
    T_ASSERT(display->hidden);
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}
