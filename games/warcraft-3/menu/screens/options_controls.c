/*
 * menu/screens/options_controls.c — the main menu's Options controls and the cvars they set
 * (docs/gameplay-and-sound-options.md, docs/video-and-graphics-options.md).
 *
 * The client, the mixer and the renderer read each archived cvar every frame, so a change applies at once. A pop-up's
 * command sets its cvar. A checkbox or slider has no command: the screen looks at them every frame it is up and writes
 * the one that moved. What every setting held when the screen opened is kept here for Cancel.
 * common/options_controls.h says how a control maps to its cvar, for the in-game dialog too. Retail's own controls are
 * bound here by their names, those of the pages options_pages.c makes are found by the settings on them.
 */
#include <stddef.h>
#include <stdlib.h>

#include "../menu_screen.h"
#include "options_local.h"
#include "common/mute_list.h"

#define OPTIONS_DEVICES 16 // output devices the Output Device pop-up lists after System Default; within UI_MAX_MENU_ITEMS
_Static_assert(BZ_MUTE_NAMES <= UI_MAX_MENU_ITEMS, "Muted Players lists every name, or one could not be unmuted here");

/* Retail's own controls: the Gameplay page's, and Video's Gamma. */
static struct { size_t frame; optionsControlId_t id; } const options_retail[] = {
    { offsetof(OptionsMenu_t, MouseScrollSlider), OPTC_MOUSE_SCROLL },
    { offsetof(OptionsMenu_t, MouseScrollDisableCheckBox), OPTC_EDGE_SCROLL },
    { offsetof(OptionsMenu_t, KeyScrollSlider), OPTC_KEY_SCROLL },
    { offsetof(OptionsMenu_t, TooltipsCheckBox), OPTC_TOOLTIPS },
    { offsetof(OptionsMenu_t, SubgroupCheckBox), OPTC_SUBGROUP_ORDER },
    { offsetof(OptionsMenu_t, FormationToggleCheckBox), OPTC_FORMATION_TOGGLE },
    { offsetof(OptionsMenu_t, CustomKeysCheckBox), OPTC_CUSTOM_KEYS },
    { offsetof(OptionsMenu_t, HealthBarsCheckBox), OPTC_HEALTH_BARS },
    { offsetof(OptionsMenu_t, AutosaveReplayCheckBox), OPTC_AUTOSAVE_REPLAYS },
    { offsetof(OptionsMenu_t, GammaSlider), OPTC_GAMMA },
};

/* Retail's Gameplay row with nothing behind it (docs/gameplay-and-sound-options.md#removed-retail-rows). */
static size_t const options_dead[] = {
    offsetof(OptionsMenu_t, ChatSupportInfoText),
    offsetof(OptionsMenu_t, ChatSupportLabel),
    offsetof(OptionsMenu_t, ChatSupportBackdrop),
};

/* The checkboxes and sliders on the screen, listed anew at each visit. */
static struct {
    frameDef_t *frame;
    optionsControl_t const *control;
    float shown; /* its value when last read from or written to its cvar */
} options_live[OPTC_COUNT];
static uint32_t options_lives;

/* What the screen sets beside options_controls[]: Game Port and Display, which only the main menu has. */
static cstring_t const options_menu_cvars[] = {
    "game_port",
    "vid_mode",
    "vid_native",
    "vid_fullscreen",
};
#define OPTIONS_KEPT (OPTC_COUNT + sizeof(options_menu_cvars) / sizeof(*options_menu_cvars)) // settings Cancel puts back

/* Every setting's value when the player opened the screen, options_controls[] first, for Cancel and Escape. */
static PATHSTR options_kept[OPTIONS_KEPT];

static char options_devices[OPTIONS_DEVICES][64]; /* the names the Output Device pop-up lists */

/* Muted Players' pop-up while the screen is up, and the names it lists. */
static struct { frameDef_t *popup; PATHSTR names; } options_muted;

static frameDef_t *OptionsLive_Retail(OptionsMenu_t const *m, size_t member) {
    return *(frameDef_t *const *)((char const *)m + member);
}

/* The cvar's value, what a new player has while it is unset. */
static float OptionsLive_Cvar(optionsControl_t const *control) {
    cstring_t const text = mi.Cvar_String(control->cvar, NULL);
    return text && *text ? (float)atof(text) : control->fallback;
}

/* A slider's place on its travel, 0 to 1, for a value of its cvar, and the value for a place. Gamma's scale has a kink
 * where the FDF puts its "1.0" notch. */
