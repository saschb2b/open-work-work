/*
 * menu/screens/options_gameplay_sound.c — the Gameplay and Sound pages' checkboxes and scroll sliders
 * (docs/gameplay-and-sound-options.md).
 *
 * Each live control sets one archived cvar the client reads every frame, so it applies at once. Retail rows that set
 * nothing the engine has are hidden, and the rows below them take their FDF slots (UI_TakePlace), so the
 * pages close up with the FDF's own spacing. The Game Port box stays in options_menu.c; the Sound page's sliders,
 * popups and placement are options_sound.c's.
 */
#include <stddef.h>

#include "../menu_screen.h"
#include "options_local.h"
#include "common/options_controls.h"

/* One control on this screen: its frame and its row of options_controls. */
typedef struct {
    size_t control; /* the frame's member in OptionsMenu_t */
    optionsControl_t const *row;
} optionsMenuControl_t;

#define OPT_CONTROL(MEMBER, ID) { offsetof(OptionsMenu_t, MEMBER), &options_controls[ID] }

static optionsMenuControl_t const option_controls[] = {
    OPT_CONTROL(MouseScrollSlider, OPTC_MOUSE_SCROLL),
    OPT_CONTROL(MouseScrollDisableCheckBox, OPTC_EDGE_SCROLL),
    OPT_CONTROL(KeyScrollSlider, OPTC_KEY_SCROLL),
    OPT_CONTROL(SubgroupCheckBox, OPTC_SUBGROUP_ORDER),
    OPT_CONTROL(CustomKeysCheckBox, OPTC_CUSTOM_KEYS),
    OPT_CONTROL(HealthBarsCheckBox, OPTC_HEALTH_BARS),
    OPT_CONTROL(AutosaveReplayCheckBox, OPTC_AUTOSAVE_REPLAYS),
    OPT_CONTROL(SubtitlesCheckBox, OPTC_SUBTITLES),
    OPT_CONTROL(UnitCheckBox, OPTC_RESPONSES),
    OPT_CONTROL(EnviroCheckBox, OPTC_MONO),             /* relabelled Mono Audio (options_sound.c) */
    OPT_CONTROL(PositionalCheckBox, OPTC_BACKGROUND),   /* relabelled Sound in Background */
};

#define OPT_CONTROLS (sizeof(option_controls) / sizeof(*option_controls))

/* Retail rows with nothing behind them (docs/gameplay-and-sound-options.md#removed-retail-rows). */
static size_t const option_dead[] = {
    offsetof(OptionsMenu_t, TooltipsCheckBox), offsetof(OptionsMenu_t, TooltipsLabel),
    offsetof(OptionsMenu_t, FormationToggleCheckBox), offsetof(OptionsMenu_t, FormationToggleLabel),
    offsetof(OptionsMenu_t, ChatSupportInfoText),
    offsetof(OptionsMenu_t, AmbientCheckBox), offsetof(OptionsMenu_t, AmbientLabel),
    offsetof(OptionsMenu_t, MovementCheckBox), offsetof(OptionsMenu_t, MovementLabel),
    offsetof(OptionsMenu_t, ProviderLabel), offsetof(OptionsMenu_t, ProviderBackdrop),
    /* Retail's two volume rows: the Sound page's own sliders replace them (options_sound.c) */
    offsetof(OptionsMenu_t, SoundCheckBox), offsetof(OptionsMenu_t, SoundVolumeLabel),
    offsetof(OptionsMenu_t, SoundVolumeLowLabel), offsetof(OptionsMenu_t, SoundVolumeSlider),
    offsetof(OptionsMenu_t, SoundVolumeHighLabel),
    offsetof(OptionsMenu_t, MusicCheckBox), offsetof(OptionsMenu_t, MusicVolumeLabel),
    offsetof(OptionsMenu_t, MusicVolumeLowLabel), offsetof(OptionsMenu_t, MusicVolumeSlider),
    offsetof(OptionsMenu_t, MusicVolumeHighLabel),
};

static float option_shown[OPT_CONTROLS]; /* each control's value when last read from or written to its cvar */

static frameDef_t *OptionsPage_Frame(OptionsMenu_t const *m, size_t member) {
    return *(frameDef_t *const *)((char const *)m + member);
}

