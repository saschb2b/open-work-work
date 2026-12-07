/*
 * menu/screens/options_gameplay_sound.c — the Gameplay and Sound pages' checkboxes and scroll sliders
 * (docs/gameplay-and-sound-options.md).
 *
 * Each live control sets one archived cvar the client reads every frame, so it applies at once. Retail rows that set
 * nothing the engine has are hidden, and the rows below them take their FDF slots (OptionsMenu_TakePlace), so the
 * pages close up with the FDF's own spacing. The Sound and Music rows and the Game Port box stay in options_menu.c.
 */
#include <stddef.h>

#include "../menu_screen.h"
#include "options_local.h"

#define OPTIONS_SCROLL_SLOW 200.0f // world units per second at a scroll slider's Slow end
#define OPTIONS_SCROLL_FAST 2600.0f // at its Fast end; config.cfg's 1400 sits in the middle

typedef enum {
    OPT_CHECK,   /* checked is 1 */
    OPT_UNCHECK, /* checked is 0: "Disable Mouse Scroll" over cl_camera_edge_scroll */
    OPT_SPEED,   /* slider from OPTIONS_SCROLL_SLOW to OPTIONS_SCROLL_FAST */
} optionsControlKind_t;

typedef struct {
    size_t control;           /* the frame's member in OptionsMenu_t */
    cstring_t cvar;
    optionsControlKind_t kind;
    float fallback;           /* the cvar's value when it is unset */
} optionsControl_t;

#define OPT_CONTROL(MEMBER, CVAR, KIND, FALLBACK) { offsetof(OptionsMenu_t, MEMBER), CVAR, KIND, FALLBACK }

static optionsControl_t const option_controls[] = {
    OPT_CONTROL(MouseScrollSlider, "cl_camera_mouse_scroll_speed", OPT_SPEED, 1400),
    OPT_CONTROL(MouseScrollDisableCheckBox, "cl_camera_edge_scroll", OPT_UNCHECK, 1),
    OPT_CONTROL(KeyScrollSlider, "cl_camera_scroll_speed", OPT_SPEED, 1400),
    OPT_CONTROL(HealthBarsCheckBox, "cl_entity_overlay_default", OPT_CHECK, 0),
    OPT_CONTROL(SubtitlesCheckBox, "cl_subtitles", OPT_CHECK, 1),
    OPT_CONTROL(UnitCheckBox, "s_responses", OPT_CHECK, 1),
};

#define OPT_CONTROLS (sizeof(option_controls) / sizeof(*option_controls))

/* Retail rows with nothing behind them (docs/gameplay-and-sound-options.md#removed-retail-rows). */
static size_t const option_dead[] = {
    offsetof(OptionsMenu_t, TooltipsCheckBox), offsetof(OptionsMenu_t, TooltipsLabel),
    offsetof(OptionsMenu_t, SubgroupCheckBox), offsetof(OptionsMenu_t, SubgroupLabel),
    offsetof(OptionsMenu_t, FormationToggleCheckBox), offsetof(OptionsMenu_t, FormationToggleLabel),
    offsetof(OptionsMenu_t, CustomKeysCheckBox), offsetof(OptionsMenu_t, CustomKeysLabel),
    offsetof(OptionsMenu_t, AutosaveReplayCheckBox), offsetof(OptionsMenu_t, AutosaveReplayLabel),
    offsetof(OptionsMenu_t, ChatSupportInfoText), offsetof(OptionsMenu_t, ChatSupportLabel),
    offsetof(OptionsMenu_t, ChatSupportBackdrop),
    offsetof(OptionsMenu_t, AmbientCheckBox), offsetof(OptionsMenu_t, AmbientLabel),
    offsetof(OptionsMenu_t, MovementCheckBox), offsetof(OptionsMenu_t, MovementLabel),
    offsetof(OptionsMenu_t, ProviderLabel), offsetof(OptionsMenu_t, ProviderBackdrop),
    offsetof(OptionsMenu_t, EnviroCheckBox), offsetof(OptionsMenu_t, EnviroLabel),
    offsetof(OptionsMenu_t, PositionalCheckBox), offsetof(OptionsMenu_t, PositionalLabel),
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

/* The rows below a hidden one take its slot: Health Bars goes where Enhanced Tooltips was, Game Port follows it;
 * Subtitles goes where Ambient Sounds was, with Unit Responses beside it as in the FDF. */
static void OptionsPage_CloseGaps(OptionsMenu_t const *m) {
    OptionsMenu_TakePlace(m->HealthBarsCheckBox, m->TooltipsCheckBox, NULL, NULL);
    OptionsMenu_TakePlace(m->GamePortLabel, m->GamePortLabel, m->AutosaveReplayCheckBox, m->HealthBarsCheckBox);
    OptionsMenu_TakePlace(m->SubtitlesCheckBox, m->AmbientCheckBox, NULL, NULL);
    OptionsMenu_TakePlace(m->UnitCheckBox, m->UnitCheckBox, m->AmbientCheckBox, m->SubtitlesCheckBox);
}

/* Each live control shows its cvar; dead rows are hidden. Placing again on a later visit changes nothing. */
void OptionsMenu_InitPages(OptionsMenu_t const *m) {
    FOR_LOOP(i, sizeof(option_dead) / sizeof(*option_dead)) {
        frameDef_t *frame = OptionsPage_Frame(m, option_dead[i]);
        if (frame) UI_SetHidden(frame, true);
    }
    OptionsPage_CloseGaps(m);
    FOR_LOOP(i, OPT_CONTROLS) {
        frameDef_t *frame = OptionsPage_Frame(m, option_controls[i].control);
        if (!frame) {
            mi.Printf("Options: no control for %s\n", option_controls[i].cvar);
            continue;
        }
        if (option_controls[i].kind == OPT_SPEED && frame->Slider.MaxValue <= frame->Slider.MinValue) {
            mi.Printf("Options: %s's slider has no range\n", option_controls[i].cvar);
            continue;
        }
        OptionsPage_Show(frame, option_controls + i);
        option_shown[i] = OptionsPage_ControlValue(frame, option_controls[i].kind);
    }
}

/* Every frame the options screen is up: a control the player changed sets its cvar. */
void OptionsMenu_RefreshPages(OptionsMenu_t const *m) {
    FOR_LOOP(i, OPT_CONTROLS) {
        frameDef_t const *frame = OptionsPage_Frame(m, option_controls[i].control);
        bool const flat = option_controls[i].kind == OPT_SPEED && frame && frame->Slider.MaxValue <= frame->Slider.MinValue;
        float value;
        if (!frame || flat) continue;
        value = OptionsPage_ControlValue(frame, option_controls[i].kind);
        if (value == option_shown[i]) continue;
        option_shown[i] = value;
        OptionsPage_Write(frame, option_controls + i, value);
    }
}