static float OptionsLive_ShareOf(frameDef_t const *slider, optionsControlKind_t kind, float value) {
    float const notch = OptionsGammaNotch(slider);
    if (kind == OPT_SPEED) return (value - OPTIONS_SCROLL_SLOW) / (OPTIONS_SCROLL_FAST - OPTIONS_SCROLL_SLOW);
    if (kind != OPT_GAMMA) return value;
    return value <= 1.0f ? notch * (value - OPTIONS_GAMMA_DARK) / (1.0f - OPTIONS_GAMMA_DARK)
                         : notch + (1.0f - notch) * (value - 1.0f) / (OPTIONS_GAMMA_BRIGHT - 1.0f);
}
static float OptionsLive_ValueOf(frameDef_t const *slider, optionsControlKind_t kind, float share) {
    float const notch = OptionsGammaNotch(slider);
    if (kind == OPT_SPEED) return OPTIONS_SCROLL_SLOW + share * (OPTIONS_SCROLL_FAST - OPTIONS_SCROLL_SLOW);
    if (kind != OPT_GAMMA) return share;
    return share <= notch ? OPTIONS_GAMMA_DARK + (1.0f - OPTIONS_GAMMA_DARK) * share / notch
                          : 1.0f + (OPTIONS_GAMMA_BRIGHT - 1.0f) * (share - notch) / (1.0f - notch);
}

/* What a control shows: 0 or 1 for a checkbox, the slider's position for a slider. */
static float OptionsLive_Shown(frameDef_t const *frame, optionsControl_t const *control) {
    return control->kind > OPT_UNCHECK ? frame->Slider.InitialValue : (frame->ui_flags & UIFLAG_CHECKED) ? 1.0f : 0.0f;
}

/* The cvar's value onto its checkbox or slider. */
static void OptionsLive_Show(frameDef_t *frame, optionsControl_t const *control) {
    float const value = OptionsLive_Cvar(control);
    if (control->kind > OPT_UNCHECK) {
        float const share = OptionsLive_ShareOf(frame, control->kind, value);
        frame->Slider.InitialValue = frame->Slider.MinValue + MAX(0.0f, MIN(1.0f, share)) *
                                     (frame->Slider.MaxValue - frame->Slider.MinValue);
        return;
    }
    frame->CheckBox.Checked = OptionsCheck_Ticked(control, value);
    frame->ui_flags = frame->CheckBox.Checked ? frame->ui_flags | UIFLAG_CHECKED : frame->ui_flags & ~UIFLAG_CHECKED;
}

/* What a checkbox or slider shows into its cvar. */
static void OptionsLive_Write(frameDef_t const *frame, optionsControl_t const *control, float shown) {
    char text[16];
    if (control->kind > OPT_UNCHECK) {
        float const share = (shown - frame->Slider.MinValue) / (frame->Slider.MaxValue - frame->Slider.MinValue);
        snprintf(text, sizeof(text), control->kind == OPT_SPEED ? "%.0f" : "%.2f", OptionsLive_ValueOf(frame, control->kind, share));
    } else {
        snprintf(text, sizeof(text), "%d", (int)OptionsCheck_Value(control, shown != 0));
    }
    mi.Cvar_Set(control->cvar, text);
}

/* Output Device's list: System Default (0), then each device the mixer can open (index + 1). */
static void OptionsLive_Devices(frameDef_t *popup, frameDef_t *menu, optionsControl_t const *control) {
    optionsMenuItem_t items[OPTIONS_DEVICES + 1] = { { "System Default", 0 } };
    cstring_t const current = mi.Cvar_String(control->cvar, "");
    cstring_t name;
    uint32_t count = 1, selected = 0;
    for (uint32_t i = 0; i < OPTIONS_DEVICES && (name = mi.AudioDevice(i)); i++, count++) {
        snprintf(options_devices[i], sizeof(options_devices[i]), "%s", name);
        items[count] = (optionsMenuItem_t){ options_devices[i], (int32_t)count };
        if (current && !strcmp(current, name)) selected = count;
    }
    OptionsMenu_SetPopupItems(popup, menu, items, count, selected);
    UI_SetOnClick(menu, "menu_sound_device %%u");
}

/* Muted Players' list, "Unmute NAME" for each name of the cvar (index + 1), with how many there are as its title. The
 * main menu alone has it: the names are this machine's own, so the server that writes the in-game dialog never hears
 * them (client/cl_mute.c). */
