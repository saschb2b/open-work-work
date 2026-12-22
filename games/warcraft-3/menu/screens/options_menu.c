/*
 * ui/screens/options_menu.c — Main-menu options screen controller.
 */

#include <stdlib.h>
#include <math.h>

#include "common/video_modes.h"
#include "../menu_local.h"
#include "../menu_screen.h"
#include "options_local.h"

#ifndef SDLK_RETURN
#define SDLK_RETURN 13
#endif
#ifndef SDLK_KP_ENTER
#define SDLK_KP_ENTER 1073741912
#endif

#define OPTIONS_ARRAY_COUNT(ARRAY) (sizeof(ARRAY) / sizeof((ARRAY)[0]))
#define OPTIONS_GAME_PORT_MIN 1024
#define OPTIONS_GAME_PORT_MAX 49151

typedef enum {
    OPTIONS_PANEL_GAMEPLAY,
    OPTIONS_PANEL_VIDEO,
    OPTIONS_PANEL_GRAPHICS,
    OPTIONS_PANEL_SOUND,
    OPTIONS_PANEL_INTERFACE,
    OPTIONS_PANEL_HOTKEYS,
    OPTIONS_PANEL_MULTIPLAYER,
} optionsPanel_t;

static cstring_t const opts_lft[] = {
    "GameplayPanel",
    "VideoPanel",
    "SoundPanel",
    "GraphicsPanel",
    "InterfacePanel",
    "HotkeysPanel",
    "MultiplayerPanel",
    NULL,
};

static OptionsMenu_t options_menu;
static optionsPanel_t current_panel = OPTIONS_PANEL_GAMEPLAY;

static bool OptionsMenu_LoadScreen(void) {
    return OptionsMenu_Load(&options_menu);
}

static void OptionsMenu_SetHidden(frameDef_t *frame, bool hidden) {
    if (frame) {
        UI_SetHidden(frame, hidden);
    }
}

static frameDef_t *OptionsMenu_EnsureEditText(frameDef_t *edit, cstring_t name) {
    frameDef_t *text;
    frameDef_t const *template;

    if (!edit || !name || !*name) {
        return NULL;
    }
    if (!edit->Edit.TextFrame[0]) {
        snprintf(edit->Edit.TextFrame, sizeof(edit->Edit.TextFrame), "%s", name);
    }
    text = UI_FindChildFrame(edit, edit->Edit.TextFrame);
    if (text) {
        return text;
    }

    text = UI_Spawn(FT_TEXT, edit);
    if (!text) {
        return NULL;
    }
    snprintf(text->Name, sizeof(text->Name), "%s", edit->Edit.TextFrame);
    template = UI_FindFrame("StandardEditBoxTextTemplate");
    if (template) {
        text->DecorateFileNames = template->DecorateFileNames;
        text->Width = template->Width;
        text->Height = template->Height;
        text->Font = template->Font;
    }
    text->Font.Justification.Horizontal = FONT_JUSTIFYLEFT;
    text->Font.Justification.Vertical = FONT_JUSTIFYMIDDLE;
    return text;
}

static cstring_t OptionsMenu_EditText(frameDef_t *edit) {
    frameDef_t *text = edit ? UI_FindChildFrame(edit, edit->Edit.TextFrame) : NULL;
    return text && text->Text ? text->Text : "";
}

static void OptionsMenu_SetEditText(frameDef_t *edit, cstring_t text) {
    frameDef_t *text_frame = OptionsMenu_EnsureEditText(edit, "GamePortEditBoxText");

    if (text_frame) {
        UI_SetText(text_frame, "%s", text ? text : "");
    }
}

static frameDef_t *OptionsMenu_PopupTitleText(frameDef_t *popup) {
    frameDef_t *title;
    frameDef_t *text;

    if (!popup) {
        return NULL;
    }
    title = UI_FindChildFrame(popup, popup->Popup.TitleFrame);
    text = title ? UI_FindChildFrame(title, "StandardPopupMenuTitleTextTemplate") : NULL;
    if (!text) {
        text = title ? UI_FindChildFrame(title, "CampaignPopupMenuTitleTextTemplate") : NULL;
    }
    return text ? text : title;
}

static void OptionsMenu_SetPopupTitle(frameDef_t *popup, cstring_t text) {
    frameDef_t *title = OptionsMenu_PopupTitleText(popup);

    if (title) {
        UI_SetText(title, "%s", text ? text : "");
    }
}