/* The control's value: 0 or 1 for a checkbox, the slider's position for a slider. */
static float OptionsPage_ControlValue(frameDef_t const *frame, optionsControlKind_t kind) {
    return kind == OPT_SPEED ? frame->Slider.InitialValue : (frame->ui_flags & UIFLAG_CHECKED) ? 1.0f : 0.0f;
}

/* The cvar's value onto its control. */
static void OptionsPage_Show(frameDef_t *frame, optionsControl_t const *row) {
    cstring_t text = mi.Cvar_String(row->cvar, NULL);
    float const value = text && *text ? (float)atof(text) : row->fallback;
    if (row->kind == OPT_SPEED) {
        float const share = (value - OPTIONS_SCROLL_SLOW) / (OPTIONS_SCROLL_FAST - OPTIONS_SCROLL_SLOW);
        frame->Slider.InitialValue = frame->Slider.MinValue + MAX(0.0f, MIN(1.0f, share)) *
                                     (frame->Slider.MaxValue - frame->Slider.MinValue);
    } else {
        OptionsMenu_SetCheckBox(frame, (value != 0) == (row->kind == OPT_CHECK));
    }
}

/* A control's value into its cvar. */
static void OptionsPage_Write(frameDef_t const *frame, optionsControl_t const *row, float value) {
    char text[16];
    if (row->kind == OPT_SPEED) {
        float const share = (value - frame->Slider.MinValue) / (frame->Slider.MaxValue - frame->Slider.MinValue);
        snprintf(text, sizeof(text), "%.0f", OPTIONS_SCROLL_SLOW + share * (OPTIONS_SCROLL_FAST - OPTIONS_SCROLL_SLOW));
    } else {
        snprintf(text, sizeof(text), "%d", (value != 0) == (row->kind == OPT_CHECK));
    }
    mi.Cvar_Set(row->cvar, text);
}

/* The rows below a hidden one take its slot: Subgroup order modifier key goes where Enhanced Tooltips was, Custom
 * Keyboard Shortcuts where the Formation toggle was below it; Health Bars, Automatically Save Replays and Game Port
 * hang below that in the FDF and follow. The Sound page places its own rows (options_sound.c). */
static void OptionsPage_CloseGaps(OptionsMenu_t const *m) {
    UI_TakePlace(m->SubgroupCheckBox, m->TooltipsCheckBox, NULL, NULL);
    UI_TakePlace(m->CustomKeysCheckBox, m->FormationToggleCheckBox, NULL, NULL);
}

/* Each live control shows its cvar; dead rows are hidden. Placing again on a later visit changes nothing. */
void OptionsMenu_InitPages(OptionsMenu_t const *m) {
    FOR_LOOP(i, sizeof(option_dead) / sizeof(*option_dead)) {
        frameDef_t *frame = OptionsPage_Frame(m, option_dead[i]);
        if (frame) UI_SetHidden(frame, true);
    }
    OptionsPage_CloseGaps(m);
    FOR_LOOP(i, OPT_CONTROLS) {
        optionsControl_t const *row = option_controls[i].row;
        frameDef_t *frame = OptionsPage_Frame(m, option_controls[i].control);
        if (!frame) {
            mi.Printf("Options: no control for %s\n", row->cvar);
            continue;
        }
        if (row->kind == OPT_SPEED && frame->Slider.MaxValue <= frame->Slider.MinValue) {
            mi.Printf("Options: %s's slider has no range\n", row->cvar);
            continue;
        }
        OptionsPage_Show(frame, row);
        option_shown[i] = OptionsPage_ControlValue(frame, row->kind);
    }
}

/* Every frame the options screen is up: a control the player changed sets its cvar. */
void OptionsMenu_RefreshPages(OptionsMenu_t const *m) {
    FOR_LOOP(i, OPT_CONTROLS) {
        optionsControl_t const *row = option_controls[i].row;
        frameDef_t const *frame = OptionsPage_Frame(m, option_controls[i].control);
        bool const flat = row->kind == OPT_SPEED && frame && frame->Slider.MaxValue <= frame->Slider.MinValue;
        float value;
        if (!frame || flat) continue;
        value = OptionsPage_ControlValue(frame, row->kind);
        if (value == option_shown[i]) continue;
        option_shown[i] = value;
        OptionsPage_Write(frame, row, value);
    }
}
