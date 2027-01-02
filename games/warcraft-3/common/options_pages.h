#ifndef OPTIONS_PAGES_H
#define OPTIONS_PAGES_H

/* The Options pages, once for both screens: the main menu's (menu/screens/options_pages.c) and the in-game Esc dialog's
 * (game/hud/hud_menu_options.c). options_pages[] lists what stands on each page, from the top; OptionsPage_Build makes a
 * page of it from copies of that screen's retail frames, every place and gap read from the FDF. So a setting looks,
 * reads and lines up the same on every page. The rules are docs/design/patterns/options-pages.md. */

#include <stdio.h>
#include <string.h>

#include "common/options_controls.h"
#include "common/stb_fdf.h"

typedef enum {
    OPTL_HEADING, /* words over a group of settings, ending in a colon */
    OPTL_NOTE,    /* a remark, in white */
    OPTL_CONTROL, /* a setting: its words and its checkbox, slider or pop-up */
} optionsLineKind_t;

#define OPTF_MENU (1u << 0) // the main menu's alone: the server that writes the in-game dialog cannot know the choices
#define OPTF_BESIDE (1u << 1) // right of the checkbox above, on the screen wide enough for two

typedef struct {
    optionsLineKind_t kind;
    cstring_t text; /* a heading's or note's: a GlobalStrings key or plain text */
    optionsControl_t const *control;
    uint32_t flags; /* OPTF_* */
} optionsLine_t;

/* One page. Its panel is <name>Panel and its button <name>Button, as the FDFs name retail's three. */
typedef struct {
    cstring_t name;
    cstring_t command;    /* the end of the commands that open it: menu_options_<command>, wc3_menu_options_<command> */
    cstring_t title, tab; /* its title and its button's words, the hotkey in white; NULL keeps retail's */
    optionsLine_t const *lines;
    uint32_t count;
} optionsPage_t;

#define OPTF_SAMPLE (1u << 2) // a checkbox with a pair of pictures in the column of controls: without the tick, and with it

#define OPT_LINE(ID, FLAGS) { OPTL_CONTROL, NULL, &options_controls[ID], FLAGS }

/* Interface: what this client shows, and what the player's own box, selection and spell hotkeys do. */
static optionsLine_t const interface_lines[] = {
    { OPTL_HEADING, "Show during a game:" },
    OPT_LINE(OPTC_GAME_TIMER, 0),
    OPT_LINE(OPTC_MINE_WORKERS, 0),
    OPT_LINE(OPTC_DENY_INDICATOR, 0),
    { OPTL_HEADING, "Appearance:" },
    OPT_LINE(OPTC_HEALTH_BAR_COLORS, 0),
    OPT_LINE(OPTC_MODERN_HUD, 0),
    OPT_LINE(OPTC_REFORGED_COLORS, OPTF_BESIDE),
    { OPTL_HEADING, "Selecting and casting:" },
    OPT_LINE(OPTC_SELECT_24, 0),
    OPT_LINE(OPTC_AUTOCAST_ON, OPTF_BESIDE),
    OPT_LINE(OPTC_BOX_ARMY, 0),
    OPT_LINE(OPTC_QUICK_CAST, 0),
};
/* Multiplayer: what becomes of a LAN game without its host (docs/architecture/host-migration.md), what allies see of
 * each other's plans (docs/games/warcraft-3/ally-plans.md) and whose chat is shown (docs/games/warcraft-3/chat.md). */
