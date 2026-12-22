/*
 * hud_menu_video.c — the in-game Options dialog's Video page and the pages retail does not have (Esc, Options): Graphics,
 * Interface and Multiplayer, with the main menu's rows (docs/video-and-graphics-options.md#in-game-options).
 *
 * EscMenuOptionsPanel.fdf's VideoPanel has the Gamma slider, four popup rows (Particles to Occlusion) and five
 * read-only text rows. Video keeps Gamma; Graphics and Interface are copies of VideoPanel. Each page extends the popup
 * column with copies of Occlusion, each one step below the last. Multiplayer, which has checkboxes, is made of the
 * Gameplay page's frames (common/multiplayer_options.h).
 * Each of these pages' tab is a copy of VideoButton where Sound was, Sound one step down. Every position comes from the
 * FDF's anchors (UI_TakePlace).
 * The client sets each cvar (local_cvar_popup / local_cvar_slider / local_cvar_checkbox,
 * docs/architecture/client-windows.md).
 */
#include "hud_menu_options.h"
#include "common/multiplayer_options.h"
#include "common/video_options.h"

#define ESC_ROWS 7 // popup rows on a page; VideoPanel's four and three copies below them, as many as the main menu's

typedef struct { frameDef_t *label, *popup; } escRow_t; /* one popup row: its label and POPUPMENU */

/* A page named <name>Panel behind a copy of VideoButton named <name>Button placed where Sound was: its title, the tab's
 * text (the hotkey letter in white, as retail writes one), hotkey, command and rows. One with popup rows is a copy of
 * VideoPanel; without, its lines are multiplayer_lines. */
typedef struct {
    cstring_t name, title, text, key, command;
    optionsRow_t const *rows; /* NULL on the Multiplayer page */
    uint32_t count;
} escPage_t;

/* The pages, their tabs in this order between Video and Sound. Interface carries the client's Gameplay popups
 * (gameplay_rows): below Difficulty they grew the dialog past a 720-line screen (issue #1214). */
static escPage_t const esc_pages[] = {
    { "Graphics", "Graphics Options", "G|Cffffffffr|Raphics", "R", MENU_OPTIONS_PAGE_COMMAND "graphics", graphics_rows, GRAPHICS_ROW_COUNT },
    { "Interface", "Interface Options", "|CffffffffI|Rnterface", "I", MENU_OPTIONS_PAGE_COMMAND "interface", gameplay_rows, GAMEPLAY_ROW_COUNT },
    { "Multiplayer", "Multiplayer Options", "|CffffffffM|Rultiplayer", "M", MENU_OPTIONS_PAGE_COMMAND "multiplayer", NULL, 0 },
};

/* VideoPanel's popup rows from the top: <slot>Label and EscOptions<slot>Menu. */
static cstring_t const esc_slots[] = { "Particles", "Lights", "Shadows", "Occlusion" };
/* VideoPanel's read-only rows (<row>Label, <row>Value): retail showed restart-only settings there, none of which exist. */
static cstring_t const esc_text_rows[] = { "Resolution", "ModelDetail", "AnimQuality", "TextureQuality", "SpellFilter" };
/* The Gamma slider's frames, hidden on the Graphics page. GammaLabel stays, empty: the first row hangs from it, and a
 * hidden frame is not written to the window, so an anchor on it would fall back to the panel. */
static cstring_t const esc_gamma[] = { "GammaSlider", "GammaNotch", "GammaDarkLabel", "GammaBrightLabel" };

#define ESC_SLOTS (sizeof(esc_slots) / sizeof(*esc_slots))
_Static_assert(VIDEO_ROW_COUNT <= ESC_ROWS, "the Video page fits at most seven popup rows");
_Static_assert(GRAPHICS_ROW_COUNT <= ESC_ROWS, "the Graphics page has four popup rows and three copied below them");
_Static_assert(GAMEPLAY_ROW_COUNT <= ESC_ROWS, "the Interface page has seven rows: an eighth needs a page of its own");

static frameDef_t *EscFind(frameDef_t *root, cstring_t prefix, cstring_t name, cstring_t suffix) {
    char text[sizeof(((frameDef_t *)0)->Name)];
    snprintf(text, sizeof(text), "%s%s%s", prefix, name, suffix);
    return root ? UI_FindChildFrame(root, text) : NULL;
}

/* Copy the last FDF row and its spacing before configuring any popup, so each copy starts from the original. */
static void EscRows(frameDef_t *panel, optionsRow_t const *opts, uint32_t count) {
    escRow_t rows[ESC_ROWS];
    FOR_LOOP(i, ESC_SLOTS) rows[i] = (escRow_t){ EscFind(panel, "", esc_slots[i], "Label"), EscFind(panel, "EscOptions", esc_slots[i], "Menu") };
    for (uint32_t i = ESC_SLOTS; i < count; i++) {
        rows[i] = (escRow_t){ UI_CloneFrameTree(rows[3].label, panel), UI_CloneFrameTree(rows[3].popup, panel) };
        UI_TakePlace(rows[i].label, rows[3].label, rows[2].label, rows[i - 1].label);
        UI_TakePlace(rows[i].popup, rows[3].popup, rows[2].popup, rows[i - 1].popup);
    }
    FOR_LOOP(i, MAX(count, ESC_SLOTS)) {
        UI_SetHidden(rows[i].label, i >= count);
        UI_SetHidden(rows[i].popup, i >= count);
        if (i < count) UI_SetGameMenuOptionsRow(rows[i].label, rows[i].popup, &opts[i]);
    }
}

