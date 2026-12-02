/*
 * ui/screens/main_menu.c — Main menu screen controller.
 *
 * This screen displays the main menu with buttons for:
 * - Realm Select (Battle.net)
 * - Single Player
 * - Battle.net
 * - Local Area Network
 * - Options
 * - Credits
 * - Exit
 *
 * The screen loads MainMenu.fdf frame definitions and sends menu commands
 * to the console command buffer for navigation. It also shows the game's own
 * updates (docs/updates.md): a newer release, its download and its restart, in
 * Warcraft III's dialog, which mouse, keyboard and controller all reach.
 */

#include "../menu_local.h"
#include "../menu_dialog.h"
#include "../menu_screen.h"
#include "../generated/main_menu.h"
#include "common/update.h"

/* Generated FDF frame references */
static cstring_t const main_lft[] = {
    "WarCraftIIILogo",
    "RealmSelect",
    NULL,
};

/* What the main menu's one dialog shows: DialogWar3.fdf's frame exists once, so the quit question, the disconnect
 * message and the update box take turns in it. */
typedef enum {
    MAIN_DIALOG_QUIT,
    MAIN_DIALOG_MESSAGE,
    MAIN_DIALOG_UPDATE,
} mainDialog_t;

static MainMenu_t main_menu;
static uiDialogWar3_t main_dialog;
static mainDialog_t main_dialog_kind;
/* The update state whose box was last shown (menuUpdate_t.serial): each new state shows once a session, so Later
 * and OK keep the box away until something changes. Kept across screen changes on purpose. */
static uint32_t update_shown_serial;
static menuUpdateState_t update_shown_state;

/* State */
static frameDef_t *edition_button;
static frameDef_t *expansion_button;

static bool MainMenu_LoadScreen(void) {
    return MainMenu_Load(&main_menu);
}

static void MainMenu_InitQuitDialog(void) {
    uiDialogWar3Init_t init = {
        .modal_name = "MainMenuQuitModal",
        .template_name = "DialogWar3",
    };

    UI_DialogWar3Init(&main_dialog, main_menu.MainMenuFrame, &init);
}

/* The box for one update state; message holds its text. */
static uiDialogWar3Config_t MainMenu_UpdateConfig(menuUpdate_t const *u, string_t message, size_t size) {
    uiDialogWar3Config_t config = {
        .message = message,
        .icon = UI_DIALOG_WAR3_ICON_QUESTION,
        .buttons = UI_DIALOG_WAR3_BUTTONS_YES_NO,
        .no_command = "menu_update_close",
        .ok_command = "menu_update_close",
    };
    switch (u->state) {
    case MENU_UPDATE_AVAILABLE:
        if (!u->can_install) {
            snprintf(message, size, "Open Work Work %s is out, you have %s. This copy cannot update itself (%s): "
                     "get it from github.com/" UPD_REPO "/releases.", u->version, u->current, u->why_not);
            config.buttons = UI_DIALOG_WAR3_BUTTONS_OK, config.icon = UI_DIALOG_WAR3_ICON_MESSAGE;
            break;
        }
        snprintf(message, size, "Open Work Work %s is out. You have %s%s. Update now?", u->version, u->current,
                 u->lan_differs ? ", which cannot join its LAN games" : "");
        config.yes_command = "update_install";
        break;
    case MENU_UPDATE_DOWNLOADING:
        snprintf(message, size, "Downloading Open Work Work %s... %u%%", u->version, u->percent);
        config.buttons = UI_DIALOG_WAR3_BUTTONS_OK, config.icon = UI_DIALOG_WAR3_ICON_MESSAGE;
        break;
    case MENU_UPDATE_READY:
        snprintf(message, size, "Open Work Work %s is ready. Restart now to finish the update?", u->version);
        config.yes_command = "update_restart";
        break;
    case MENU_UPDATE_FAILED:
        snprintf(message, size, "The update failed: %s.%s", u->error, u->can_retry ? " Try again?" : "");
        config.icon = UI_DIALOG_WAR3_ICON_ERROR;
        config.yes_command = "update_install";
        if (!u->can_retry) config.buttons = UI_DIALOG_WAR3_BUTTONS_OK;
        break;
    case MENU_UPDATE_NONE:
        break;
    }
    return config;
}

/* Show each new update state once, and keep the download's percent current while its box is up. */
static void MainMenu_RefreshUpdate(void) {
    static char message[512];
    menuUpdate_t u;
    mi.UpdateStatus(&u);
    bool const visible = UI_DialogWar3Visible(&main_dialog), shown = visible && main_dialog_kind == MAIN_DIALOG_UPDATE;
    bool const fresh = u.serial != update_shown_serial && u.state != MENU_UPDATE_NONE;
    if (!main_dialog.frame || (visible && !shown) || M_IsTransitioning()) return; /* the quit question goes first */
    if (!fresh && !(shown && u.state == MENU_UPDATE_DOWNLOADING && update_shown_state == u.state)) return;
    uiDialogWar3Config_t const config = MainMenu_UpdateConfig(&u, message, sizeof(message));
    UI_DialogWar3Show(&main_dialog, &config);
    main_dialog_kind = MAIN_DIALOG_UPDATE;
    update_shown_serial = u.serial, update_shown_state = u.state;
}

