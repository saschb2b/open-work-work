/*
 * hud_menu_options.c — the in-game Options dialog (Esc, Options): its list and every page but Gameplay, whose retail
 * rows hud_menu_gameplay.c wires (docs/design/patterns/options-pages.md).
 *
 * common/options_pages.h lists what stands on each page, for this dialog and the main menu alike, and builds it. Here is
 * what EscMenuOptionsPanel.fdf gives to build it of: frames to copy, and the distances between retail's own rows. Its
 * Video and Sound pages keep their title (and Video its Gamma row) and lose the rest, which set 2002's driver switches
 * or showed what only a restart changed.
 * The client sets each cvar (local_cvar_popup / local_cvar_slider / local_cvar_checkbox,
 * docs/architecture/client-windows.md).
 */
#include "hud_menu_options.h"
#include "common/options_keys.h"

/* menuOptionsPanel_t counts the pages as options_pages[] does, from Gameplay. */
_Static_assert(MENU_OPTIONS_SOUND - MENU_OPTIONS_GAMEPLAY == OPTP_SOUND && MENU_OPTIONS_HDR - MENU_OPTIONS_GAMEPLAY == OPTP_COUNT,
               "menuOptionsPanel_t lists the pages of options_pages[]");

#define ESC_PAIR_HEIGHT 0.040f // FDF units; a pair of pictures: six of them and a note fill the page

/* What the pages are made of and measured by. Their controls stand in one column: it ends where retail's read-only values
 * end (ResolutionValue) and is as wide as Gamma's slider, the one control retail gives a width of its own. A label has
 * what is left of the line, less the step Gamma's own words keep from the slider. Each gap is one between two of retail's
 * rows. The column used to start where the first label's words ended, so its pop-ups ran over the dialog's frame. */
static optionsArt_t EscArt(EscMenuOptionsPanel_t const *o) {
    float const line = o->ResolutionValue->SetPoint.x, width = o->GammaSlider->Width;
    float const row = o->LightsLabel->SetPoint.y, box = o->SubgroupCheckBox->SetPoint.y;
    optionsPlace_t const column = { FRAMEPOINT_RIGHT, NULL, line, 0, width };
    return (optionsArt_t){
        .title = o->GameplayTitleText, .heading = o->GameSpeedLabel, .note = o->MouseScrollSlowLabel,
        .check = o->TooltipsCheckBox, .words = o->TooltipsLabel,
        .popup = o->EscOptionsParticlesMenu, .slider = o->GammaSlider,
        .first = o->GameSpeedLabel, .popup_at = column, .slider_at = column,
        .pair = { width, ESC_PAIR_HEIGHT }, .line = line, .label = line - width + o->GammaDarkLabel->SetPoint.x,
        .gap = {
            [OPTS_WORDS] = { [OPTS_WORDS] = o->DifficultyLabel->SetPoint.y, [OPTS_CHECK] = box, [OPTS_ROW] = row },
            [OPTS_CHECK] = { [OPTS_WORDS] = o->CustomKeysLabel->SetPoint.y, [OPTS_CHECK] = box, [OPTS_ROW] = row },
            [OPTS_ROW] = { [OPTS_WORDS] = row, [OPTS_CHECK] = o->MouseScrollDisable->SetPoint.y, [OPTS_ROW] = row },
        },
        .skip = OPTF_MENU,
    };
}

/* A pop-up's list, and the values it can take in its action, in the list's order. */
static void EscChoices(frameDef_t *popup, optionsControl_t const *control) {
    frameDef_t *menu = UI_PopupMenuFrame(popup);
    char action[sizeof(UINAME)];
    int used = snprintf(action, sizeof(action), UI_WINDOW_CVAR_POPUP_PREFIX "%s", control->cvar);
    if (!menu) {
        fprintf(stderr, "WC3 menu: no list for the Options setting %s\n", control->cvar);
        return;
    }
    UI_MenuClearItems(menu);
    FOR_LOOP(i, control->count) {
        UI_MenuAddItem(menu, UI_GetString(control->items[i].text), control->items[i].value);
        if (used < (int)sizeof(action)) used += snprintf(action + used, sizeof(action) - used, " %d", (int)control->items[i].value);
    }
    if (used >= (int)sizeof(action)) fprintf(stderr, "WC3 menu: %s's values do not fit a control action\n", control->cvar);
    UI_SetHidden(menu, false);
    UI_PlacePopupParts(popup, (float)control->count * menu->Menu.Item.Height + menu->Menu.Border * 2.0f);
    UI_SetOnClick(popup, "%s", action);
}