static optionsLine_t const multiplayer_lines[] = {
    OPT_LINE(OPTC_HOST_TRANSFER, 0),
    { OPTL_NOTE, "Two players hold a copy that shows the whole map." },
    { OPTL_HEADING, "Show me what my allies are planning:" },
    OPT_LINE(OPTC_ALLY_CURSORS, 0),
    OPT_LINE(OPTC_ALLY_SELECTIONS, OPTF_BESIDE),
    OPT_LINE(OPTC_ALLY_ORDERS, 0),
    { OPTL_HEADING, "Show only my allies what I am planning:" },
    OPT_LINE(OPTC_SHARE_PLANS, 0),
    { OPTL_HEADING, "Chat during a game:" },
    OPT_LINE(OPTC_CHAT_FROM, 0),
    OPT_LINE(OPTC_MUTED_PLAYERS, OPTF_MENU),
    { OPTL_NOTE, "Type /mute and a name to mute a player for good." },
};
/* Video: the display, below retail's Gamma row (and the main menu's Display row). */
static optionsLine_t const video_lines[] = {
    OPT_LINE(OPTC_FPS_LIMIT, 0),
    OPT_LINE(OPTC_FPS_DISPLAY, 0),
    OPT_LINE(OPTC_VSYNC, 0),
    OPT_LINE(OPTC_HDR, 0),
};
/* Image Quality: what the picture costs. FSR stands below the render scale it needs. */
static optionsLine_t const quality_lines[] = {
    { OPTL_NOTE, "Lower these if the game runs slowly." },
    OPT_LINE(OPTC_PARTICLES, 0),
    OPT_LINE(OPTC_UNIT_SHADOWS, 0),
    OPT_LINE(OPTC_TEXTURE_FILTER, 0),
    OPT_LINE(OPTC_SHARPENING, 0),
    OPT_LINE(OPTC_RENDER_SCALE, 0),
    OPT_LINE(OPTC_UPSCALING, 0),
    OPT_LINE(OPTC_LIGHTING, 0),
    OPT_LINE(OPTC_WATER, OPTF_BESIDE),
    OPT_LINE(OPTC_ANTI_ALIASING, 0),
    OPT_LINE(OPTC_REFORGED, 0),
};
static optionsLine_t const sound_lines[] = {
    OPT_LINE(OPTC_MASTER_VOLUME, 0),
    OPT_LINE(OPTC_MUSIC_VOLUME, 0),
    OPT_LINE(OPTC_EFFECTS_VOLUME, 0),
    OPT_LINE(OPTC_VOICE_VOLUME, 0),
    OPT_LINE(OPTC_AMBIENT_VOLUME, 0),
    OPT_LINE(OPTC_INTERFACE_VOLUME, 0),
    OPT_LINE(OPTC_OUTPUT_DEVICE, OPTF_MENU),
    OPT_LINE(OPTC_AUDIO_MODE, 0),
    OPT_LINE(OPTC_MONO, 0),
    OPT_LINE(OPTC_BACKGROUND, OPTF_BESIDE),
    OPT_LINE(OPTC_SUBTITLES, 0),
    OPT_LINE(OPTC_RESPONSES, OPTF_BESIDE),
};

/* Reforged Graphics, behind the button at the end of Image Quality's row: which art it is for, one kind a line, in the
 * order of reforgedGroup_t, whose number names the pictures (games/warcraft-3/renderer/r_samples.c). */
static optionsLine_t const reforged_lines[] = {
    { OPTL_HEADING, "Use Reforged for:" },
    OPT_LINE(OPTC_REFORGED_ENVIRONMENT, OPTF_SAMPLE),
    OPT_LINE(OPTC_REFORGED_UNITS, OPTF_SAMPLE),
    OPT_LINE(OPTC_REFORGED_HEROES, OPTF_SAMPLE),
    OPT_LINE(OPTC_REFORGED_BUILDINGS, OPTF_SAMPLE),
    OPT_LINE(OPTC_REFORGED_ICONS, OPTF_SAMPLE),
    OPT_LINE(OPTC_REFORGED_EFFECTS, OPTF_SAMPLE),
    { OPTL_NOTE, "From the next map on. Needs Reforged installed." },
};

/* The pages in the order of their buttons: how the game plays, then how it looks and sounds. */
typedef enum {
    OPTP_GAMEPLAY,
    OPTP_INTERFACE,
    OPTP_MULTIPLAYER,
    OPTP_VIDEO,
    OPTP_QUALITY,
    OPTP_SOUND,
    OPTP_COUNT
} optionsPageId_t;

