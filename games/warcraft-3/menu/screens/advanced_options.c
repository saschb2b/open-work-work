/*
 * advanced_options.c -- Warcraft III's Advanced Options (AdvancedOptionsPane.fdf) on the single-player custom game
 * (Skirmish.fdf) and the LAN and Internet create screens (LocalMultiplayerCreate.fdf). There is one pane: each screen
 * moves it into its own AdvancedOptionsPaneContainer when it opens. The host's choice is one word of 1.29.2 map flags
 * (common/game_options.h), published to the lobby with `lobby_options` (game_setup.c) and played by the game as
 * IsMapFlagSet sees it (game/g_game_options.c). docs/games/warcraft-3/lobby-options.md has the measured bits.
 */
#include "../menu_local.h"
#include "../menu_screen.h"
#include "../generated/advanced_options_pane.h"
#include "../generated/advanced_options_display.h"
#include "common/game_options.h"

/* The pane and the options it shows. options lives for the process: leaving and reopening a create screen keeps the
 * host's last choice (TODO: whether 1.29.2 keeps it between games is not measured). */
static struct {
    AdvancedOptionsPane_t pane;
    frameDef_t *join;  /* Join In Progress, Open Work Work's own checkbox (AdvancedOptions_AddJoin) */
    uint32_t options;
    bool multiplayer; /* the screen it was last bound to: single player disables Random Races and Observers */
} adv = { .options = WC3_GAME_OPTIONS_DEFAULT };

#define ADV_JOIN WC3_OPT_CHECKS // menu_advanced_check index of Join In Progress, after the pane's five checkboxes

/* Join In Progress (issue #557, beyond 1.29.2): people may join the running LAN game as observers. It belongs to the
 * Observers popup, so it sits right under it, a copy of the Random Hero row with Visibility moved down one row, and it
 * is greyed out unless the popup says Full Observers: a late referee would get a referee's pause from nobody's choice
 * (the game-design skill's dependent-control call, docs/games/warcraft-3/observers.md). The pane may be loaded
 * again after the menu's resources were shut down; the copy is made once per load. */
static void AdvancedOptions_AddJoin(void) {
    frameDef_t *label;
    if ((adv.join = UI_FindChildFrame(adv.pane.AdvancedOptionsPane, "JoinInProgressCheckBox"))) return;
    label = UI_CloneFrameTree(adv.pane.RandomHeroLabel, adv.pane.AdvancedOptionsPane);
    adv.join = UI_CloneFrameTree(adv.pane.RandomHeroCheckBox, adv.pane.AdvancedOptionsPane);
    if (!label || !adv.join) {
        fprintf(stderr, "AdvancedOptions: cannot add Join In Progress to the pane\n");
        return;
    }
    strlcpy(label->Name, "JoinInProgressLabel", sizeof(label->Name));
    strlcpy(adv.join->Name, "JoinInProgressCheckBox", sizeof(adv.join->Name));
    UI_SetText(label, "Join In Progress:");
    UI_SetPoint(label, FRAMEPOINT_TOPLEFT, adv.pane.ObserversLabel, FRAMEPOINT_BOTTOMLEFT, 0.0f, -0.008f);
    UI_SetPoint(adv.pane.MapVisibilityLabel, FRAMEPOINT_TOPLEFT, label, FRAMEPOINT_BOTTOMLEFT, 0.0f, -0.008f);
    UI_SetPoint(adv.join, FRAMEPOINT_TOPRIGHT, adv.pane.ObserversMenu, FRAMEPOINT_BOTTOMRIGHT, 0.0f, -0.008f);
    UI_SetPoint(adv.pane.MapVisibilityMenu, FRAMEPOINT_TOPRIGHT, adv.join, FRAMEPOINT_BOTTOMRIGHT, 0.0f, -0.008f);
}

bool AdvancedOptions_Load(void) {
    bool const ok = AdvancedOptionsPane_Load(&adv.pane);
    if (ok) AdvancedOptions_AddJoin();
    return ok;
}

static bool AdvancedOptions_FullObservers(uint32_t bits) {
    return (bits & WC3_MAP_OBSERVER_MASK) == (WC3_MAP_OBSERVERS | WC3_MAP_OBSERVERS_ON_DEATH);
}