void OptionsMenu_SetPopupItems(frameDef_t *popup, frameDef_t *menu, optionsMenuItem_t const *items, uint32_t count,
                               uint32_t selected) {
    if (!menu || !items || !count) {
        return;
    }
    UI_MenuClearItems(menu);
    FOR_LOOP(i, count) {
        UI_MenuAddItem(menu, UI_GetString(items[i].text), items[i].value);
    }
    UI_SetHidden(menu, true);
    if (selected >= count) {
        selected = 0;
    }
    OptionsMenu_SetPopupTitle(popup, UI_GetString(items[selected].text));
}

static int OptionsMenu_CvarInteger(cstring_t name, int fallback) {
    cstring_t value = mi.Cvar_String(name, NULL);

    return value && *value ? atoi(value) : fallback;
}

void OptionsMenu_SetCheckBox(frameDef_t *frame, bool checked) {
    if (!frame) return;
    frame->CheckBox.Checked = checked;
    if (checked) frame->ui_flags |= UIFLAG_CHECKED;
    else frame->ui_flags &= ~UIFLAG_CHECKED;
}

static uint32_t OptionsMenu_CvarSelection(cstring_t name, uint32_t fallback, uint32_t count) {
    int value = OptionsMenu_CvarInteger(name, (int)fallback);

    if (value < 0 || value >= (int)count) {
        return fallback < count ? fallback : 0;
    }
    return (uint32_t)value;
}

/* The item whose value the cvar holds; `fallback` when it holds none of them (a value set from the console). */
uint32_t OptionsMenu_ItemOf(cstring_t name, optionsMenuItem_t const *items, uint32_t count, uint32_t fallback) {
    int const value = OptionsMenu_CvarInteger(name, items[fallback].value);
    FOR_LOOP(i, count) if (items[i].value == value) return i;
    return fallback;
}

void OptionsMenu_SetPopupCvar(frameDef_t *menu, cstring_t name) {
    if (menu) {
        UI_SetOnClick(menu, "seta %s %%u", name);
    }
}

static void OptionsMenu_InitGamePortEditBox(void) {
    cstring_t port = mi.Cvar_String("game_port", "");

    if (options_menu.GamePortEditBox) {
        options_menu.GamePortEditBox->Edit.MaxChars = 5;
    }
    OptionsMenu_SetEditText(options_menu.GamePortEditBox, port);
}

static void OptionsMenu_ApplyGamePort(void) {
    cstring_t text = OptionsMenu_EditText(options_menu.GamePortEditBox);
    int port = text && *text ? atoi(text) : 0;
    char command[64];

    if (port < OPTIONS_GAME_PORT_MIN || port > OPTIONS_GAME_PORT_MAX) {
        OptionsMenu_InitGamePortEditBox();
        return;
    }
    snprintf(command, sizeof(command), "seta game_port %d\n", port);
    if (mi.Cmd_ExecuteText) {
        mi.Cmd_ExecuteText(command);
    }
}

