/*
 * menu/screens/options_sound.c — the Sound page (docs/gameplay-and-sound-options.md).
 *
 * Retail's page had two volume sliders and a column of 2002 driver switches (Sound Provider, EAX, hardware 3D). The
 * page now lists its settings as the Video page does, one "Label: control" row each: six volume sliders, then Output
 * Device and Audio Mode popups, then the checkboxes. Its rows are a copy of the Video page's (Display's row and the
 * seven popup rows below it) moved up into the Gamma row's place; a slider row hides its popup and lays a copy of
 * retail's volume slider over where the popup was. Every position and spacing still comes from the FDF.
 */
#include "../menu_screen.h"
#include "options_local.h"
#include "common/sound_options.h"
#include "common/options_controls.h"

#define SOUND_COPY "SoundRows" // frame-name prefix; the Sound page's copies of the Video rows are SoundRows<name>
#define SOUND_ROWS (1 + OPT_SLOTS) // rows; Display's row and the seven popup rows below it
#define SOUND_DEVICES 16 // output devices the Output Device popup lists after System Default; within UI_MAX_MENU_ITEMS
#define SOUND_DEVICE_ROW SOUND_VOLUME_COUNT // row; Output Device, below the sliders
#define SOUND_MODE_ROW (SOUND_VOLUME_COUNT + 1) // row; Audio Mode, below Output Device

_Static_assert(SOUND_MODE_ROW < SOUND_ROWS, "the Sound page's rows fit the Video page's eight");

/* The page's rows, found once per load of the options FDF (OptionsSound_Build). */
static struct {
    frameDef_t *label[SOUND_ROWS], *back[SOUND_ROWS], *popup[SOUND_ROWS], *menu[SOUND_ROWS];
    frameDef_t *slider[SOUND_VOLUME_COUNT];
    float shown[SOUND_VOLUME_COUNT]; /* each slider's position when last read from or written to its cvar */
} sound_page;

static char sound_device_names[SOUND_DEVICES][64];

/* Row r's slot in the copy: Display's row first, then the Video page's popup rows. */
static cstring_t OptionsSound_Slot(uint32_t r) { return r ? opt_slots[r - 1] : "Resolution"; }

/* The rows go up into the Gamma row's place and follow at the Video page's pitch, the place AnimQuality has below
 * ModelDetail; the checkbox rows follow the last row. Both models are read before their own frames move. */
static void OptionsSound_Place(OptionsMenu_t const *m, frameDef_t *panel) {
    frameDef_t const *top_label = sound_page.label[1], *top_back = sound_page.back[1];
    frameDef_t const *step_label = sound_page.label[2], *step_back = sound_page.back[2];
    UI_TakePlace(sound_page.label[0], OptionsGfx_Find(panel, SOUND_COPY, "GammaLabel", ""), NULL, NULL);
    for (uint32_t r = 1; r < SOUND_ROWS; r++) {
        UI_TakePlace(sound_page.label[r], step_label, top_label, sound_page.label[r - 1]);
        UI_TakePlace(sound_page.back[r], step_back, top_back, sound_page.back[r - 1]);
    }
    /* Mono and Background under the last row, Subtitles and Unit Responses under them, as Subtitles sits under
     * Movement and Positional beside Enviro in the FDF. */
    UI_TakePlace(m->EnviroCheckBox, step_label, top_label, sound_page.label[SOUND_ROWS - 1]);
    UI_TakePlace(m->SubtitlesCheckBox, m->SubtitlesCheckBox, m->MovementCheckBox, m->EnviroCheckBox);
    UI_TakePlace(m->UnitCheckBox, m->PositionalCheckBox, m->EnviroCheckBox, m->SubtitlesCheckBox);
}

/* A copy of retail's volume slider laid over row r's popup, as wide as the popup. */
static frameDef_t *OptionsSound_Slider(OptionsMenu_t const *m, frameDef_t *panel, uint32_t r) {
    frameDef_t *slider = UI_CloneFrameTree(m->SoundVolumeSlider, panel);
    if (!slider) return NULL;
    snprintf(slider->Name, sizeof(slider->Name), "%sSlider%u", SOUND_COPY, (unsigned)r);
    UI_SetHidden(slider, false); /* the retail slider it copies is hidden (options_gameplay_sound.c) */
    UI_SetPoint(slider, FRAMEPOINT_LEFT, sound_page.popup[r], FRAMEPOINT_LEFT, 0, 0);
    UI_SetSize(slider, sound_page.popup[r]->Width, slider->Height);
    UI_SetHidden(sound_page.back[r], true);
    return slider;
}

