/*
 * hud_menu_sound.c — the in-game Options dialog's Sound page (Esc, Options), with the main menu's volume and Audio
 * Mode rows (docs/gameplay-and-sound-options.md#in-game-options).
 *
 * EscMenuOptionsPanel.fdf's SoundPanel stacks two "checkbox, label, slider below" rows and a column of 2002 driver
 * switches; six sliders that way would not fit the dialog. The page is instead a copy of VideoPanel, whose label rows
 * keep their FDF pitch: its four labels and three copies below them, the first where Gamma's label was. Each row's
 * control sits where the FDF puts a read-only value (ResolutionValue: right-aligned at a fixed distance from its
 * label's left edge), so the column lines up whatever the labels say. The main menu's checkboxes follow, copied from
 * SoundPanel (common/options_controls.h). A window resolves an anchor only to a frame it wrote before, so every control
 * is copied after the label it hangs from. Output Device is the main menu's alone: the server cannot list the client's
 * devices. The client sets each cvar (local_cvar_slider, _popup and _checkbox, docs/architecture/client-windows.md).
 */
#include "hud_local.h"
#include "common/sound_options.h"
#include "common/options_controls.h"

#define ESC_SOUND_PANEL "SoundRowsPanel" // frame name; the copy of VideoPanel shown as the Sound page
#define ESC_SOUND_ROWS (SOUND_VOLUME_COUNT + 1) // rows; the volume sliders and Audio Mode
#define BZ_ESC_SOUND_FRAMES 128 // frames; the most UI_CloneFrameTree copies, so the whole page is listed

/* VideoPanel's labels from the top, which the first rows take. */
static cstring_t const esc_sound_labels[] = { "ParticlesLabel", "LightsLabel", "ShadowsLabel", "OcclusionLabel" };

#define ESC_SOUND_LABELS (sizeof(esc_sound_labels) / sizeof(*esc_sound_labels)) // rows VideoPanel has labels for

static frameDef_t *EscSoundFind(frameDef_t *root, cstring_t name) { return root ? UI_FindChildFrame(root, name) : NULL; }

/* Hide every row the copy of VideoPanel brought along but the title and the labels the page uses. UI_LoadHudMenu makes
 * the page after the Video page has added rows of its own, so hiding retail's rows by name kept FPS Display and HDR
 * over the title and the labels (issue #3040). */
static void EscSoundClear(frameDef_t *panel) {
    frameDef_t const *tree[BZ_ESC_SOUND_FRAMES];
    uint32_t const count = UI_CollectFrameTree(panel, tree, BZ_ESC_SOUND_FRAMES);
    FOR_LOOP(i, count) if (tree[i]->Parent == panel) UI_SetHidden((frameDef_t *)tree[i], true);
    UI_SetHidden(EscSoundFind(panel, "VideoTitleText"), false);
    FOR_LOOP(i, ESC_SOUND_LABELS) UI_SetHidden(EscSoundFind(panel, esc_sound_labels[i]), false);
}

/* A copy of `source` under the page, put in `slot`'s place with its anchors on `from` moved to `to`. */
static frameDef_t *EscSoundCopy(frameDef_t *panel, frameDef_t const *source, frameDef_t const *slot,
                                frameDef_t const *from, frameDef_t const *to) {
    frameDef_t *copy = source ? UI_CloneFrameTree(source, panel) : NULL;
    if (!copy) {
        fprintf(stderr, "WC3 menu: could not copy %s for the Sound page\n", source ? source->Name : "a frame");
        return NULL;
    }
    UI_TakePlace(copy, slot, from, to);
    UI_SetHidden(copy, false);
    return copy;
}

/* The labels: VideoPanel's four, the first in Gamma's place, then copies one step apart as Lights is below Particles. */
static bool EscSoundLabels(frameDef_t *panel, frameDef_t **label) {
    frameDef_t *top = EscSoundFind(panel, esc_sound_labels[0]), *step = EscSoundFind(panel, esc_sound_labels[1]);
    FOR_LOOP(r, ESC_SOUND_ROWS) {
        label[r] = r < ESC_SOUND_LABELS ? EscSoundFind(panel, esc_sound_labels[r])
                                        : EscSoundCopy(panel, step, step, top, label[r - 1]);
        if (!label[r]) return false;
    }
    UI_TakePlace(label[0], EscSoundFind(panel, "GammaLabel"), NULL, NULL);
    return true;
}

/* A checkbox and its label copied from SoundPanel, the box in `slot`'s place hanging from `above`; a label the table
 * names replaces retail's text (Mono Audio on Environmental Effects' box). */