static void OptionsMenu_InitVideoMenus(void) {
#ifndef __ANDROID__
    uint32_t selected;
#endif
    char current_resolution[32];

    if (options_menu.ResolutionPopupMenuMenu) {
        UI_MenuClearItems(options_menu.ResolutionPopupMenuMenu);
#ifdef __ANDROID__
        static int const scales[] = {100, 75, 67};
        int scale = OptionsMenu_CvarInteger("r_render_scale", 100);
        if (scale != 75 && scale != 67) scale = 100;
        FOR_LOOP(i, OPTIONS_ARRAY_COUNT(scales)) {
            char text[32];
            snprintf(text, sizeof(text), "%d%%", scales[i]);
            UI_MenuAddItem(options_menu.ResolutionPopupMenuMenu, text, scales[i]);
        }
        snprintf(current_resolution, sizeof(current_resolution), "%d%%", scale);
        if (options_menu.ResolutionLabel) UI_SetText(options_menu.ResolutionLabel, "Render scale");
#else
        /* "Display:" (the FDF's "Resolution:" menu, relabelled with its colon): a window of each fixed size, then Borderless, fullscreen at
         * the desktop's size without a frame (menu_video_mode, menu_main.c). Fixed-size rows keep their persisted
         * vid_mode indices; Borderless is appended so it renumbers no config. */
        FOR_LOOP(i, video_mode_count()) {
            char text[32];
            snprintf(text, sizeof(text), "%ux%u window", (unsigned)video_modes[i].width, (unsigned)video_modes[i].height);
            UI_MenuAddItem(options_menu.ResolutionPopupMenuMenu, text, (int32_t)i);
        }
        UI_MenuAddItem(options_menu.ResolutionPopupMenuMenu, "Borderless", (int32_t)video_mode_count());
        selected = OptionsMenu_CvarSelection("vid_mode", BZ_VIDEO_MODE_DEFAULT, video_mode_count());
        if (OptionsMenu_CvarInteger("vid_native", 0) && OptionsMenu_CvarInteger("vid_fullscreen", 0))
            snprintf(current_resolution, sizeof(current_resolution), "Borderless");
        else if (OptionsMenu_CvarInteger("vid_native", 0)) /* set from the console: a window of the desktop's size */
            snprintf(current_resolution, sizeof(current_resolution), "Desktop window");
        else
            snprintf(current_resolution, sizeof(current_resolution), "%ux%u %s", (unsigned)video_modes[selected].width,
                     (unsigned)video_modes[selected].height,
                     OptionsMenu_CvarInteger("vid_fullscreen", 0) ? "fullscreen" : "window");
        if (options_menu.ResolutionLabel) UI_SetText(options_menu.ResolutionLabel, "Display:");
#endif
        OptionsMenu_SetPopupTitle(options_menu.ResolutionMenu, current_resolution);
        UI_SetHidden(options_menu.ResolutionPopupMenuMenu, true);
#ifdef __ANDROID__
        UI_SetOnClick(options_menu.ResolutionPopupMenuMenu, "menu_render_scale");
#else
        UI_SetOnClick(options_menu.ResolutionPopupMenuMenu, "menu_video_mode");
#endif
    }

    OptionsMenu_InitRows(&options_menu);
}

static void OptionsMenu_InitPopupMenus(void) {
    OptionsMenu_InitGamePortEditBox();
    OptionsMenu_InitVideoMenus();
    OptionsMenu_InitPages(&options_menu);
    OptionsMenu_InitSound(&options_menu);
    OptionsMenu_InitHotkeys(&options_menu);
}

/* The Hotkeys page opens from Gameplay and has no tab, so its OK and Cancel lead back there (it writes every change at
 * once); every other page's apply the options or leave them. */
static void OptionsMenu_SetPanel(optionsPanel_t panel) {
    bool const hotkeys = panel == OPTIONS_PANEL_HOTKEYS;
    current_panel = panel;
    UI_SetOnClick(options_menu.OKButton, hotkeys ? "menu_options_gameplay" : "menu_options_apply");
    UI_SetOnClick(options_menu.CancelButton, hotkeys ? "menu_options_gameplay" : "menu_main");

    OptionsMenu_SetHidden(options_menu.GameplayPanel, panel != OPTIONS_PANEL_GAMEPLAY);
    OptionsMenu_SetHidden(options_menu.VideoPanel, panel != OPTIONS_PANEL_VIDEO);
    OptionsMenu_SetHidden(options_menu.SoundPanel, panel != OPTIONS_PANEL_SOUND);
    OptionsMenu_SetHidden(UI_FindFrame("GraphicsPanel"), panel != OPTIONS_PANEL_GRAPHICS);
    OptionsMenu_SetHidden(UI_FindFrame("InterfacePanel"), panel != OPTIONS_PANEL_INTERFACE);
    OptionsMenu_SetHidden(UI_FindFrame("HotkeysPanel"), panel != OPTIONS_PANEL_HOTKEYS);
    OptionsMenu_SetHidden(UI_FindFrame("MultiplayerPanel"), panel != OPTIONS_PANEL_MULTIPLAYER);
}

static void OptionsMenu_Init(void) {
    mi.Printf("OptionsMenu_Init\n");
    current_panel = OPTIONS_PANEL_GAMEPLAY;

    UI_SetOnClick(options_menu.GameplayButton, "menu_options_gameplay");
    UI_SetOnClick(options_menu.VideoButton, "menu_video");
    UI_SetOnClick(options_menu.SoundButton, "menu_options_sound");
    UI_SetOnClick(options_menu.ConfirmOKButton, "menu_main");
    UI_SetOnClick(options_menu.ConfirmCancelButton, "menu_options");

    OptionsMenu_InitPopupMenus();
    OptionsMenu_SetHidden(options_menu.OptionsConfirmDialog, true);
    OptionsMenu_SetPanel(current_panel);
}

static void OptionsMenu_Shutdown(void) {
}