#define OPT_PAGE(NAME, COMMAND, TITLE, TAB, LINES) { NAME, COMMAND, TITLE, TAB, LINES, sizeof(LINES) / sizeof(*LINES) }

static optionsPage_t const options_pages[OPTP_COUNT] = {
    [OPTP_GAMEPLAY] = { "Gameplay", "gameplay" }, /* retail's own page, its frames bound by name */
    [OPTP_INTERFACE] = OPT_PAGE("Interface", "interface", "Interface Options", "|CffffffffI|Rnterface", interface_lines),
    [OPTP_MULTIPLAYER] = OPT_PAGE("Multiplayer", "multiplayer", "Multiplayer Options", "KEY_MULTIPLAYER", multiplayer_lines),
    [OPTP_VIDEO] = OPT_PAGE("Video", "video", NULL, NULL, video_lines),
    [OPTP_QUALITY] = OPT_PAGE("Quality", "quality", "Image Quality Options", "Image |CffffffffQ|Ruality", quality_lines),
    [OPTP_SOUND] = OPT_PAGE("Sound", "sound", NULL, NULL, sound_lines),
};

/* A page that opens from a button on a row, in both screens. */
static optionsPage_t const options_reforged = OPT_PAGE("Reforged", "reforged", "Reforged Graphics", NULL, reforged_lines);

/* ---- The art a screen builds its pages from ---- */

/* What a line needs room for, which sets the gap to the next one. */
typedef enum {
    OPTS_WORDS, /* a heading or a note */
    OPTS_CHECK, /* a checkbox with its words */
    OPTS_ROW,   /* a label with a slider or pop-up beside it */
    OPTS_PAIR,  /* a checkbox with its words and two pictures */
    OPTS_COUNT
} optionsShape_t;

/* Where a row's control sits: `point` of it on the label's left edge, moved by x and y (FDF units), so that no control
 * starts where its label happens to end. */
typedef struct {
    UIFRAMEPOINT point;
    frameDef_t const *on; /* the frame x counts from instead; NULL: the label */
    float x, y, width;    /* width 0: the copied frame's own */
} optionsPlace_t;

/* The place `slot` has in the FDF, with its anchors on `on` moved to `to` (UI_TakePlace). */
typedef struct { frameDef_t const *slot, *on, *to; } optionsSlot_t;

/* One screen's retail frames to copy, and its distances, all read from its FDF. */
typedef struct {
    frameDef_t const *title, *heading, *note; /* a row's label is a heading's art */
    frameDef_t const *check, *words;          /* a checkbox, and the words that hang from it */
    frameDef_t const *popup, *slider;
    frameDef_t const *first;                  /* its place is a page's first line's; hangs from `title` or the screen */
    optionsSlot_t beside;                     /* an OPTF_BESIDE line's place, `to` left out; no slot: below, as any other */
    optionsPlace_t popup_at, slider_at;
    struct { float width, height; } pair;     /* FDF units: two pictures together, from where a slider starts or to where it ends */
    float line, label;                        /* FDF units: where words wrap on a whole line and beside a control; 0: never */
    float gap[OPTS_COUNT][OPTS_COUNT];        /* FDF units: [the line above][this line], negative downwards */
    uint32_t skip;                            /* OPTF_* of the lines this screen leaves out */
} optionsArt_t;

/* One page to make. */
typedef struct {
    frameDef_t *panel;
    optionsPage_t const *page;
    frameDef_t *title;   /* the panel's own; NULL: a copy of the art's */
    optionsSlot_t first; /* where the lines start on a page that has retail rows above them; no slot: at the top */
} optionsBuild_t;

static inline optionsShape_t OptionsPage_Shape(optionsLine_t const *line) {
    if (line->kind != OPTL_CONTROL) return OPTS_WORDS;
    if (line->flags & OPTF_SAMPLE) return OPTS_PAIR;
    return line->control->kind <= OPT_UNCHECK ? OPTS_CHECK : OPTS_ROW;
}

/* ---- Finding what was built ---- */

