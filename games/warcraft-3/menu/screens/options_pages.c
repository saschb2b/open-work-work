/*
 * menu/screens/options_pages.c — the main menu's Options pages and the buttons that open them
 * (docs/design/patterns/options-pages.md).
 *
 * common/options_pages.h lists what stands on each page, for this screen and the in-game dialog alike, and builds it.
 * Here is what OptionsMenu.fdf gives to build it of: frames to copy, and the distances between retail's own rows. The
 * Gameplay page stays retail's. Video and Sound keep their title (and Video its Gamma and Display rows) and lose the
 * rest, which set 2002's driver switches and detail levels. The pages retail does not have are panels beside them, each
 * behind a copy of Sound's button.
 */
#include <stddef.h>

#include "../menu_screen.h"
#include "common/options_keys.h"
#include "options_local.h"

#define OPTIONS_PAIR { 0.245f, 0.052f } // FDF units; a pair of pictures: six of them and a note fill the page

/* The frames the pages are made of or measured by, so that data without one of them says which. */
#define OPT_ART(NAME) { #NAME, offsetof(OptionsMenu_t, NAME) }
static struct { cstring_t name; size_t frame; } const options_art[] = {
    OPT_ART(OptionsControlLayer), OPT_ART(GameplayBackdrop), OPT_ART(GameplayButton), OPT_ART(VideoBackdrop),
    OPT_ART(SoundBackdrop), OPT_ART(OKButton), OPT_ART(GameplayOptionsTitle), OPT_ART(MouseScrollLabel),
    OPT_ART(MouseScrollSlowLabel), OPT_ART(TooltipsCheckBox), OPT_ART(TooltipsLabel), OPT_ART(SubgroupCheckBox),
    OPT_ART(GamePortLabel), OPT_ART(VideoPanel), OPT_ART(VideoOptionsTitle), OPT_ART(GammaLabel),
    OPT_ART(ResolutionLabel), OPT_ART(ResolutionBackdrop), OPT_ART(ResolutionMenu), OPT_ART(ModelDetailLabel),
    OPT_ART(ModelDetailBackdrop), OPT_ART(AnimQualityLabel), OPT_ART(SoundPanel), OPT_ART(SoundOptionsTitle),
    OPT_ART(SoundVolumeSlider), OPT_ART(EnviroCheckBox), OPT_ART(PositionalCheckBox),
};

/* What the pages are made of and measured by. Their controls stand in one column, which starts where retail's Resolution
 * (Display's row now) has its pop-up; a slider is as wide as a pop-up. Two checkboxes stand side by side as retail's
 * Environmental Effects and 3D Positional Audio did. Each gap is one between two of retail's rows. */
optionsArt_t OptionsMenu_Art(OptionsMenu_t const *m) {
    float const row = m->AnimQualityLabel->SetPoint.y, box = m->SubgroupCheckBox->SetPoint.y;
    float const group = m->GamePortLabel->SetPoint.y;
    return (optionsArt_t){
        .title = m->GameplayOptionsTitle, .heading = m->MouseScrollLabel, .note = m->MouseScrollSlowLabel,
        .check = m->TooltipsCheckBox, .words = m->TooltipsLabel,
        .popup = m->ModelDetailBackdrop, .slider = m->SoundVolumeSlider,
        .first = m->MouseScrollLabel, .beside = { m->PositionalCheckBox, m->EnviroCheckBox },
        .popup_at = { FRAMEPOINT_LEFT, m->ResolutionBackdrop, 0, m->ResolutionBackdrop->SetPoint.y },
        .slider_at = { FRAMEPOINT_LEFT, m->ResolutionBackdrop, m->ResolutionMenu->SetPoint.x, 0, m->ResolutionMenu->Width },
        .pair = OPTIONS_PAIR,
        .gap = {
            [OPTS_WORDS] = { [OPTS_WORDS] = group, [OPTS_CHECK] = box, [OPTS_ROW] = row },
            [OPTS_CHECK] = { [OPTS_WORDS] = group, [OPTS_CHECK] = box, [OPTS_ROW] = row },
            [OPTS_ROW] = { [OPTS_WORDS] = row, [OPTS_CHECK] = row, [OPTS_ROW] = row },
        },
    };
}

/* A button for each page in the order of options_pages[], a retail step below the last, the keyboard going down them to
 * OK. Retail's column starts too low for six above OK, so it starts one button higher, as the box behind it does
 * (UI_GLUE_OPTIONS_TALL): the second button takes Gameplay's place, and Gameplay hangs above it. */