/* The page's rows, made once per load of the options FDF: the copy found by name means this load has them. */
static bool OptionsSound_Build(OptionsMenu_t const *m) {
    frameDef_t *panel = UI_FindFrame(SOUND_COPY "Panel");
    if (panel) return true;
    if (!m->SoundPanel || !m->SoundVolumeSlider || !m->EnviroCheckBox || !m->SubtitlesCheckBox ||
        !m->MovementCheckBox || !m->UnitCheckBox || !m->PositionalCheckBox ||
        !(panel = OptionsGfx_CopyVideoPanel(m, SOUND_COPY, m->SoundPanel))) {
        mi.Printf("Options: the Sound page's frames are incomplete\n");
        return false;
    }
    UI_SetHidden(OptionsGfx_Find(panel, SOUND_COPY, "VideoOptionsTitle", ""), true);
    FOR_LOOP(r, SOUND_ROWS) {
        sound_page.label[r] = OptionsGfx_Find(panel, SOUND_COPY, OptionsSound_Slot(r), "Label");
        sound_page.back[r] = OptionsGfx_Find(panel, SOUND_COPY, OptionsSound_Slot(r), "Backdrop");
        sound_page.popup[r] = OptionsGfx_Find(sound_page.back[r], SOUND_COPY, OptionsSound_Slot(r), "Menu");
        sound_page.menu[r] = OptionsGfx_Find(sound_page.popup[r], SOUND_COPY, OptionsSound_Slot(r), "PopupMenuMenu");
        if (!sound_page.label[r] || !sound_page.back[r] || !sound_page.popup[r] || !sound_page.menu[r]) {
            mi.Printf("Options: %s%s's row is incomplete\n", SOUND_COPY, OptionsSound_Slot(r));
            return false;
        }
        UI_SetHidden(sound_page.label[r], false), UI_SetHidden(sound_page.back[r], false);
    }
    OptionsSound_Place(m, panel);
    FOR_LOOP(r, SOUND_VOLUME_COUNT) sound_page.slider[r] = OptionsSound_Slider(m, panel, r);
    UI_SetText(m->EnviroLabel, options_controls[OPTC_MONO].label);
    UI_SetText(m->PositionalLabel, options_controls[OPTC_BACKGROUND].label);
    return true;
}

static float OptionsSound_Share(frameDef_t const *s) {
    return (s->Slider.InitialValue - s->Slider.MinValue) / (s->Slider.MaxValue - s->Slider.MinValue);
}

/* Output Device's items: System Default (0), then each device the mixer can open (index + 1). */
static void OptionsSound_InitDevices(void) {
    optionsMenuItem_t items[SOUND_DEVICES + 1] = { { "System Default", 0 } };
    cstring_t const current = mi.Cvar_String("s_device", "");
    cstring_t name;
    uint32_t count = 1, selected = 0;
    for (uint32_t i = 0; i < SOUND_DEVICES && (name = mi.AudioDevice(i)); i++, count++) {
        snprintf(sound_device_names[i], sizeof(sound_device_names[i]), "%s", name);
        items[count] = (optionsMenuItem_t){ sound_device_names[i], (int32_t)count };
        if (current && !strcmp(current, name)) selected = count;
    }
    OptionsMenu_SetPopupItems(sound_page.popup[SOUND_DEVICE_ROW], sound_page.menu[SOUND_DEVICE_ROW], items, count,
                              selected);
    UI_SetOnClick(sound_page.menu[SOUND_DEVICE_ROW], "menu_sound_device %%u");
}

/* Each row shows its cvar. Building again on a later visit changes nothing. */
void OptionsMenu_InitSound(OptionsMenu_t const *m) {
    optionsRow_t const *mode = &sound_mode_row;
    if (!OptionsSound_Build(m)) return;
    FOR_LOOP(r, SOUND_VOLUME_COUNT) {
        frameDef_t *s = sound_page.slider[r];
        cstring_t const text = mi.Cvar_String(sound_volumes[r].cvar, NULL);
        float const value = text && *text ? (float)atof(text) : 1.0f;
        UI_SetText(sound_page.label[r], "%s", sound_volumes[r].label);
        if (!s || s->Slider.MaxValue <= s->Slider.MinValue) {
            mi.Printf("Options: %s's slider has no range\n", sound_volumes[r].cvar);
            continue;
        }
        s->Slider.InitialValue = s->Slider.MinValue + MAX(0.0f, MIN(1.0f, value)) * (s->Slider.MaxValue - s->Slider.MinValue);
        sound_page.shown[r] = s->Slider.InitialValue;
    }
    UI_SetText(sound_page.label[SOUND_DEVICE_ROW], "Output Device:");
    OptionsSound_InitDevices();
    UI_SetText(sound_page.label[SOUND_MODE_ROW], "%s", mode->label);
    OptionsMenu_SetPopupItems(sound_page.popup[SOUND_MODE_ROW], sound_page.menu[SOUND_MODE_ROW], mode->items,
                              mode->count, OptionsMenu_ItemOf(mode->cvar, mode->items, mode->count, mode->fallback));
    OptionsMenu_SetPopupCvar(sound_page.menu[SOUND_MODE_ROW], mode->cvar);
}

/* Every frame the options screen is up: a moved slider sets its cvar, which the mixer applies at once. */
void OptionsMenu_RefreshSound(OptionsMenu_t const *m) {
    char text[16];
    (void)m;
    FOR_LOOP(r, SOUND_VOLUME_COUNT) {
        frameDef_t const *s = sound_page.slider[r];
        if (!s || s->Slider.MaxValue <= s->Slider.MinValue || s->Slider.InitialValue == sound_page.shown[r]) continue;
        sound_page.shown[r] = s->Slider.InitialValue;
        snprintf(text, sizeof(text), "%.2f", OptionsSound_Share(s));
        mi.Cvar_Set(sound_volumes[r].cvar, text);
    }
}

/* menu_sound_device N: the Output Device popup's pick, 0 for the system's default, else device N - 1. */
void OptionsMenu_SoundDevice(uint32_t value) {
    cstring_t const name = value ? mi.AudioDevice(value - 1) : "";
    if (!name) {
        mi.Printf("Options: output device %u is gone\n", value);
        return;
    }
    mi.Cvar_Set("s_device", name);
}