/* The frame <name><part> under `root`; NULL when there is none. */
static inline frameDef_t *OptionsPage_Find(frameDef_t *root, cstring_t name, cstring_t part) {
    char full[sizeof(UINAME)];
    snprintf(full, sizeof(full), "%s%s", name, part);
    return root ? UI_FindChildFrame(root, full) : NULL;
}

/* A setting's frame: its checkbox, slider or POPUPMENU, each named after its cvar. */
static inline frameDef_t *OptionsPage_Control(frameDef_t *panel, optionsControl_t const *control) {
    cstring_t const part = control->kind <= OPT_UNCHECK ? "CheckBox" : control->kind == OPT_CHOICE ? "Menu" : "Slider";
    return OptionsPage_Find(panel, control->cvar, part);
}

/* Where a gamma slider's "1.0" notch sits, as a share of its travel: both Options FDFs hang the notch (GammaNotch, its
 * neighbour) that far along the slider (GammaSlider). Half way when the frames say nothing usable. */
static inline float OptionsGammaNotch(frameDef_t const *slider) {
    frameDef_t const *notch = slider ? OptionsPage_Find((frameDef_t *)slider->Parent, "GammaNotch", "") : NULL;
    framePoint_t const *at = notch ? &notch->Points.x[FPP_MIN] : NULL;
    float const share = at && at->used && slider->Width > 0 ? at->offset / slider->Width : 0;
    return share > 0 && share < 1 ? share : 0.5f;
}

/* ---- Building a page ---- */

static inline void OptionsPage_Name(frameDef_t *frame, cstring_t name, cstring_t part) {
    snprintf(frame->Name, sizeof(frame->Name), "%s%s", name, part);
}

/* A shown copy of one of the art's frames under the panel, by a name of its own: a search answers with the first frame
 * of a name. Its action is the page's to set. */
static inline frameDef_t *OptionsPage_Copy(frameDef_t *panel, frameDef_t const *source, cstring_t name, cstring_t part) {
    frameDef_t *copy = source ? UI_CloneFrameTree(source, panel) : NULL;
    if (!copy) {
        fprintf(stderr, "Options: could not copy %s as %s%s\n", source ? source->Name : "a missing frame", name, part);
        return NULL;
    }
    OptionsPage_Name(copy, name, part);
    copy->OnClick[0] = '\0';
    UI_SetHidden(copy, false);
    return copy;
}

/* A copy of a pop-up with its list, named after the setting (a pop-up finds its list by name). Where the screen's
 * pop-ups stand on a backdrop, that is what is copied and returned. */
static inline frameDef_t *OptionsPage_PopUp(frameDef_t *panel, frameDef_t const *source, cstring_t name) {
    frameDef_t *copy = OptionsPage_Copy(panel, source, name, "Backdrop");
    frameDef_t *popup = UI_FindChildFrameType(copy, FT_POPUPMENU), *menu = UI_FindChildFrameType(popup, FT_MENU);
    if (!menu) {
        fprintf(stderr, "Options: %s has no list for %s\n", source ? source->Name : "a missing pop-up", name);
        return NULL;
    }
    OptionsPage_Name(popup, name, "Menu");
    OptionsPage_Name(menu, name, "PopupMenuMenu");
    snprintf(popup->Popup.MenuFrame, sizeof(popup->Popup.MenuFrame), "%s", menu->Name);
    return copy;
}

/* The words, wrapped at `width` unless that is 0. Retail centres most of its texts, which shows once one has a width. */
static inline void OptionsPage_Say(frameDef_t *words, cstring_t text, float width) {
    UI_SetText(words, "%s", text);
    if (width <= 0) return;
    UI_SetSize(words, width, 0);
    words->Font.Justification.Horizontal = FONT_JUSTIFYLEFT;
}

/* A row's control on the screen's one column. A pop-up used to start where its label ended, so a long label pushed it
 * over the dialog's frame and no two pages had the same column. */