/* A setting's checkbox, slider or pop-up goes live: its action names the cvar it edits, with the values the client stores
 * (docs/architecture/client-windows.md). */
void UI_SetGameMenuOptionsControl(frameDef_t *frame, optionsControl_t const *control) {
    if (!frame) {
        fprintf(stderr, "WC3 menu: no control for the Options setting %s\n", control->cvar);
        return;
    }
    UI_SetEnabled(frame, true);
    switch (control->kind) {
        case OPT_CHECK:
        case OPT_UNCHECK: /* the client's own values are 0 and 1; any other two are named, the one without a tick first */
            if (control->kind == OPT_CHECK && !control->items)
                UI_SetOnClick(frame, UI_WINDOW_CVAR_CHECKBOX_PREFIX "%s", control->cvar);
            else
                UI_SetOnClick(frame, UI_WINDOW_CVAR_CHECKBOX_PREFIX "%s %d %d", control->cvar,
                              (int)OptionsCheck_Value(control, false), (int)OptionsCheck_Value(control, true));
            break;
        case OPT_VOLUME: UI_SetOnClick(frame, UI_WINDOW_CVAR_SLIDER_PREFIX "%s", control->cvar); break;
        case OPT_SPEED:
            UI_SetOnClick(frame, UI_WINDOW_CVAR_SLIDER_PREFIX "%s 0:%g 1:%g", control->cvar, OPTIONS_SCROLL_SLOW, OPTIONS_SCROLL_FAST);
            break;
        case OPT_GAMMA: /* its scale has a kink where the FDF puts its "1.0" notch, as the main menu's does */
            UI_SetOnClick(frame, UI_WINDOW_CVAR_SLIDER_PREFIX "%s 0:%g %g:1 1:%g", control->cvar, OPTIONS_GAMMA_DARK, OptionsGammaNotch(frame), OPTIONS_GAMMA_BRIGHT);
            break;
        case OPT_CHOICE: EscChoices(frame, control); break;
    }
}

/* Makes a page and gives each of its settings its action. */
static bool EscPage(optionsArt_t const *art, optionsBuild_t const *build) {
    optionsPage_t const *page = build->page;
    if (!build->panel || !OptionsPage_Build(build, art)) {
        fprintf(stderr, "WC3 menu: could not make the Options page %s\n", page->name);
        return false;
    }
    OptionsPage_Name(build->panel, page->name, "Panel");
    UI_SetHidden(build->panel, true);
    FOR_LOOP(i, page->count) {
        optionsLine_t const *line = &page->lines[i];
        if (line->control && !(line->flags & art->skip))
            UI_SetGameMenuOptionsControl(OptionsPage_Control(build->panel, line->control), line->control);
    }
    return true;
}

/* A button at the end of a checkbox's row that opens a page about that setting, as tall as a pop-up and in line with them.
 * Its letters are the page's own, which retail centres too: those of a full button sat on the lower edge of this one. The
 * row's words wrap before it. Such a page was one more button of the list, beside the pages it is a part of. */
static void EscRowButton(EscMenuOptionsPanel_t const *o, optionsArt_t const *art, frameDef_t *panel, optionsControlId_t row,
                         optionsPage_t const *page, cstring_t says, cstring_t command) {
    cstring_t const cvar = options_controls[row].cvar;
    frameDef_t *box = OptionsPage_Find(panel, cvar, "CheckBox"), *words = OptionsPage_Find(panel, cvar, "Label");
    frameDef_t *button = box && words ? OptionsPage_Copy(panel, o->OptionsOKButton, page->name, "Button") : NULL;
    frameDef_t *text = button ? UI_FindChildFrame(button, button->TextStorage) : NULL;
    if (!text) return;
    text->Font = art->heading->Font;
    UI_SetSize(button, 0.07f, art->popup->Height);
    button->AnyPointsSet = false;
    UI_SetPoint(button, FRAMEPOINT_RIGHT, box, FRAMEPOINT_LEFT, art->line, 0);
    UI_SetSize(words, words->Width - button->Width, 0);
    OptionsPage_Hotkey(button, o->EscMenuOptionsPanel, says);
    UI_SetEnabled(button, true);
    UI_SetOnClick(button, MENU_OPTIONS_STEP_COMMAND "%s", command);
}

