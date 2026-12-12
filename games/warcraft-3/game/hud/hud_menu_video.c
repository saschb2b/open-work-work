/*
 * hud_menu_video.c — the in-game Options dialog's Video and Graphics pages (Esc, Options), with the main menu's rows
 * (docs/video-and-graphics-options.md#in-game-options).
 *
 * EscMenuOptionsPanel.fdf's VideoPanel has the Gamma slider, four popup rows (Particles to Occlusion) and five
 * read-only text rows. Video keeps Gamma and puts video_rows in the popups; Graphics is a copy of VideoPanel with
 * graphics_rows in the same places and three more rows copied from Occlusion, each one step below the last.
 * The tab is a copy of VideoButton where Sound was, Sound one step down. Every position comes from the FDF's anchors
 * (UI_TakePlace).
 * The client sets each cvar (local_cvar_popup / local_cvar_slider, docs/architecture/client-windows.md).
 */
#include "hud_local.h"
#include "common/video_options.h"

#define ESC_GRAPHICS_PANEL "GraphicsPanel" // frame name; the copy of VideoPanel that UI_SetGameMenuOptionsPage shows
#define ESC_ROWS 7 // popup rows on a page; VideoPanel's four and the Graphics page's three copies below them

typedef struct { frameDef_t *label, *popup; } escRow_t; /* one popup row: its label and POPUPMENU */

/* VideoPanel's popup rows from the top: <slot>Label and EscOptions<slot>Menu. */
static cstring_t const esc_slots[] = { "Particles", "Lights", "Shadows", "Occlusion" };
/* VideoPanel's read-only rows (<row>Label, <row>Value): retail showed restart-only settings there, none of which exist. */
static cstring_t const esc_text_rows[] = { "Resolution", "ModelDetail", "AnimQuality", "TextureQuality", "SpellFilter" };
/* The Gamma slider's frames, hidden on the Graphics page. GammaLabel stays, empty: the first row hangs from it, and a
 * hidden frame is not written to the window, so an anchor on it would fall back to the panel. */
static cstring_t const esc_gamma[] = { "GammaSlider", "GammaNotch", "GammaDarkLabel", "GammaBrightLabel" };

#define ESC_SLOTS (sizeof(esc_slots) / sizeof(*esc_slots))
_Static_assert(VIDEO_ROW_COUNT <= ESC_SLOTS, "the Video page has four popup rows");
_Static_assert(GRAPHICS_ROW_COUNT <= ESC_ROWS, "the Graphics page has four popup rows and three copied below them");

static frameDef_t *EscFind(frameDef_t *root, cstring_t prefix, cstring_t name, cstring_t suffix) {
    char text[sizeof(((frameDef_t *)0)->Name)];
    snprintf(text, sizeof(text), "%s%s%s", prefix, name, suffix);
    return root ? UI_FindChildFrame(root, text) : NULL;
}

/* A page's four FDF popup rows, from the top. */
static void EscRows(frameDef_t *panel, escRow_t *rows) {
    FOR_LOOP(i, ESC_SLOTS) rows[i] = (escRow_t){ EscFind(panel, "", esc_slots[i], "Label"), EscFind(panel, "EscOptions", esc_slots[i], "Menu") };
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
    escRow_t rows[ESC_SLOTS];
    EscRows(o->VideoPanel, rows);
    UI_SetEnabled(o->GammaSlider, true);
    UI_SetOnClick(o->GammaSlider, UI_WINDOW_CVAR_SLIDER_PREFIX "r_gamma 0:%g %g:1 1:%g", OPTIONS_GAMMA_DARK, OptionsGammaNotch(o->GammaNotch, o->GammaSlider), OPTIONS_GAMMA_BRIGHT);
    FOR_LOOP(i, ESC_SLOTS) {
        UI_SetHidden(rows[i].label, i >= VIDEO_ROW_COUNT), UI_SetHidden(rows[i].popup, i >= VIDEO_ROW_COUNT);
        if (i < VIDEO_ROW_COUNT) UI_SetGameMenuOptionsRow(rows[i].label, rows[i].popup, &video_rows[i]);
    }
}

/* The Graphics page: a copy of VideoPanel without Gamma or the text rows, its rows where the Video page has them and
 * more rows, each copied from Occlusion and placed below the one before as Occlusion is below Shadows. The first row
 * stays in its FDF place, not Gamma's: there its popup touched the title, and the rows of the two pages line up. */