uint32_t AdvancedOptions_Bits(void) {
    uint32_t lan_only = WC3_MAP_OBSERVER_MASK | WC3_MAP_OBSERVERS_JOIN, bits;

    FOR_LOOP(i, WC3_OPT_CHECKS) if (wc3_option_checks[i].lan_only) lan_only |= wc3_option_checks[i].flags;
    bits = adv.multiplayer ? adv.options : adv.options & ~lan_only;
    return AdvancedOptions_FullObservers(bits) ? bits : bits & ~WC3_MAP_OBSERVERS_JOIN;
}

static frameDef_t *AdvancedOptions_CheckBox(uint32_t index) {
    frameDef_t *const boxes[WC3_OPT_CHECKS + 1] = {
        adv.pane.LockTeamsCheckBox,
        adv.pane.TeamsTogetherCheckBox,
        adv.pane.AdvSharedControlCheckBox,
        adv.pane.RandomRacesCheckBox,
        adv.pane.RandomHeroCheckBox,
        adv.join,
    };
    return index <= ADV_JOIN ? boxes[index] : NULL;
}

static uint32_t AdvancedOptions_CheckFlags(uint32_t index) {
    return index < WC3_OPT_CHECKS ? wc3_option_checks[index].flags : WC3_MAP_OBSERVERS_JOIN;
}

static void AdvancedOptions_ShowCheck(uint32_t index, uint32_t bits, bool enabled) {
    frameDef_t *box = AdvancedOptions_CheckBox(index);
    bool const on = (bits & AdvancedOptions_CheckFlags(index)) == AdvancedOptions_CheckFlags(index);
    if (!box) return;
    box->CheckBox.Checked = on;
    box->ui_flags = on ? box->ui_flags | UIFLAG_CHECKED : box->ui_flags & ~UIFLAG_CHECKED;
    UI_SetEnabled(box, enabled);
    UI_SetOnClick(box, "menu_advanced_check %u", (unsigned)index);
}

/* The editable popup titles and read-only lobby values use the same localized row names. */
static void AdvancedOptions_Rows(uint32_t bits, frameDef_t *observers, frameDef_t *visibility) {
    FOR_LOOP(i, sizeof(wc3_option_observers) / sizeof(*wc3_option_observers)) {
        if ((bits & WC3_MAP_OBSERVER_MASK) == wc3_option_observers[i].flags)
            UI_SetText(observers, "%s", UI_GetString(wc3_option_observers[i].key));
    }
    FOR_LOOP(i, sizeof(wc3_option_visibility) / sizeof(*wc3_option_visibility)) {
        if ((bits & WC3_MAP_FOG_MASK) == wc3_option_visibility[i].flags)
            UI_SetText(visibility, "%s", UI_GetString(wc3_option_visibility[i].key));
    }
}

/* The lobby shows the host's transmitted flags independently of the local create screen's checkboxes. */
void AdvancedOptions_Summary(AdvancedOptionsDisplay_t const *display, uint32_t bits) {
    uint32_t shown = WC3_MAP_OBSERVER_MASK | WC3_MAP_FOG_MASK;

    FOR_LOOP(i, WC3_OPT_CHECKS) shown |= wc3_option_checks[i].flags;
    /* 1.29.2 shows the summary only once an option it lists differs from a new game's (#1277: none with defaults,
     * there with Random Hero or without Lock Teams); it was always shown. */
    UI_SetHidden(display->AdvancedOptionsDisplay, (bits & shown) == WC3_GAME_OPTIONS_DEFAULT);
    FOR_LOOP(i, WC3_OPT_CHECKS) {
        wc3GameOptionCheck_t const *check = &wc3_option_checks[i];
        frameDef_t *value = UI_FindChildFrame(display->AdvancedOptionsDisplay, check->label);
        UI_SetText(value, "%s", UI_GetString((bits & check->flags) == check->flags ? "YES" : "NO"));
    }
    AdvancedOptions_Rows(bits, display->ObserversValue, display->MapVisibilityValue);
}

/* Shows the options in the controls. Single player's custom game disables Random Races and the Observers popup and
 * shows them off, as 1.29.2 does; the LAN and Internet create screens enable all seven, for every map (measured:
 * maps with fixed player settings keep them enabled, so no map flag locks an option). */