#include "hud_menu_hdr.inc"

/* The page of a menuOptionsPanel_t; the list for MENU_OPTIONS_CATEGORIES. NULL when this load of the FDF has none. */
frameDef_t *UI_GameMenuOptionsPanel(EscMenuOptionsPanel_t const *o, menuOptionsPanel_t page) {
    switch (page) {
        case MENU_OPTIONS_CATEGORIES: return o->OptionsPanel;
        case MENU_OPTIONS_GAMEPLAY: return o->GameplayPanel;
        case MENU_OPTIONS_VIDEO: return o->VideoPanel;
        case MENU_OPTIONS_SOUND: return o->SoundPanel;
        case MENU_OPTIONS_REFORGED: return OptionsPage_Find(o->EscMenuOptionsPanel, options_reforged.name, "Panel");
        case MENU_OPTIONS_HDR: return OptionsPage_Find(o->EscMenuOptionsPanel, esc_hdr_page.name, "Panel");
        default: return OptionsPage_Find(o->EscMenuOptionsPanel, options_pages[page - MENU_OPTIONS_GAMEPLAY].name, "Panel");
    }
}

/* Shows one page, or the list. OK and Cancel belong to the pages: they end the client's edit of the page and lead back to
 * what opened it. That is the list, as in 1.29.2 (#2957, input-menu-options.txt; both left for the Game Menu's main
 * panel), and Video or Image Quality for the page a button there opens, where that page's own edit goes on. */
void UI_SetGameMenuOptionsPage(EscMenuOptionsPanel_t *o, menuOptionsPanel_t page) {
    if (!o) return;
    cstring_t const back = page == MENU_OPTIONS_REFORGED ? "quality" : "video";
    bool const step = page == MENU_OPTIONS_HDR || page == MENU_OPTIONS_REFORGED;
    for (menuOptionsPanel_t i = MENU_OPTIONS_CATEGORIES; i <= MENU_OPTIONS_REFORGED; i++) UI_SetHidden(UI_GameMenuOptionsPanel(o, i), i != page);
    UI_SetHidden(o->BottomButtonPanel, page == MENU_OPTIONS_CATEGORIES);
    UI_SetHidden(o->NetworkPanel, true);
    if (step) {
        UI_SetOnClick(o->OptionsOKButton, UI_WINDOW_CVAR_TX_STEP_ACCEPT_COMMAND_PREFIX MENU_OPTIONS_COMMAND "_%s", back);
        UI_SetOnClick(o->OptionsCancelButton, UI_WINDOW_CVAR_TX_STEP_CANCEL_COMMAND_PREFIX MENU_OPTIONS_COMMAND "_%s", back);
        return;
    }
    UI_SetOnClick(o->OptionsOKButton, UI_WINDOW_CVAR_TX_ACCEPT_COMMAND_PREFIX MENU_OPTIONS_COMMAND);
    UI_SetOnClick(o->OptionsCancelButton, UI_WINDOW_CVAR_TX_CANCEL_COMMAND_PREFIX MENU_OPTIONS_COMMAND);
}

/* Where retail's other buttons lead. The edit that OK and Cancel end belongs to one page now, so each page's button begins
 * it. The Options button did, which left a second page with no edit to cancel. */
void UI_WireGameMenuOptions(EscMenuOptionsPanel_t *o) {
    UI_SetOnClick(o->OptionsPreviousButton, "menu");
    UI_SetEnabled(o->GameplayButton, o->GameplayPanel != NULL);
    UI_SetOnClick(o->GameplayButton, MENU_OPTIONS_PAGE_COMMAND "gameplay");
    UI_SetEnabled(o->VideoButton, true);
    UI_SetOnClick(o->VideoButton, MENU_OPTIONS_PAGE_COMMAND "video");
    UI_SetEnabled(o->SoundButton, true);
    UI_SetOnClick(o->SoundButton, MENU_OPTIONS_PAGE_COMMAND "sound");
    UI_SetEnabled(o->NetworkButton, false);
}