static inline void OptionsPage_Place(frameDef_t *control, optionsPlace_t const *at, frameDef_t const *label) {
    control->AnyPointsSet = false; /* the art's own place, on its own label */
    UI_SetPoint(control, at->point, label, FRAMEPOINT_LEFT, at->x, at->y);
    if (at->on) control->Points.x[at->point & 3].relativeTo = at->on;
    if (at->width > 0) UI_SetSize(control, at->width, control->Height);
}

#define OPTIONS_PAIR_GAP 0.004f // FDF units; between the two pictures of a pair, and from one pair to the next

/* The two pictures of a checkbox, where a slider stands, and over the page's first pair what they show. */
static inline bool OptionsPage_Pair(optionsBuild_t const *build, optionsArt_t const *art, uint32_t i, frameDef_t const *box) {
    static cstring_t const words[2] = { "Classic", "Reforged" };
    optionsLine_t const *line = &build->page->lines[i];
    bool const first = !i || OptionsPage_Shape(line - 1) != OPTS_PAIR;
    uint32_t number = 0;
    FOR_LOOP(k, i) number += OptionsPage_Shape(&build->page->lines[k]) == OPTS_PAIR;
    FOR_LOOP(k, 2) {
        float const width = (art->pair.width - OPTIONS_PAIR_GAP) / 2, along = (float)k * (width + OPTIONS_PAIR_GAP);
        bool const right = art->slider_at.point == FRAMEPOINT_RIGHT;
        frameDef_t *picture = UI_Spawn(FT_MODEL, build->panel), *caption;
        if (!picture) return false;
        OptionsPage_Name(picture, line->control->cvar, words[k]);
        UI_SetText(picture, UI_SAMPLE_PREFIX "%u", (unsigned)(number * 2 + k));
        picture->ui_flags |= UIFLAG_PASSTHROUGH;
        OptionsPage_Place(picture, &art->slider_at, box);
        UI_SetSize(picture, width, art->pair.height);
        picture->Points.x[art->slider_at.point & 3].offset += right ? along - width - OPTIONS_PAIR_GAP : along;
        if (!first) continue;
        if (!(caption = OptionsPage_Copy(build->panel, art->note, line->control->cvar, k ? "Right" : "Left"))) return false;
        OptionsPage_Say(caption, words[k], width);
        caption->Font.Justification.Horizontal = FONT_JUSTIFYCENTER;
        caption->AnyPointsSet = false;
        UI_SetPoint(caption, FRAMEPOINT_BOTTOM, picture, FRAMEPOINT_TOP, 0, OPTIONS_PAIR_GAP);
    }
    return true;
}

/* Line `i` of the page, unplaced: a heading or note is <page>Line<i>, a setting's words <cvar>Label. Returns what the
 * next line hangs from: the words, or a checkbox. Each frame is made after the one it hangs from, since an in-game
 * window resolves an anchor only to a frame it wrote before. */
static inline frameDef_t *OptionsPage_Line(optionsBuild_t const *build, optionsArt_t const *art, uint32_t i) {
    optionsLine_t const *line = &build->page->lines[i];
    optionsControl_t const *control = line->control;
    frameDef_t *panel = build->panel, *words, *frame;
    char name[sizeof(UINAME)];
    switch (OptionsPage_Shape(line)) {
        case OPTS_PAIR:
        case OPTS_CHECK:
            if (!(frame = OptionsPage_Copy(panel, art->check, control->cvar, "CheckBox")) ||
                !(words = OptionsPage_Copy(panel, art->words, control->cvar, "Label"))) return NULL;
            UI_TakePlace(words, art->words, art->check, frame);
            if (OptionsPage_Shape(line) == OPTS_PAIR) {
                OptionsPage_Say(words, control->label, art->label > 0 ? art->label - frame->Width - art->words->SetPoint.x : 0);
                return OptionsPage_Pair(build, art, i, frame) ? frame : NULL;
            }
            OptionsPage_Say(words, control->label, art->line > 0 ? art->line - frame->Width - art->words->SetPoint.x : 0);
            return frame;
        case OPTS_ROW:
            if (!(words = OptionsPage_Copy(panel, art->heading, control->cvar, "Label"))) return NULL;
            frame = control->kind == OPT_CHOICE ? OptionsPage_PopUp(panel, art->popup, control->cvar)
                                                : OptionsPage_Copy(panel, art->slider, control->cvar, "Slider");
            if (!frame) return NULL;
            OptionsPage_Place(frame, control->kind == OPT_CHOICE ? &art->popup_at : &art->slider_at, words);
            OptionsPage_Say(words, control->label, art->label);
            return words;
        default:
            snprintf(name, sizeof(name), "%sLine%u", build->page->name, (unsigned)i);
            words = OptionsPage_Copy(panel, line->kind == OPTL_NOTE ? art->note : art->heading, name, "");
            if (words) OptionsPage_Say(words, line->text, art->line);
            return words;
    }
}