static frameDef_t *EscSoundCheckBox(frameDef_t *panel, frameDef_t *box, frameDef_t *text, frameDef_t const *slot,
                                    frameDef_t const *from, frameDef_t const *above, optionsControlId_t id) {
    frameDef_t *copy = above ? EscSoundCopy(panel, box, slot, from, above) : NULL;
    frameDef_t *label = copy ? EscSoundCopy(panel, text, text, box, copy) : NULL;
    if (!label) return NULL;
    if (options_controls[id].label) UI_SetText(label, "%s", UI_GetString(options_controls[id].label));
    UI_SetGameMenuOptionsControl(copy, &options_controls[id]);
    return copy;
}

/* The page, once per load of the Esc FDF (UI_LoadHudMenu); it takes SoundPanel's place as the page Sound shows. */
void UI_ConfigureGameMenuSound(EscMenuOptionsPanel_t *o) {
    frameDef_t *label[ESC_SOUND_ROWS], *panel, *value, *mode, *mono, *back, *subs;
    optionsRow_t const *row = &sound_mode_row;
    char action[sizeof(UINAME)];
    int used;
    if (!o->VideoPanel || !o->SoundPanel || !o->SoundVolumeSlider || !o->SubtitlesCheckBox || !o->UnitCheckBox ||
        !o->EnviroCheckBox || !o->EnviroLabel || !o->PositionalCheckBox || !o->PositionalLabel ||
        !(panel = UI_CloneFrameTree(o->VideoPanel, (frameDef_t *)o->VideoPanel->Parent))) {
        fprintf(stderr, "WC3 menu: EscMenuOptionsPanel has no VideoPanel and SoundPanel to make the Sound page from\n");
        return;
    }
    snprintf(panel->Name, sizeof(panel->Name), ESC_SOUND_PANEL);
    EscSoundClear(panel);
    UI_SetText(EscSoundFind(panel, "VideoTitleText"), "Sound Options");
    value = EscSoundFind(panel, "ResolutionValue");
    if (!EscSoundLabels(panel, label) || !value) return;
    FOR_LOOP(r, SOUND_VOLUME_COUNT) {
        frameDef_t *slider = EscSoundCopy(panel, o->SoundVolumeSlider, value, EscSoundFind(panel, "ResolutionLabel"), label[r]);
        UI_SetText(label[r], "%s", sound_volumes[r].label);
        if (!slider) continue;
        UI_SetEnabled(slider, true);
        UI_SetOnClick(slider, UI_WINDOW_CVAR_SLIDER_PREFIX "%s", sound_volumes[r].cvar);
    }
    /* Audio Mode: a copy of the first popup, in the value's place beside its label. */
    UI_SetText(label[SOUND_VOLUME_COUNT], "%s", row->label);
    if ((mode = EscSoundCopy(panel, EscSoundFind(panel, "EscOptionsParticlesMenu"), value,
                             EscSoundFind(panel, "ResolutionLabel"), label[SOUND_VOLUME_COUNT]))) {
        frameDef_t *menu = UI_PopupMenuFrame(mode);
        used = snprintf(action, sizeof(action), UI_WINDOW_CVAR_POPUP_PREFIX "%s", row->cvar);
        UI_MenuClearItems(menu);
        FOR_LOOP(i, row->count) {
            UI_MenuAddItem(menu, row->items[i].text, row->items[i].value);
            used += snprintf(action + used, sizeof(action) - used, " %d", (int)row->items[i].value);
        }
        UI_SetEnabled(mode, true);
        UI_PlacePopupParts(mode, (float)row->count * menu->Menu.Item.Height + menu->Menu.Border * 2.0f);
        UI_SetOnClick(mode, "%s", action);
    }
    /* The main menu's order: Mono Audio a row step below the last row (clear of Audio Mode's popup, which hangs below
     * its label), then Sound in Background, Subtitles and Unit Responses, each below the last as Positional is below
     * Enviro. */
    mono = EscSoundCheckBox(panel, o->EnviroCheckBox, o->EnviroLabel, label[1], label[0], label[ESC_SOUND_ROWS - 1], OPTC_MONO);
    back = EscSoundCheckBox(panel, o->PositionalCheckBox, o->PositionalLabel, o->PositionalCheckBox, o->EnviroCheckBox, mono, OPTC_BACKGROUND);
    subs = EscSoundCheckBox(panel, o->SubtitlesCheckBox, o->SubtitlesLabel, o->PositionalCheckBox, o->EnviroCheckBox, back, OPTC_SUBTITLES);
    EscSoundCheckBox(panel, o->UnitCheckBox, o->UnitLabel, o->PositionalCheckBox, o->EnviroCheckBox, subs, OPTC_RESPONSES);
    hud.options_sound_grow = mono && back ? mono->Height + back->Height : 0.0f; /* the dialog was full at Unit Responses */
    UI_SetHidden(o->SoundPanel, true);
    o->SoundPanel = panel;
}