static void OptionsMenu_Refresh(int msec) {
    (void)msec;
    OptionsMenu_RefreshPages();
    OptionsMenu_RefreshSound(&options_menu);
    OptionsMenu_RefreshGamma(&options_menu);
}

static void OptionsMenu_Draw(void) {
    if (options_menu.OptionsMenu) {
        UI_DrawFrame(options_menu.OptionsMenu);
    }
}

static void OptionsMenu_KeyEvent(int key, bool down) {
    if (!down) {
        return;
    }
    if (current_panel == OPTIONS_PANEL_HOTKEYS && OptionsMenu_HotkeysKey(key)) return;
    if ((key == SDLK_RETURN || key == SDLK_KP_ENTER) &&
        UI_EditHasFocus(options_menu.GamePortEditBox)) {
        OptionsMenu_ApplyGamePort();
        UI_ClearEditFocus();
    }
}

void OptionsMenu_ShowGameplay(void) {
    OptionsMenu_SetPanel(OPTIONS_PANEL_GAMEPLAY);
}

void OptionsMenu_ShowVideo(void) {
    OptionsMenu_SetPanel(OPTIONS_PANEL_VIDEO);
}

void OptionsMenu_ShowSound(void) {
    OptionsMenu_SetPanel(OPTIONS_PANEL_SOUND);
}

void OptionsMenu_ShowGraphics(void) {
    OptionsMenu_SetPanel(OPTIONS_PANEL_GRAPHICS);
}

void OptionsMenu_ShowInterface(void) {
    OptionsMenu_SetPanel(OPTIONS_PANEL_INTERFACE);
}

/* menu_options_interface: the page of the client's Gameplay popups (gameplay_rows, issue #1214); glue page 4 gives it
 * its own transition, as page 3 does Graphics and 5 Hotkeys. It lives here because menu_main.c is at its size limit. */
void M_ShowOptionsInterface(void) {
    UI_RequestScreen(&optionsMenuScreen, (glueDest_t){ .panel = UI_GLUE_OPTIONS, .tab = 1, .page = 4, .right = UI_GLUE_OPTIONS_TALL }, OptionsMenu_ShowInterface);
}

static void OptionsMenu_ShowMultiplayer(void) { OptionsMenu_SetPanel(OPTIONS_PANEL_MULTIPLAYER); }

/* menu_options_multiplayer: what allies see of each other's plans (common/multiplayer_options.h), glue page 6. */
void M_ShowOptionsMultiplayer(void) {
    UI_RequestScreen(&optionsMenuScreen, (glueDest_t){ .panel = UI_GLUE_OPTIONS, .tab = 1, .page = 6, .right = UI_GLUE_OPTIONS_TALL }, OptionsMenu_ShowMultiplayer);
}

void OptionsMenu_ShowHotkeys(void) {
    OptionsMenu_SetPanel(OPTIONS_PANEL_HOTKEYS);
    OptionsMenu_OpenHotkeys();
}

/* menu_options_hotkeys: the Hotkeys page, glue page 5, from the Gameplay page's Hotkeys button (options_hotkeys.c). */
void M_ShowOptionsHotkeys(void) {
    UI_RequestScreen(&optionsMenuScreen, (glueDest_t){ .panel = UI_GLUE_OPTIONS, .tab = 1, .page = 5, .right = UI_GLUE_OPTIONS_TALL }, OptionsMenu_ShowHotkeys);
}

void OptionsMenu_ShowKeys(void) {
    OptionsMenu_SetPanel(OPTIONS_PANEL_GAMEPLAY);
}

void OptionsMenu_Apply(void) {
    OptionsMenu_ApplyGamePort();
    if (mi.Cmd_ExecuteText) {
#ifdef __ANDROID__
        mi.Cmd_ExecuteText("writeconfig\n");
#else
        mi.Cmd_ExecuteText("vid_apply\nwriteconfig\n");
#endif
    }
}

uiScreen_t optionsMenuScreen = {
    .name = "options",
    .left = opts_lft,
    .glue = { .panel = UI_GLUE_OPTIONS, .tab = 1, .right = UI_GLUE_OPTIONS_TALL },
    .load = OptionsMenu_LoadScreen,
    .init = OptionsMenu_Init,
    .shutdown = OptionsMenu_Shutdown,
    .refresh = OptionsMenu_Refresh,
    .draw = OptionsMenu_Draw,
    .key_event = OptionsMenu_KeyEvent,
};
