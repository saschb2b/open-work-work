/*
 * hud_menu_gameplay.c — the in-game Options dialog's Gameplay page (Esc, Options), with the main menu's rows
 * (docs/gameplay-and-sound-options.md#in-game-options).
 *
 * EscMenuOptionsPanel.fdf's GameplayPanel has the Game Speed slider, the two scroll sliders, Disable Mouse Scroll, four
 * checkboxes (Enhanced Tooltips, Subgroup order, Formation toggle, Health Bars) and two read-only rows (Custom
 * Keyboard Shortcuts, Difficulty). Each live control names the client cvar it edits and how (local_cvar_slider,
 * local_cvar_checkbox, docs/architecture/client-windows.md), from the table both Options screens share
 * (common/options_controls.h). Rows with nothing behind them are hidden, and the rows below take their places
 * (UI_TakePlace). A window resolves an anchor only to a frame it wrote before, so what hangs below a copy is copied
 * after it: Automatically Save Replays is a copy of Health Bars, Custom Keyboard Shortcuts and Difficulty copies of
 * themselves below that, and the client's popup rows (gameplay_rows) copies of Difficulty's label and the Shadows popup
 * below it.
 */
#include "hud_local.h"
#include "common/video_options.h"
#include "common/options_controls.h"

/* The control's action: the cvar it edits, with the values the client stores (docs/architecture/client-windows.md). */
void UI_SetGameMenuOptionsControl(frameDef_t *frame, optionsControl_t const *row) {
    if (!frame) {
        fprintf(stderr, "WC3 menu: no control for the Options setting %s\n", row->cvar);
        return;
    }
    if (row->kind == OPT_SPEED)
        UI_SetOnClick(frame, UI_WINDOW_CVAR_SLIDER_PREFIX "%s 0:%g 1:%g", row->cvar, OPTIONS_SCROLL_SLOW, OPTIONS_SCROLL_FAST);
    else
        UI_SetOnClick(frame, UI_WINDOW_CVAR_CHECKBOX_PREFIX "%s%s", row->cvar, row->kind == OPT_UNCHECK ? " 1 0" : "");
    UI_SetEnabled(frame, true);
}

/* A copy of `source` on the page, in `slot`'s place with its anchors on `from` moved to `to`. */
static frameDef_t *EscGameplayCopy(EscMenuOptionsPanel_t *o, frameDef_t const *source, frameDef_t const *slot,
                                   frameDef_t const *from, frameDef_t const *to) {
    frameDef_t *copy = source ? UI_CloneFrameTree(source, o->GameplayPanel) : NULL;
    if (!copy) {
        fprintf(stderr, "WC3 menu: could not copy %s for the Gameplay page\n", source ? source->Name : "a frame");
        return NULL;
    }
    UI_TakePlace(copy, slot, from, to);
    return copy;
}

/* Enhanced Tooltips, Subgroup order, the Formation toggle and Health Bars in their own places, Automatically Save
 * Replays below Health Bars, then Custom Keyboard Shortcuts and Difficulty in their own places below: the copies then
 * stand for the originals (o->CustomKeysValue, o->DifficultyLabel) so the player's value and the popup rows follow. */
static void EscGameplayCheckBoxes(EscMenuOptionsPanel_t *o) {
    frameDef_t *box, *text, *keys, *kval, *label, *value;
    if (!o->TooltipsCheckBox || !o->SubgroupCheckBox || !o->FormationToggleCheckBox || !o->HealthBarsCheckBox ||
        !o->HealthBarsLabel ||
        !o->CustomKeysLabel || !o->CustomKeysValue || !o->DifficultyLabel || !o->DifficultyValue) {
        fprintf(stderr, "WC3 menu: GameplayPanel has no checkbox rows to place Automatically Save Replays among\n");
        return;
    }
    UI_SetGameMenuOptionsControl(o->TooltipsCheckBox, &options_controls[OPTC_TOOLTIPS]);
    UI_SetGameMenuOptionsControl(o->SubgroupCheckBox, &options_controls[OPTC_SUBGROUP_ORDER]);
    UI_SetGameMenuOptionsControl(o->FormationToggleCheckBox, &options_controls[OPTC_FORMATION_TOGGLE]);
    UI_SetGameMenuOptionsControl(o->HealthBarsCheckBox, &options_controls[OPTC_HEALTH_BARS]);
    if (!(box = EscGameplayCopy(o, o->HealthBarsCheckBox, o->HealthBarsCheckBox, o->FormationToggleCheckBox, o->HealthBarsCheckBox)) ||
        !(text = EscGameplayCopy(o, o->HealthBarsLabel, o->HealthBarsLabel, o->HealthBarsCheckBox, box)) ||
        !(keys = EscGameplayCopy(o, o->CustomKeysLabel, o->CustomKeysLabel, o->HealthBarsCheckBox, box)) ||
        !(kval = EscGameplayCopy(o, o->CustomKeysValue, o->CustomKeysValue, o->CustomKeysLabel, keys)) ||
        !(label = EscGameplayCopy(o, o->DifficultyLabel, o->DifficultyLabel, o->CustomKeysLabel, keys)) ||
        !(value = EscGameplayCopy(o, o->DifficultyValue, o->DifficultyValue, o->DifficultyLabel, label)))
        return;
    UI_SetGameMenuOptionsControl(box, &options_controls[OPTC_AUTOSAVE_REPLAYS]);
    UI_SetText(text, "%s", UI_GetString(options_controls[OPTC_AUTOSAVE_REPLAYS].label));
    UI_SetHidden(o->CustomKeysLabel, true), UI_SetHidden(o->CustomKeysValue, true);
    UI_SetHidden(o->DifficultyLabel, true), UI_SetHidden(o->DifficultyValue, true);
    o->CustomKeysLabel = keys, o->CustomKeysValue = kval, o->DifficultyLabel = label, o->DifficultyValue = value;
}

