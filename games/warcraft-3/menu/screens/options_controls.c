/*
 * menu/screens/options_gameplay_sound.c — the Gameplay, Sound and Multiplayer pages' checkboxes and scroll sliders
 * (docs/gameplay-and-sound-options.md).
 *
 * Each live control sets one archived cvar the client reads every frame, so it applies at once. Retail rows that set
 * nothing the engine has are hidden, and the rows below them take their FDF slots (UI_TakePlace), so the
 * pages close up with the FDF's own spacing. The Game Port box stays in options_menu.c; the Sound page's sliders,
 * popups and placement are options_sound.c's, the Multiplayer page itself options_graphics.c's.
 */
#include <stddef.h>

#include "../menu_screen.h"
#include "options_local.h"
#include "common/multiplayer_options.h"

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
    OPT_CONTROL(TooltipsCheckBox, OPTC_TOOLTIPS),
    OPT_CONTROL(SubgroupCheckBox, OPTC_SUBGROUP_ORDER),
    OPT_CONTROL(FormationToggleCheckBox, OPTC_FORMATION_TOGGLE),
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
    offsetof(OptionsMenu_t, ChatSupportInfoText),
    /* Chat Support's popup row: the client's Gameplay popups have the Interface page instead (options_graphics.c) */
    offsetof(OptionsMenu_t, ChatSupportLabel), offsetof(OptionsMenu_t, ChatSupportBackdrop),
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

/* The controls on the screen, listed anew at each visit: option_controls' and the Multiplayer page's boxes. */
static struct {
    frameDef_t *frame;
    optionsControl_t const *row;
    float shown; /* its value when last read from or written to its cvar */
} option_live[OPT_CONTROLS + MULTIPLAYER_LINE_COUNT];
static uint32_t option_lives;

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

/* The control shows its cvar and is watched from now on. */
static void OptionsPage_Add(frameDef_t *frame, optionsControl_t const *row) {
    if (!frame) {
        mi.Printf("Options: no control for %s\n", row->cvar);
        return;
    }
    if (row->kind == OPT_SPEED && frame->Slider.MaxValue <= frame->Slider.MinValue) {
        mi.Printf("Options: %s's slider has no range\n", row->cvar);
        return;
    }
    OptionsPage_Show(frame, row);
    option_live[option_lives].frame = frame, option_live[option_lives].row = row;
    option_live[option_lives++].shown = OptionsPage_ControlValue(frame, row->kind);
}

/* Each live control shows its cvar; dead rows are hidden. Every Gameplay row from Enhanced Tooltips down is live, so
 * each keeps its FDF place; the Sound page places its own rows (options_sound.c). Placing again on a later visit
 * changes nothing. */
void OptionsMenu_InitPages(OptionsMenu_t const *m) {
    frameDef_t *multiplayer = UI_FindFrame("MultiplayerPanel");
    FOR_LOOP(i, sizeof(option_dead) / sizeof(*option_dead)) {
        frameDef_t *frame = OptionsPage_Frame(m, option_dead[i]);
        if (frame) UI_SetHidden(frame, true);
    }
    option_lives = 0;
    FOR_LOOP(i, OPT_CONTROLS) OptionsPage_Add(OptionsPage_Frame(m, option_controls[i].control), option_controls[i].row);
    if (!multiplayer) return; /* OptionsMenu_InitRows said why */
    FOR_LOOP(i, MULTIPLAYER_LINE_COUNT) {
        optionsLine_t const *line = &multiplayer_lines[i];
        if (line->kind == OPTL_CHECK) OptionsPage_Add(OptionsLine_CheckBox(multiplayer, line), &options_controls[line->control]);
    }
}

/* Every frame the options screen is up: a control the player changed sets its cvar. */
void OptionsMenu_RefreshPages(void) {
    FOR_LOOP(i, option_lives) {
        float const value = OptionsPage_ControlValue(option_live[i].frame, option_live[i].row->kind);
        if (value == option_live[i].shown) continue;
        option_live[i].shown = value;
        OptionsPage_Write(option_live[i].frame, option_live[i].row, value);
    }
}