/* Later, OK: the download goes on and the next state shows its own box. */
void MainMenu_CloseUpdate(void) {
    if (main_dialog_kind == MAIN_DIALOG_UPDATE) UI_DialogWar3Hide(&main_dialog);
}

static void MainMenu_ShowQuitDialog(void) {
    uiDialogWar3Config_t config = {
        .message = "Do you want to Quit?",
        .icon = UI_DIALOG_WAR3_ICON_QUESTION,
        .buttons = UI_DIALOG_WAR3_BUTTONS_YES_NO,
        .no_command = "menu_main",
        .yes_command = "quit",
    };

    UI_DialogWar3Show(&main_dialog, &config);
    main_dialog_kind = MAIN_DIALOG_QUIT;
}

static void MainMenu_InitFrames(void) {
    if (!main_menu.MainMenuFrame) {
        mi.Printf("ERROR: MainMenuFrame not found\n");
        return;
    }

    if (main_menu.RealmSelect) {
        UI_SetHidden(main_menu.RealmSelect, true);
    }
    if (main_menu.ControlLayer) {
        UI_SetHidden(main_menu.ControlLayer, false);
    }
    if (main_menu.WarCraftIIILogo) {
        uint32_t logo_model = UI_LoadModel("MainMenuLogo", true);
        if (logo_model) {
            main_menu.WarCraftIIILogo->Portrait.model = logo_model;
        }
        UI_SetPoint(main_menu.WarCraftIIILogo,
                    FRAMEPOINT_TOPLEFT,
                    main_menu.MainMenuFrame,
                    FRAMEPOINT_TOPLEFT,
                    0.13f,
                    -0.08f);
    }

    UI_SetOnClick(main_menu.RealmButton, "menu_realm_select");
    UI_SetOnClick(main_menu.SinglePlayerButton, "menu_game");
    UI_SetOnClick(main_menu.BattleNetButton, "menu_online");
    UI_SetOnClick(main_menu.LocalAreaNetworkButton, "menu_multiplayer");
    UI_SetOnClick(main_menu.OptionsButton, "menu_options");
    UI_SetOnClick(main_menu.CreditsButton, "menu_credits");
    UI_SetOnClick(main_menu.ExitButton, "menu_quit");
    /* EditionButton exists in Blizzard's native MainMenu FDF but is optional
     * for reduced/test FDFs, so bind it without making generated-load success
     * depend on the frame being present. */
    edition_button = UI_FindChildFrame(main_menu.MainMenuFrame, "EditionButton");
    if (edition_button) UI_SetOnClick(edition_button, "menu_edition");

    /* Some Reign of Chaos data sets omit Blizzard's EditionButton even when
     * the Frozen Throne assets are installed. Reuse the adjacent RealmButton
     * art as an edition switch in that case. */
    if (!edition_button && main_menu.SinglePlayerBackdrop && main_menu.SinglePlayerButton &&
        main_menu.RealmButton && mi.FS_IsArchiveMounted) {
        bool const expansion_available = mi.FS_IsArchiveMounted("War3x.mpq");
        if (expansion_available) {
            expansion_button = UI_CloneFrameTree(main_menu.RealmButton, main_menu.SinglePlayerBackdrop);
            if (expansion_button) {
                strlcpy(expansion_button->Name, "OpenWorkWorkExpansionButton", sizeof(expansion_button->Name));
                UI_SetOnClick(expansion_button, "menu_edition");
                UI_SetPoint(expansion_button, FRAMEPOINT_TOPRIGHT,
                            main_menu.SinglePlayerBackdrop, FRAMEPOINT_TOPRIGHT, -0.012f, -0.0165f);
                UI_SetSize(main_menu.SinglePlayerButton, 0.149f, main_menu.SinglePlayerButton->Height);
                UI_SetPoint(main_menu.SinglePlayerButton, FRAMEPOINT_TOPRIGHT,
                            expansion_button, FRAMEPOINT_TOPLEFT, 0.001f, 0.0f);
            } else {
                fprintf(stderr, "MainMenu: could not clone RealmButton for expansion switch\n");
            }
        }
    }
    MainMenu_InitQuitDialog();

    /* Realm select buttons */
    if (main_menu.RealmSelect) {
        UI_SetOnClick(main_menu.RealmSelectOKButton, "menu_main");
        UI_SetOnClick(main_menu.RealmSelectCancelButton, "menu_main");
    }
}