static void OptionsLive_Muted(frameDef_t *popup, frameDef_t *menu, optionsControl_t const *control) {
    optionsMenuItem_t items[BZ_MUTE_NAMES] = { { "NONE", 0 } };
    char words[BZ_MUTE_NAMES][96], title[32];
    uint32_t count = 0;
    options_muted.popup = popup;
    snprintf(options_muted.names, sizeof(options_muted.names), "%s", mi.Cvar_String(control->cvar, ""));
    for (cstring_t at = options_muted.names; *at && count < BZ_MUTE_NAMES; at = MuteList_Next(at), count++) {
        size_t const length = MIN(strcspn(at, BZ_MUTE_GAP), sizeof(words[count]) - sizeof("Unmute "));
        snprintf(words[count], sizeof(words[count]), "Unmute %.*s", (int)length, at);
        items[count] = (optionsMenuItem_t){ words[count], (int32_t)count + 1 };
    }
    OptionsMenu_SetPopupItems(popup, menu, items, MAX(count, 1), 0);
    snprintf(title, sizeof(title), count == 1 ? "%u player" : "%u players", (unsigned)count);
    if (count) OptionsMenu_SetPopupTitle(popup, title);
    UI_SetOnClick(menu, "menu_unmute %%u");
}

/* A pop-up's list and command, the item whose value the cvar holds shown; what a new player has when it holds none of
 * them (a value set from the console). */
static void OptionsLive_PopUp(frameDef_t *popup, optionsControl_t const *control) {
    frameDef_t *menu = UI_PopupMenuFrame(popup);
    int32_t const value = (int32_t)OptionsLive_Cvar(control);
    uint32_t selected = 0;
    if (!menu) {
        mi.Printf("Options: no list for %s\n", control->cvar);
        return;
    }
    if (!control->items) {
        if (control == &options_controls[OPTC_MUTED_PLAYERS]) OptionsLive_Muted(popup, menu, control);
        else OptionsLive_Devices(popup, menu, control);
        return;
    }
    FOR_LOOP(i, control->count) if (control->items[i].value == (int32_t)control->fallback) selected = i;
    FOR_LOOP(i, control->count) if (control->items[i].value == value) selected = i;
    OptionsMenu_SetPopupItems(popup, menu, control->items, control->count, selected);
    UI_SetOnClick(menu, "seta %s %%u", control->cvar);
}

/* The control shows its cvar; a checkbox or slider is watched from now on. */
static void OptionsLive_Add(frameDef_t *frame, optionsControl_t const *control) {
    if (!frame) {
        mi.Printf("Options: no control for %s\n", control->cvar);
        return;
    }
    if (control->kind == OPT_CHOICE) {
        OptionsLive_PopUp(frame, control);
        return;
    }
    if (control->kind > OPT_UNCHECK && frame->Slider.MaxValue <= frame->Slider.MinValue) {
        mi.Printf("Options: %s's slider has no range\n", control->cvar);
        return;
    }
    OptionsLive_Show(frame, control);
    options_live[options_lives].frame = frame, options_live[options_lives].control = control;
    options_live[options_lives++].shown = OptionsLive_Shown(frame, control);
}

/* At each visit: every setting's control shows its cvar. A page this data had no frames for has none to show
 * (OptionsMenu_BuildPages said why). */
void OptionsMenu_InitControls(OptionsMenu_t const *m) {
    FOR_LOOP(i, sizeof(options_dead) / sizeof(*options_dead)) {
        frameDef_t *frame = OptionsLive_Retail(m, options_dead[i]);
        if (frame) UI_SetHidden(frame, true);
    }
    options_lives = 0, options_muted.popup = NULL;
    FOR_LOOP(i, sizeof(options_retail) / sizeof(*options_retail))
        OptionsLive_Add(OptionsLive_Retail(m, options_retail[i].frame), &options_controls[options_retail[i].id]);
    for (uint32_t p = OPTP_GAMEPLAY + 1; p <= OPTP_COUNT; p++) {
        optionsPage_t const *page = p < OPTP_COUNT ? &options_pages[p] : &options_reforged;
        frameDef_t *panel = OptionsPage_Find(m->OptionsControlLayer, page->name, "Panel");
        if (!panel) continue;
        FOR_LOOP(i, page->count)
            if (page->lines[i].control) OptionsLive_Add(OptionsPage_Control(panel, page->lines[i].control), page->lines[i].control);
    }
}

