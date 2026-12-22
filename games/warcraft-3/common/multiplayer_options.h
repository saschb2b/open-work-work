#ifndef MULTIPLAYER_OPTIONS_H
#define MULTIPLAYER_OPTIONS_H

/* The Multiplayer page both Options screens offer beyond 1.29.2: the main menu's (menu/screens/options_graphics.c) and
 * the in-game Esc dialog's (game/hud/hud_menu_video.c). One list and one builder, so the two say and set the same
 * (docs/gameplay-and-sound-options.md#multiplayer-page). No FDF has the page: its lines are copies of the Gameplay
 * page's frames, spaced as that page spaces its own. */

#include "common/options_controls.h"
#include "common/stb_fdf.h"

/* What a line is: words over a group of checkboxes, a checkbox with its control's words beside it, or a remark. */
typedef enum { OPTL_HEADING, OPTL_CHECK, OPTL_NOTE, OPTL_KINDS } optionsLineKind_t;

/* One line. Its frame is <name>, a checkbox's <name>CheckBox and the words beside it <name>Label. */
typedef struct {
    optionsLineKind_t kind;
    cstring_t name, text;       /* text: NULL for a checkbox, whose words are its control's label */
    optionsControlId_t control; /* a checkbox's */
} optionsLine_t;

/* The page from the top. In a game a line ends at about 36 letters. */
static optionsLine_t const multiplayer_lines[] = {
    { OPTL_HEADING, "AllyPlansHeading", "Show me what my allies are planning:" },
    { OPTL_CHECK, "AllyCursors", NULL, OPTC_ALLY_CURSORS },
    { OPTL_CHECK, "AllyOrders", NULL, OPTC_ALLY_ORDERS },
    { OPTL_CHECK, "AllySelections", NULL, OPTC_ALLY_SELECTIONS },
    { OPTL_HEADING, "SharePlansHeading", "Show my allies what I am planning:" },
    { OPTL_CHECK, "SharePlans", NULL, OPTC_SHARE_PLANS },
    { OPTL_NOTE, "SharePlansNote", "Enemies and observers see none of it." },
};
#define MULTIPLAYER_LINE_COUNT (sizeof(multiplayer_lines) / sizeof(*multiplayer_lines)) // lines; the page's, from the top

/* The frames of one screen's Gameplay page the lines are copied from. */
typedef struct {
    frameDef_t const *title, *label; /* the page's title, and the words beside a checkbox */
    struct {
        frameDef_t const *frame;     /* copied for a line of this kind */
        frameDef_t const *slot, *on; /* its place below the line above: slot's, which hangs from `on` there */
    } kind[OPTL_KINDS];
} optionsLineArt_t;

/* The checkbox of a line under the page's panel; NULL for a line of words. */
static inline frameDef_t *OptionsLine_CheckBox(frameDef_t *panel, optionsLine_t const *line) {
    char name[sizeof(((frameDef_t *)0)->Name)];
    snprintf(name, sizeof(name), "%sCheckBox", line->name);
    return line->kind == OPTL_CHECK ? UI_FindChildFrame(panel, name) : NULL;
}

/* A copy of one of the art's frames under the panel, by a name of its own: UI_FindFrame answers with the first. */
static inline frameDef_t *OptionsLine_Copy(frameDef_t *panel, frameDef_t const *source, cstring_t name, cstring_t part) {
    frameDef_t *copy = source ? UI_CloneFrameTree(source, panel) : NULL;
    if (copy) snprintf(copy->Name, sizeof(copy->Name), "%s%s", name, part);
    else fprintf(stderr, "Options: no frame to make %s%s from\n", name, part);
    return copy;
}

/* The page under `panel`: its title and lines, each made after the one it hangs from, since an in-game window resolves
 * an anchor only to a frame it wrote before. The first line keeps its own place, below the title or the dialog's edge.
 * False when this screen's FDF lacks a frame. */
static inline bool OptionsLine_BuildPage(frameDef_t *panel, optionsLineArt_t const *art, cstring_t title) {
    frameDef_t *above = OptionsLine_Copy(panel, art->title, "MultiplayerTitle", "");
    if (!above) return false;
    UI_SetText(above, "%s", title);
    FOR_LOOP(i, MULTIPLAYER_LINE_COUNT) {
        optionsLine_t const *def = &multiplayer_lines[i];
        bool const check = def->kind == OPTL_CHECK;
        frameDef_t *line = OptionsLine_Copy(panel, art->kind[def->kind].frame, def->name, check ? "CheckBox" : ""), *words = line;
        if (!line) return false;
        if (!i) UI_TakePlace(line, line, art->title, above);
        else UI_TakePlace(line, art->kind[def->kind].slot, art->kind[def->kind].on, above);
        if (check) {
            if (!(words = OptionsLine_Copy(panel, art->label, def->name, "Label"))) return false;
            UI_TakePlace(words, words, art->kind[OPTL_CHECK].frame, line);
        }
        UI_SetText(words, "%s", check ? options_controls[def->control].label : def->text);
        above = line;
    }
    return true;
}

#endif