/* The list below Gameplay: a button for each page in the order of options_pages[], one retail step below the last, the
 * keyboard going down them to Previous Menu. A window resolves an anchor only to a frame it wrote before, so retail's
 * own Video and Sound, older than the buttons they would hang from, are copies too. Network opened nothing here. */
static void EscList(EscMenuOptionsPanel_t *o) {
    frameDef_t *const retail[] = { o->VideoButton, o->SoundButton, o->NetworkButton };
    frameDef_t *above = o->GameplayButton;
    UI_SetHidden(o->NetworkButton, true);
    o->NetworkButton->Control.ShortcutKey[0] = '\0'; /* free for another button */
    for (uint32_t i = OPTP_GAMEPLAY + 1; i < OPTP_COUNT; i++) {
        optionsPage_t const *page = &options_pages[i];
        frameDef_t *button = OptionsPage_Copy(o->OptionsPanel, retail[i == OPTP_SOUND], page->name, "Button");
        if (!button) return;
        UI_TakePlace(button, retail[0], o->GameplayButton, above);
        if (page->tab) OptionsPage_Hotkey(button, o->OptionsPanel, page->tab);
        UI_SetEnabled(button, true);
        UI_SetOnClick(button, MENU_OPTIONS_PAGE_COMMAND "%s", page->command);
        snprintf(above->Control.TabFocusNext, sizeof(above->Control.TabFocusNext), "%s", button->Name);
        if (i == OPTP_VIDEO) o->VideoButton = button;
        if (i == OPTP_SOUND) o->SoundButton = button;
        above = button;
    }
    snprintf(above->Control.TabFocusNext, sizeof(above->Control.TabFocusNext), "%s", o->OptionsPreviousButton->Name);
    UI_SetHidden(retail[0], true), UI_SetHidden(retail[1], true);
}

/* Once per load of the Esc FDF (UI_LoadHudMenu): the list, and every page made and wired. */
void UI_ConfigureGameMenuOptions(EscMenuOptionsPanel_t *o) {
    optionsArt_t const art = EscArt(o);
    frameDef_t *const video[] = { o->VideoTitleText, o->GammaLabel, o->GammaSlider, o->GammaNotch, o->GammaDarkLabel, o->GammaBrightLabel };
    frameDef_t *const root = (frameDef_t *)o->VideoPanel->Parent;
    optionsBuild_t build = { 0 };

    UI_WireGameMenuOptions(o);
    UI_ConfigureGameMenuGameplay(o);
    OptionsPage_Clear(o->VideoPanel, video, sizeof(video) / sizeof(*video));
    OptionsPage_Clear(o->SoundPanel, &o->SoundTitleText, 1);
    EscHDRPage(o, &art); /* a copy of Video's title and Gamma row, before Video has rows of its own */
    for (uint32_t i = OPTP_GAMEPLAY + 1; i < OPTP_COUNT; i++) {
        build = (optionsBuild_t){ .page = &options_pages[i] };
        if (i == OPTP_VIDEO) /* where retail's first row below Gamma stands */
            build.panel = o->VideoPanel, build.title = o->VideoTitleText, build.first.slot = o->ParticlesLabel;
        else if (i == OPTP_SOUND) build.panel = o->SoundPanel, build.title = o->SoundTitleText;
        else build.panel = UI_Spawn(FT_FRAME, root);
        EscPage(&art, &build);
    }
    UI_SetGameMenuOptionsControl(o->GammaSlider, &options_controls[OPTC_GAMMA]);
    EscRowButton(o, &art, o->VideoPanel, OPTC_HDR, &esc_hdr_page, "Cali|Cffffffffb|Rrate", esc_hdr_page.command);
    build = (optionsBuild_t){ .panel = UI_Spawn(FT_FRAME, root), .page = &options_reforged };
    EscPage(&art, &build);
    EscRowButton(o, &art, UI_GameMenuOptionsPanel(o, MENU_OPTIONS_QUALITY), OPTC_REFORGED, &options_reforged,
                 "Ch|Cffffffffo|Rose", "quality reforged");
    EscList(o);
}