/* Every frame the options screen is up: a control the player changed sets its cvar, and Muted Players lists the names
 * anew once one was taken out. */
void OptionsMenu_RefreshControls(void) {
    optionsControl_t const *muted = &options_controls[OPTC_MUTED_PLAYERS];
    FOR_LOOP(i, options_lives) {
        float const shown = OptionsLive_Shown(options_live[i].frame, options_live[i].control);
        if (shown == options_live[i].shown) continue;
        options_live[i].shown = shown;
        OptionsLive_Write(options_live[i].frame, options_live[i].control, shown);
    }
    if (options_muted.popup && strcmp(options_muted.names, mi.Cvar_String(muted->cvar, "")))
        OptionsLive_Muted(options_muted.popup, UI_PopupMenuFrame(options_muted.popup), muted);
}

static cstring_t OptionsKept_Cvar(uint32_t i) {
    return i < OPTC_COUNT ? options_controls[i].cvar : options_menu_cvars[i - OPTC_COUNT];
}

/* The player opens the screen: what every setting holds, for Cancel. */
void OptionsMenu_KeepSettings(void) {
    FOR_LOOP(i, OPTIONS_KEPT) snprintf(options_kept[i], sizeof(options_kept[i]), "%s", mi.Cvar_String(OptionsKept_Cvar(i), ""));
}

/* Cancel and Escape: every setting the player changed goes back to what it held. A change applies at once, so that it is
 * seen and heard, and Cancel used to leave it so; 1.29.2 puts the changes of the whole visit back. */
void OptionsMenu_PutBackSettings(void) {
    FOR_LOOP(i, OPTIONS_KEPT) {
        cstring_t const cvar = OptionsKept_Cvar(i);
        if (strcmp(mi.Cvar_String(cvar, ""), options_kept[i])) mi.Cvar_Set(cvar, options_kept[i]);
    }
}

/* Reforged Graphics has six of them, and a Cancel of its own. */
static PATHSTR options_step[OPTC_REFORGED_EFFECTS - OPTC_REFORGED_ENVIRONMENT + 1];

void OptionsMenu_KeepReforged(void) {
    FOR_LOOP(i, sizeof(options_step) / sizeof(*options_step))
        snprintf(options_step[i], sizeof(options_step[i]), "%s", mi.Cvar_String(options_controls[OPTC_REFORGED_ENVIRONMENT + i].cvar, ""));
}

void OptionsMenu_PutBackReforged(void) {
    FOR_LOOP(i, sizeof(options_step) / sizeof(*options_step)) mi.Cvar_Set(options_controls[OPTC_REFORGED_ENVIRONMENT + i].cvar, options_step[i]);
}

/* A setting that a page writes at once and Cancel leaves alone: Hotkeys turns Custom Keyboard Shortcuts on with the file
 * it writes. The setting's own checkbox shows it; it kept the old state until the next visit. */
void OptionsMenu_SetKept(optionsControlId_t id, cstring_t value) {
    optionsControl_t const *control = &options_controls[id];
    mi.Cvar_Set(control->cvar, value);
    snprintf(options_kept[id], sizeof(options_kept[id]), "%s", value);
    FOR_LOOP(i, options_lives) {
        if (options_live[i].control != control) continue;
        OptionsLive_Show(options_live[i].frame, control);
        options_live[i].shown = OptionsLive_Shown(options_live[i].frame, control);
    }
}

/* menu_sound_device N: the Output Device pop-up's pick, 0 for the system's default, else device N - 1. */
void OptionsMenu_SoundDevice(uint32_t value) {
    cstring_t const name = value ? mi.AudioDevice(value - 1) : "";
    if (!name) {
        mi.Printf("Options: output device %u is gone\n", value);
        return;
    }
    mi.Cvar_Set(options_controls[OPTC_OUTPUT_DEVICE].cvar, name);
}

/* menu_unmute N: a pick in Muted Players takes that name out; 0 is the row of an empty list. Cancel puts it back as it
 * does any setting. */
void OptionsMenu_Unmute(uint32_t pick) {
    cstring_t const cvar = options_controls[OPTC_MUTED_PLAYERS].cvar;
    PATHSTR list;
    string_t at = list;
    snprintf(list, sizeof(list), "%s", mi.Cvar_String(cvar, ""));
    for (uint32_t i = 1; i < pick && *at; i++) at = list + (MuteList_Next(at) - list);
    if (!pick || !*at) return;
    MuteList_Cut(list, at);
    mi.Cvar_Set(cvar, list);
}