/* Hangs a line below the last one. Retail's gap runs from edge to edge of labels one font size tall; a row is measured
 * from its middle, where its control stands, so a label of two lines (German Unit Shadows) leaves the rows in step. */
static inline void OptionsPage_Hang(frameDef_t *line, frameDef_t const *above, optionsShape_t const shape[2], optionsArt_t const *art) {
    float const half = art->heading->Font.Size * 0.5f;
    bool const from = shape[0] == OPTS_ROW, to = shape[1] == OPTS_ROW;
    line->AnyPointsSet = false;
    if (shape[0] == OPTS_PAIR || shape[1] == OPTS_PAIR) { /* from picture to picture, whose middles are the checkboxes' */
        float const over = (art->pair.height - art->check->Height) / 2;
        UI_SetPoint(line, FRAMEPOINT_TOPLEFT, above, FRAMEPOINT_BOTTOMLEFT, 0,
                    -OPTIONS_PAIR_GAP - over * (float)((shape[0] == OPTS_PAIR) + (shape[1] == OPTS_PAIR)));
        return;
    }
    UI_SetPoint(line, to ? FRAMEPOINT_LEFT : FRAMEPOINT_TOPLEFT, above, from ? FRAMEPOINT_LEFT : FRAMEPOINT_BOTTOMLEFT, 0,
                art->gap[shape[0]][shape[1]] - half * (float)(from + to));
}

/* The page's title and lines under its panel. False when this screen's FDF lacks a frame, which was reported. */
static inline bool OptionsPage_Build(optionsBuild_t const *build, optionsArt_t const *art) {
    optionsPage_t const *page = build->page;
    frameDef_t *title = build->title ? build->title : OptionsPage_Copy(build->panel, art->title, page->name, "Title");
    frameDef_t *above = NULL, *line;
    optionsShape_t shape[2] = { OPTS_WORDS }; /* the line above and this one */
    if (!title) return false;
    if (page->title) UI_SetText(title, "%s", page->title);
    FOR_LOOP(i, page->count) {
        shape[1] = OptionsPage_Shape(&page->lines[i]);
        if (page->lines[i].flags & art->skip) continue;
        if (!(line = OptionsPage_Line(build, art, i))) return false;
        if (above && art->beside.slot && (page->lines[i].flags & OPTF_BESIDE)) {
            UI_TakePlace(line, art->beside.slot, art->beside.on, above);
            continue; /* the next line hangs from the left one */
        }
        if (above) OptionsPage_Hang(line, above, shape, art);
        else if (build->first.slot) UI_TakePlace(line, build->first.slot, build->first.on, build->first.to);
        else UI_TakePlace(line, art->first, art->title, title);
        above = line, shape[0] = shape[1];
    }
    return true;
}

/* Hide what retail's panel holds but the frames to keep: its rows set nothing the engine has. */
static inline void OptionsPage_Clear(frameDef_t const *panel, frameDef_t *const *keep, uint32_t count) {
    FOR_LOOP(i, MAX_UI_CLASSES) {
        uint32_t k = 0;
        if (!frames[i].inuse || frames[i].Parent != panel) continue;
        while (k < count && keep[k] != &frames[i]) k++;
        if (k == count) UI_SetHidden(&frames[i], true);
    }
}

/* ---- A page's button ---- */

#endif