/* One row: its label, its items, and the popup's action naming the cvar and each row's value for the client. */
void UI_SetGameMenuOptionsRow(frameDef_t *label, frameDef_t *popup, optionsRow_t const *opt) {
    frameDef_t *menu = UI_PopupMenuFrame(popup);
    char action[sizeof(UINAME)];
    int used = snprintf(action, sizeof(action), UI_WINDOW_CVAR_POPUP_PREFIX "%s", opt->cvar);
    if (!label || !menu) {
        fprintf(stderr, "WC3 menu: no row for the Options setting %s\n", opt->cvar);
        return;
    }
    UI_SetText(label, "%s", opt->label);
    UI_MenuClearItems(menu);
    FOR_LOOP(i, opt->count) {
        UI_MenuAddItem(menu, UI_GetString(opt->items[i].text), opt->items[i].value);
        if (used < (int)sizeof(action)) used += snprintf(action + used, sizeof(action) - used, " %d", (int)opt->items[i].value);
    }
    if (used >= (int)sizeof(action)) fprintf(stderr, "WC3 menu: %s's values do not fit a control action\n", opt->cvar);
    UI_SetHidden(menu, false);
    UI_SetEnabled(popup, true);
    UI_PlacePopupParts(popup, (float)opt->count * menu->Menu.Item.Height + menu->Menu.Border * 2.0f);
    UI_SetOnClick(popup, "%s", action);
}

/* Video: Gamma, the main menu's piecewise scale (Dark end, the FDF's "1.0" notch, Bright end), and video_rows. */
static void EscConfigureVideo(EscMenuOptionsPanel_t *o) {
    EscRows(o->VideoPanel, video_rows, VIDEO_ROW_COUNT);
    UI_SetEnabled(o->GammaSlider, true);
    UI_SetOnClick(o->GammaSlider, UI_WINDOW_CVAR_SLIDER_PREFIX "r_gamma 0:%g %g:1 1:%g", OPTIONS_GAMMA_DARK, OptionsGammaNotch(o->GammaNotch, o->GammaSlider), OPTIONS_GAMMA_BRIGHT);
}

/* The Multiplayer page: the Gameplay page's title, words and checkboxes, a box below the last as Subgroup order is below
 * Enhanced Tooltips, a group below the last as Difficulty is below Custom Keyboard Shortcuts. */
static frameDef_t *EscBuildLines(EscMenuOptionsPanel_t *o, escPage_t const *page) {
    optionsLineArt_t const art = {
        .title = o->GameplayTitleText, .label = o->TooltipsLabel,
        .kind = {
            [OPTL_HEADING] = { o->GameSpeedLabel, o->DifficultyLabel, o->CustomKeysLabel },
            [OPTL_CHECK] = { o->TooltipsCheckBox, o->SubgroupCheckBox, o->TooltipsCheckBox },
            [OPTL_NOTE] = { o->MouseScrollSlowLabel, o->DifficultyLabel, o->CustomKeysLabel },
        },
    };
    frameDef_t *panel = UI_Spawn(FT_FRAME, (frameDef_t *)o->VideoPanel->Parent);
    if (!panel || !OptionsLine_BuildPage(panel, &art, page->title)) {
        fprintf(stderr, "WC3 menu: could not make the %s page of the Gameplay page's frames\n", page->name);
        if (panel) UI_FreeFrameTree(panel);
        return NULL;
    }
    snprintf(panel->Name, sizeof(panel->Name), "%sPanel", page->name);
    FOR_LOOP(i, MULTIPLAYER_LINE_COUNT) {
        optionsLine_t const *line = &multiplayer_lines[i];
        if (line->kind == OPTL_CHECK) UI_SetGameMenuOptionsControl(OptionsLine_CheckBox(panel, line), &options_controls[line->control]);
    }
    return panel;
}

/* A copied page: VideoPanel without Gamma or the text rows, its rows where the Video page has them and more rows,
 * each copied from Occlusion and placed below the one before as Occlusion is below Shadows. The first row stays in
 * its FDF place, not Gamma's: there its popup touched the title, and the rows of the pages line up. Copied before
 * the Video page's own rows are configured, so each copy starts from retail's four. */