static void MainMenu_Init(void) {
    mi.Printf("MainMenu_Init\n");
    edition_button = NULL;
    expansion_button = NULL;
    MainMenu_InitFrames();
    MainMenu_ShowMainPanel();
}

static void MainMenu_Shutdown(void) {
    if (expansion_button) UI_FreeFrameTree(expansion_button);
    expansion_button = NULL;
    edition_button = NULL;
}

static void MainMenu_ApplyEdition(bool expansion) {
    handle_t data = NULL;
    int size;

    mi.Cvar_Set("fs_expansion", expansion ? "1" : "0");
    if (!expansion) return;

    size = mi.FS_ReadFile("UI\\CampaignStrings_exp.txt", &data);
    if (data) mi.FS_FreeFile(data);
    if (size > 0) return;

    mi.Cvar_Set("fs_expansion", "0");
    mi.Printf("The Frozen Throne data is unavailable.\n");
}

/* Restart only after both authored Death layers have reached their final pose. */
static void MainMenu_FinishEditionSwitch(void) {
    cstring_t expansion = mi.Cvar_String("fs_expansion", "0");

    MainMenu_ApplyEdition(!(expansion && atoi(expansion) != 0));
    mi.Cmd_ExecuteText("menu_restart\n");
}

static void MainMenu_Refresh(int msec) {
    (void)msec;
    MainMenu_RefreshUpdate();
}

static void MainMenu_Draw(void) {
    frameDef_t const *roots[2];
    uint32_t num_roots = 0;


    if (main_menu.MainMenuFrame) {
        roots[num_roots++] = main_menu.MainMenuFrame;
    }
    if (UI_DialogWar3Visible(&main_dialog)) {
        roots[num_roots++] = main_dialog.modal;
    }
    if (num_roots > 0) {
        UI_DrawFrames(roots, num_roots);
    }
}

static void MainMenu_KeyEvent(int key, bool down) {
    /* Handle key presses */
    (void)key;
    (void)down;
}

void MainMenu_BeginEditionSwitch(void) {
    if (!main_menu.MainMenuFrame) return;
    UI_DialogWar3Hide(&main_dialog);
    M_TransitionToAction(MainMenu_FinishEditionSwitch);
}

void MainMenu_ShowMainPanel(void) {
    UI_DialogWar3Hide(&main_dialog);
    if (main_menu.MainMenuFrame) {
        UI_SetHidden(main_menu.MainMenuFrame, false);
    }
    if (main_menu.RealmSelect) {
        UI_SetHidden(main_menu.RealmSelect, true);
    }
    if (main_menu.ControlLayer) {
        UI_SetHidden(main_menu.ControlLayer, false);
    }
    if (main_menu.WarCraftIIILogo) {
        UI_SetHidden(main_menu.WarCraftIIILogo, false);
    }
}

void MainMenu_ShowRealmSelect(void) {
    UI_DialogWar3Hide(&main_dialog);
    if (main_menu.RealmSelect) {
        UI_SetHidden(main_menu.RealmSelect, false);
    }
    if (main_menu.ControlLayer) {
        UI_SetHidden(main_menu.ControlLayer, true);
    }
    if (main_menu.WarCraftIIILogo) {
        UI_SetHidden(main_menu.WarCraftIIILogo, true);
    }
}

void MainMenu_ShowQuitConfirm(void) {
    MainMenu_ShowQuitDialog();
}

/* A host that refused a rejoin says why (client "cl_reject_reason"); the box shows that once instead. */
void MainMenu_ShowDisconnected(void) {
    char reason[256];
    uiDialogWar3Config_t config = {
        .message = "You were disconnected from the game.",
        .icon = UI_DIALOG_WAR3_ICON_MESSAGE,
        .buttons = UI_DIALOG_WAR3_BUTTONS_OK,
        .ok_command = "menu_main",
    };

    snprintf(reason, sizeof(reason), "%s", mi.Cvar_String("cl_reject_reason", ""));
    if (reason[0]) {
        config.message = reason;
        mi.Cvar_Set("cl_reject_reason", "");
    }

    if (main_menu.RealmSelect) {
        UI_SetHidden(main_menu.RealmSelect, true);
    }
    if (main_menu.ControlLayer) {
        UI_SetHidden(main_menu.ControlLayer, false);
    }
    if (main_menu.WarCraftIIILogo) {
        UI_SetHidden(main_menu.WarCraftIIILogo, false);
    }
    UI_DialogWar3Show(&main_dialog, &config);
    main_dialog_kind = MAIN_DIALOG_MESSAGE;
}

uiScreen_t mainMenuScreen = {
    .name = "main",
    .left = main_lft,
    .glue = { .panel = UI_GLUE_MAIN_MENU },
    .load = MainMenu_LoadScreen,
    .init = MainMenu_Init,
    .shutdown = MainMenu_Shutdown,
    .refresh = MainMenu_Refresh,
    .draw = MainMenu_Draw,
    .key_event = MainMenu_KeyEvent,
};