static void OptionsMenu_BuildTabs(OptionsMenu_t const *m) {
    float const x = m->VideoBackdrop->SetPoint.x, y = m->VideoBackdrop->SetPoint.y;
    frameDef_t *above = m->GameplayBackdrop, *last = m->GameplayButton;
    for (uint32_t i = OPTP_GAMEPLAY + 1; i < OPTP_COUNT; i++) {
        optionsPage_t const *page = &options_pages[i];
        frameDef_t *tab = i == OPTP_VIDEO ? m->VideoBackdrop : i == OPTP_SOUND ? m->SoundBackdrop
                        : OptionsPage_Copy(m->OptionsControlLayer, m->SoundBackdrop, page->name, "Backdrop");
        frameDef_t *button = tab ? UI_FindChildFrameType(tab, FT_GLUETEXTBUTTON) : NULL;
        if (!button) {
            mi.Printf("Options: no button for the %s page\n", page->name);
            continue;
        }
        if (above == m->GameplayBackdrop) {
            UI_TakePlace(tab, above, NULL, NULL);
            above->AnyPointsSet = false;
            UI_SetPoint(above, FRAMEPOINT_BOTTOMRIGHT, tab, FRAMEPOINT_TOPRIGHT, -x, -y);
        } else {
            tab->AnyPointsSet = false;
            UI_SetPoint(tab, FRAMEPOINT_TOPRIGHT, above, FRAMEPOINT_BOTTOMRIGHT, x, y);
        }
        if (page->tab) { /* one retail does not have */
            OptionsPage_Name(button, page->name, "Button");
            OptionsPage_Hotkey(button, m->OptionsControlLayer, page->tab);
            UI_SetOnClick(button, "menu_options_%s", page->command);
        }
        snprintf(last->Control.TabFocusNext, sizeof(last->Control.TabFocusNext), "%s", button->Name);
        above = tab, last = button;
    }
    snprintf(last->Control.TabFocusNext, sizeof(last->Control.TabFocusNext), "%s", m->OKButton->Name);
}

/* Reforged Graphics opens from the end of Image Quality's own row for it, in line with the pop-ups. */
static void OptionsMenu_BuildReforged(OptionsMenu_t const *m, optionsArt_t const *art) {
    cstring_t const cvar = options_controls[OPTC_REFORGED].cvar;
    frameDef_t *quality = UI_FindFrame("QualityPanel"), *box = OptionsPage_Find(quality, cvar, "CheckBox");
    frameDef_t *button = box ? OptionsPage_Copy(quality, m->OKButton, options_reforged.name, "Button") : NULL;
    frameDef_t *panel = button ? UI_Spawn(FT_FRAME, (frameDef_t *)m->VideoPanel->Parent) : NULL;
    if (!panel) return;
    OptionsPage_Name(panel, options_reforged.name, "Panel");
    if (!OptionsPage_Build(&(optionsBuild_t){ .panel = panel, .page = &options_reforged }, art))
        mi.Printf("Options: could not make the %s page\n", options_reforged.name);
    button->Control.TabFocusNext[0] = '\0', button->AnyPointsSet = false;
    UI_SetSize(button, 0.09f, m->ResolutionMenu->Height);
    UI_SetPoint(button, FRAMEPOINT_LEFT, box, FRAMEPOINT_RIGHT, 0.24f, 0);
    OptionsPage_Hotkey(button, m->OptionsControlLayer, "Ch|Cffffffffo|Rose");
    UI_SetOnClick(button, "menu_options_%s", options_reforged.command);
}

/* The pages and their buttons, made once per load of the options FDF: a page found by its name means this load has them.
 * False when the data lacks a frame they need; the screen then keeps retail's three. */
bool OptionsMenu_BuildPages(OptionsMenu_t const *m) {
    if (UI_FindFrame("InterfacePanel")) return true;
    FOR_LOOP(i, sizeof(options_art) / sizeof(*options_art)) {
        if (*(frameDef_t *const *)((char const *)m + options_art[i].frame)) continue;
        mi.Printf("Options: OptionsMenu.fdf has no %s to make the pages of\n", options_art[i].name);
        return false;
    }
    frameDef_t *const video[] = {
        m->VideoOptionsTitle, m->GammaLabel, m->GammaDarkLabel, m->GammaSlider, m->GammaNotch, m->GammaBrightLabel,
        m->ResolutionLabel, m->ResolutionBackdrop,
    };
    optionsArt_t const art = OptionsMenu_Art(m);
    OptionsPage_Clear(m->VideoPanel, video, sizeof(video) / sizeof(*video));
    OptionsPage_Clear(m->SoundPanel, &m->SoundOptionsTitle, 1);
    for (uint32_t i = OPTP_GAMEPLAY + 1; i < OPTP_COUNT; i++) {
        optionsBuild_t build = { .page = &options_pages[i] };
        if (i == OPTP_VIDEO) { /* below Display, one row's step further */
            build.panel = m->VideoPanel, build.title = m->VideoOptionsTitle;
            build.first = (optionsSlot_t){ m->AnimQualityLabel, m->ModelDetailLabel, m->ResolutionLabel };
#ifdef __ANDROID__ /* the game always fills the screen: no Display row, and the page's own rows start in its place */
            build.first = (optionsSlot_t){ m->ResolutionLabel };
            UI_SetHidden(m->ResolutionLabel, true), UI_SetHidden(m->ResolutionBackdrop, true);
#endif
        } else if (i == OPTP_SOUND) {
            build.panel = m->SoundPanel, build.title = m->SoundOptionsTitle;
        } else if ((build.panel = UI_Spawn(FT_FRAME, (frameDef_t *)m->VideoPanel->Parent))) {
            OptionsPage_Name(build.panel, build.page->name, "Panel");
        }
        if (!build.panel || !OptionsPage_Build(&build, &art)) mi.Printf("Options: could not make the %s page\n", build.page->name);
    }
    OptionsMenu_BuildTabs(m);
    OptionsMenu_BuildReforged(m, &art);
    return true;
}