static frameDef_t *EscBuildGraphics(EscMenuOptionsPanel_t *o) {
    frameDef_t *panel = UI_CloneFrameTree(o->VideoPanel, (frameDef_t *)o->VideoPanel->Parent), *title;
    escRow_t rows[ESC_ROWS];
    if (!panel) {
        fprintf(stderr, "WC3 menu: could not copy VideoPanel for the Graphics page\n");
        return NULL;
    }
    snprintf(panel->Name, sizeof(panel->Name), ESC_GRAPHICS_PANEL);
    EscRows(panel, rows);
    for (uint32_t i = ESC_SLOTS; i < ESC_ROWS; i++) {
        rows[i] = (escRow_t){ UI_CloneFrameTree(rows[3].label, panel), UI_CloneFrameTree(rows[3].popup, panel) };
        UI_TakePlace(rows[i].label, rows[3].label, rows[2].label, rows[i - 1].label);
        UI_TakePlace(rows[i].popup, rows[3].popup, rows[2].popup, rows[i - 1].popup);
    }
    FOR_LOOP(i, sizeof(esc_gamma) / sizeof(*esc_gamma)) UI_SetHidden(EscFind(panel, "", esc_gamma[i], ""), true);
    if ((title = EscFind(panel, "", "GammaLabel", ""))) UI_SetText(title, "%s", "");
    if ((title = EscFind(panel, "", "VideoTitleText", ""))) UI_SetText(title, "Graphics Options");
    FOR_LOOP(i, ESC_ROWS) {
        UI_SetHidden(rows[i].label, i >= GRAPHICS_ROW_COUNT), UI_SetHidden(rows[i].popup, i >= GRAPHICS_ROW_COUNT);
        if (i < GRAPHICS_ROW_COUNT) UI_SetGameMenuOptionsRow(rows[i].label, rows[i].popup, &graphics_rows[i]);
    }
    return panel;
}

/* The Graphics tab: a copy of VideoButton where Sound was, below Video, with Sound and Network one step further down;
 * keyboard focus runs Video, Graphics, Sound. A window resolves an anchor only to a frame it wrote before (shown, and
 * lower in frame order), so Sound cannot hang from the later tab: Sound and Network are copied after it, each hanging
 * from the one above as in the FDF, and the retail two are hidden. hud_menu.c already set their actions. */
static void EscBuildTab(EscMenuOptionsPanel_t *o) {
    frameDef_t *parent = (frameDef_t *)o->VideoButton->Parent, *text;
    frameDef_t *tab = UI_CloneFrameTree(o->VideoButton, parent);
    frameDef_t *sound = UI_CloneFrameTree(o->SoundButton, parent);
    frameDef_t *network = UI_CloneFrameTree(o->NetworkButton, parent);
    if (!tab || !sound || !network) {
        fprintf(stderr, "WC3 menu: could not copy VideoButton, SoundButton and NetworkButton for the Graphics tab\n");
        return;
    }
    snprintf(tab->Name, sizeof(tab->Name), "GraphicsButton");
    UI_TakePlace(tab, o->SoundButton, NULL, NULL);
    UI_TakePlace(sound, o->SoundButton, o->VideoButton, tab);
    UI_TakePlace(network, o->NetworkButton, o->SoundButton, sound);
    UI_SetHidden(o->SoundButton, true), UI_SetHidden(o->NetworkButton, true);
    o->SoundButton = sound, o->NetworkButton = network;
    snprintf(tab->Control.ShortcutKey, sizeof(tab->Control.ShortcutKey), "R");
    snprintf(tab->Control.TabFocusNext, sizeof(tab->Control.TabFocusNext), "SoundButton");
    snprintf(o->VideoButton->Control.TabFocusNext, sizeof(o->VideoButton->Control.TabFocusNext), "GraphicsButton");
    if ((text = EscFind(tab, "", "VideoButtonText", ""))) UI_SetText(text, "G|Cffffffffr|Raphics"); /* a mid-word hotkey as retail writes one */
    UI_SetEnabled(tab, true);
    UI_SetOnClick(tab, "wc3_menu_options_graphics");
}

/* Once per load of the Esc FDF (UI_LoadHudMenu): the Video rows, the Graphics page and its tab, and the read-only
 * rows hidden. The Gameplay and Sound pages are hud_menu.c's. */
void UI_ConfigureGameMenuVideo(EscMenuOptionsPanel_t *o) {
    if (!o->VideoPanel || !o->VideoButton || !o->SoundButton) {
        fprintf(stderr, "WC3 menu: EscMenuOptionsPanel has no VideoPanel, VideoButton or SoundButton\n");
        return;
    }
    FOR_LOOP(i, sizeof(esc_text_rows) / sizeof(*esc_text_rows)) {
        UI_SetHidden(EscFind(o->VideoPanel, "", esc_text_rows[i], "Label"), true);
        UI_SetHidden(EscFind(o->VideoPanel, "", esc_text_rows[i], "Value"), true);
    }
    if (EscBuildGraphics(o)) EscBuildTab(o);
    EscConfigureVideo(o);
}

frameDef_t *UI_GameMenuGraphicsPanel(EscMenuOptionsPanel_t *o) {
    return o->EscMenuOptionsPanel ? UI_FindChildFrame(o->EscMenuOptionsPanel, ESC_GRAPHICS_PANEL) : NULL;
}