static frameDef_t *EscBuildPage(EscMenuOptionsPanel_t *o, escPage_t const *page) {
    if (!page->rows) return EscBuildLines(o, page);
    frameDef_t *panel = UI_CloneFrameTree(o->VideoPanel, (frameDef_t *)o->VideoPanel->Parent), *title;
    if (!panel) {
        fprintf(stderr, "WC3 menu: could not copy VideoPanel for the %s page\n", page->name);
        return NULL;
    }
    snprintf(panel->Name, sizeof(panel->Name), "%sPanel", page->name);
    EscRows(panel, page->rows, page->count);
    FOR_LOOP(i, sizeof(esc_gamma) / sizeof(*esc_gamma)) UI_SetHidden(EscFind(panel, "", esc_gamma[i], ""), true);
    if ((title = EscFind(panel, "", "GammaLabel", ""))) UI_SetText(title, "%s", "");
    if ((title = EscFind(panel, "", "VideoTitleText", ""))) UI_SetText(title, "%s", page->title);
    return panel;
}

/* A page's tab: a copy of VideoButton where Sound was, below `above` (Video, then the page before), with Sound and
 * Network one step further down; keyboard focus runs above, the tab, Sound. A window resolves an anchor only to a
 * frame it wrote before (shown, and lower in frame order), so Sound cannot hang from the later tab: Sound and Network
 * are copied after it, each hanging from the one above as in the FDF, and the earlier two are hidden. hud_menu.c
 * already set their actions. */
static frameDef_t *EscBuildTab(EscMenuOptionsPanel_t *o, escPage_t const *page, frameDef_t *above) {
    frameDef_t *parent = (frameDef_t *)o->VideoButton->Parent, *text;
    frameDef_t *tab = UI_CloneFrameTree(o->VideoButton, parent);
    frameDef_t *sound = UI_CloneFrameTree(o->SoundButton, parent);
    frameDef_t *network = UI_CloneFrameTree(o->NetworkButton, parent);
    if (!tab || !sound || !network) {
        fprintf(stderr, "WC3 menu: could not copy VideoButton, SoundButton and NetworkButton for the %s tab\n", page->name);
        return NULL;
    }
    snprintf(tab->Name, sizeof(tab->Name), "%sButton", page->name);
    UI_TakePlace(tab, o->SoundButton, NULL, NULL);
    UI_TakePlace(sound, o->SoundButton, above, tab);
    UI_TakePlace(network, o->NetworkButton, o->SoundButton, sound);
    UI_SetHidden(o->SoundButton, true), UI_SetHidden(o->NetworkButton, true);
    o->SoundButton = sound, o->NetworkButton = network;
    snprintf(tab->Control.ShortcutKey, sizeof(tab->Control.ShortcutKey), "%s", page->key);
    snprintf(tab->Control.TabFocusNext, sizeof(tab->Control.TabFocusNext), "SoundButton");
    snprintf(above->Control.TabFocusNext, sizeof(above->Control.TabFocusNext), "%s", tab->Name);
    if ((text = EscFind(tab, "", "VideoButtonText", ""))) UI_SetText(text, "%s", page->text);
    UI_SetEnabled(tab, true);
    UI_SetOnClick(tab, "%s", page->command);
    return tab;
}

#include "hud_menu_hdr.inc"

/* Once per load of the Esc FDF (UI_LoadHudMenu): the Video rows, the added pages and their tabs, and the read-only
 * rows hidden. The Gameplay and Sound pages are hud_menu.c's. */
void UI_ConfigureGameMenuVideo(EscMenuOptionsPanel_t *o) {
    frameDef_t *above;
    if (!o->VideoPanel || !(above = o->VideoButton) || !o->SoundButton) {
        fprintf(stderr, "WC3 menu: EscMenuOptionsPanel has no VideoPanel, VideoButton or SoundButton\n");
        return;
    }
    frameDef_t *hdr = EscHDRPage(o);
    FOR_LOOP(i, sizeof(esc_text_rows) / sizeof(*esc_text_rows)) {
        UI_SetHidden(EscFind(o->VideoPanel, "", esc_text_rows[i], "Label"), true);
        UI_SetHidden(EscFind(o->VideoPanel, "", esc_text_rows[i], "Value"), true);
    }
    FOR_LOOP(i, sizeof(esc_pages) / sizeof(*esc_pages))
        if (!above || !EscBuildPage(o, &esc_pages[i]) || !(above = EscBuildTab(o, &esc_pages[i], above))) break;
    if (hdr) EscHDRButton(o->NetworkButton);
    EscConfigureVideo(o);
}

/* An added page's panel by its name ("Graphics", "Multiplayer"), which UI_SetGameMenuOptionsPage shows or hides. */
frameDef_t *UI_GameMenuCopiedPanel(EscMenuOptionsPanel_t *o, cstring_t name) {
    return o->EscMenuOptionsPanel ? EscFind(o->EscMenuOptionsPanel, "", name, "Panel") : NULL;
}

/* How much the list of pages needs over retail's dialog: that has room for six buttons above Previous Menu, and the last
 * tab makes seven, so one button and the gap above it. */
float UI_GameMenuPageListGrow(EscMenuOptionsPanel_t const *o) {
    return EscFind(o->OptionsPanel, "", "Multiplayer", "Button") ? o->VideoButton->Height - o->VideoButton->SetPoint.y : 0.0f;
}