static void AdvancedOptions_Show(void) {
    uint32_t const bits = AdvancedOptions_Bits();

    FOR_LOOP(i, WC3_OPT_CHECKS) AdvancedOptions_ShowCheck(i, bits, adv.multiplayer || !wc3_option_checks[i].lan_only);
    AdvancedOptions_ShowCheck(ADV_JOIN, bits, adv.multiplayer && AdvancedOptions_FullObservers(bits));
    frameDef_t *obs = UI_PopupTitleTextFrame(adv.pane.ObserversMenu);
    AdvancedOptions_Rows(bits, obs, UI_PopupTitleTextFrame(adv.pane.MapVisibilityMenu));
    /* Full Observers and Referees give the lobby its observer rows (game_setup.c); Observers on Defeat is the game's. */
    UI_SetEnabled(adv.pane.ObserversMenu, adv.multiplayer);
    UI_SetEnabled(adv.pane.MapVisibilityMenu, true);
    UI_SetOnClick(adv.pane.ObserversPopupMenuMenu, "menu_advanced_observers");
    UI_SetOnClick(adv.pane.MapVisibilityPopupMenuMenu, "menu_advanced_visibility");
    UI_SetHidden(adv.pane.ObserversPopupMenuMenu, true);
    UI_SetHidden(adv.pane.MapVisibilityPopupMenuMenu, true);
}

/* Moves the one pane into a screen's container and shows the options for that kind of game. */
void AdvancedOptions_Bind(frameDef_t *container, bool multiplayer) {
    if (!adv.pane.AdvancedOptionsPane || !container) {
        fprintf(stderr, "AdvancedOptions_Bind: %s missing\n", container ? "AdvancedOptionsPane" : "container");
        return;
    }
    adv.multiplayer = multiplayer;
    UI_SetParent(adv.pane.AdvancedOptionsPane, container);
    UI_SetPoint(adv.pane.AdvancedOptionsPane, FRAMEPOINT_TOPLEFT, container, FRAMEPOINT_TOPLEFT, 0.0f, 0.0f);
    UI_SetPoint(adv.pane.AdvancedOptionsPane, FRAMEPOINT_BOTTOMRIGHT, container, FRAMEPOINT_BOTTOMRIGHT, 0.0f, 0.0f);
    AdvancedOptions_Show();
}

/* A checkbox was clicked (menu_advanced_check): it has already toggled itself. */
void AdvancedOptions_Check(uint32_t index) {
    frameDef_t const *box = AdvancedOptions_CheckBox(index);

    if (!box) {
        fprintf(stderr, "AdvancedOptions_Check: no checkbox %u\n", (unsigned)index);
        return;
    }
    adv.options = box->CheckBox.Checked ? adv.options | AdvancedOptions_CheckFlags(index) :
                                          adv.options & ~AdvancedOptions_CheckFlags(index);
}

/* An Observers popup row (menu_advanced_observers), in AdvancedOptionsPane.fdf's order. */
void AdvancedOptions_SetObservers(uint32_t row) {
    if (row >= sizeof(wc3_option_observers) / sizeof(*wc3_option_observers)) {
        fprintf(stderr, "AdvancedOptions_SetObservers: no row %u\n", (unsigned)row);
        return;
    }
    adv.options = (adv.options & ~WC3_MAP_OBSERVER_MASK) | wc3_option_observers[row].flags;
    /* Join In Progress follows the popup: greyed and off under anything but Full Observers, as Bits() publishes it */
    AdvancedOptions_ShowCheck(ADV_JOIN, AdvancedOptions_Bits(), adv.multiplayer && AdvancedOptions_FullObservers(adv.options));
}

/* A Visibility popup row (menu_advanced_visibility). */
void AdvancedOptions_SetVisibility(uint32_t row) {
    if (row >= sizeof(wc3_option_visibility) / sizeof(*wc3_option_visibility)) {
        fprintf(stderr, "AdvancedOptions_SetVisibility: no row %u\n", (unsigned)row);
        return;
    }
    adv.options = (adv.options & ~WC3_MAP_FOG_MASK) | wc3_option_visibility[row].flags;
}