/* The read-only Custom Keyboard Shortcuts row: the option as this player's map loaded with it (g_custom_keys.c). */
void UI_ShowGameMenuCustomKeys(EscMenuOptionsPanel_t *o, gameClient_t const *client) {
    if (o->CustomKeysValue) UI_SetText(o->CustomKeysValue, "%s", UI_GetString(G_CustomKeysOn(client) ? "ON" : "OFF"));
}

/* The read-only Difficulty row, at each open: the map is known only after the HUD loads (G_LoadMap). 1.29.2 shows none
 * in a melee game (issue #706); a campaign mission's shows the difficulty it plays at (GetGameDifficulty). The first
 * popup row takes its place where it is hidden, since a window resolves no anchor on a hidden frame. */
void UI_ShowGameMenuDifficulty(EscMenuOptionsPanel_t *o) {
    static cstring_t const names[] = { "EASY", "NORMAL", "HARD", "INSANE" }; /* GlobalStrings, by gamedifficulty */
    /* Measured: a mission from 1.29.2's Campaign screen shows it (#706). TODO: a campaign map loaded directly, retail's
     * -loadfile, shows none; the game cannot tell our direct `map` from the Campaign screen's yet (#1014). */
    bool const shown = G_IsCampaignMapPath(level.map_path);
    frameDef_t *row = o->GameplayPanel ? UI_FindChildFrame(o->GameplayPanel, "EscOptionsGameplayRow0Label") : NULL;
    if (!o->DifficultyLabel || !o->DifficultyValue || !o->CustomKeysLabel) return;
    UI_SetHidden(o->DifficultyLabel, !shown), UI_SetHidden(o->DifficultyValue, !shown);
    if (shown) UI_SetText(o->DifficultyValue, "%s", UI_GetString(names[MIN(level.setup.difficulty, 3u)]));
    if (row)
        UI_SetPoint(row, FRAMEPOINT_TOPLEFT, shown ? o->DifficultyLabel : o->CustomKeysLabel, FRAMEPOINT_BOTTOMLEFT, 0.0f, -0.015f);
}

/* Gameplay page, once per load of the Esc FDF (UI_LoadHudMenu). gameplay_rows (HUD Layout, Player Colors), the
 * client's popups, go below Difficulty: each a copy of DifficultyLabel and of EscOptionsShadowsMenu (race-themed art),
 * made before UI_ConfigureGameMenuVideo places that popup, hanging one step below the row above it. */
void UI_ConfigureGameMenuGameplay(EscMenuOptionsPanel_t *o) {
    frameDef_t *above;
    UI_SetEnabled(o->GameSpeedSlider, false); /* the game's speed: a server setting, not a client cvar */
    UI_SetGameMenuOptionsControl(o->MouseScrollSlider, &options_controls[OPTC_MOUSE_SCROLL]);
    UI_SetGameMenuOptionsControl(o->MouseScrollDisable, &options_controls[OPTC_EDGE_SCROLL]);
    UI_SetGameMenuOptionsControl(o->KeyScrollSlider, &options_controls[OPTC_KEY_SCROLL]);
    EscGameplayCheckBoxes(o);
    hud.options_gameplay_rows = 0;
    if (!o->GameplayPanel || !(above = o->DifficultyLabel) || !o->EscOptionsShadowsMenu) return;
    FOR_LOOP(i, GAMEPLAY_ROW_COUNT) {
        frameDef_t *label = UI_CloneFrameTree(o->DifficultyLabel, o->GameplayPanel);
        frameDef_t *popup = UI_CloneFrameTree(o->EscOptionsShadowsMenu, o->GameplayPanel);
        if (!label || !popup) {
            fprintf(stderr, "WC3 menu: could not copy DifficultyLabel and EscOptionsShadowsMenu for %s\n", gameplay_rows[i].cvar);
            return;
        }
        snprintf(label->Name, sizeof(label->Name), "EscOptionsGameplayRow%uLabel", (unsigned)i);
        snprintf(popup->Name, sizeof(popup->Name), "EscOptionsGameplayRow%uMenu", (unsigned)i);
        memset(&label->Points, 0, sizeof(label->Points));
        memset(&popup->Points, 0, sizeof(popup->Points));
        UI_SetPoint(label, FRAMEPOINT_TOPLEFT, above, FRAMEPOINT_BOTTOMLEFT, 0.0f, -0.015f);
        UI_SetPoint(popup, FRAMEPOINT_LEFT, label, FRAMEPOINT_LEFT, 0.0785f, 0.0f);
        UI_SetGameMenuOptionsRow(label, popup, &gameplay_rows[i]);
        above = label, hud.options_gameplay_rows++;
    }
}
