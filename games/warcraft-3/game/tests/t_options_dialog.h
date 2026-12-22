#ifndef t_options_dialog_h
#define t_options_dialog_h

/* The in-game Options dialog as a test opens it (t_options_pages.c): 1.29.2's EscMenuOptionsPanel.fdf in shape, the
 * pages UI_LoadHudMenu makes of it, and a connected player whose commands show them. The tests of the dialog's pages
 * and of single settings on them share it. */

#include "../g_local.h"
#include "../hud/hud_menu_options.h"

#define OPT_DIALOG_TREE 256 // frames; more than the dialog shows at once

/* What opt_dialog_begin replaces, put back by opt_dialog_end. */
typedef struct {
    EscMenuMainPanelGame_t menu;
    EscMenuOptionsPanel_t options;
    gameClient_t *client;
    bool connected;
    __typeof__(gi.Write) write;
    __typeof__(gi.unicast) unicast;
    edict_t *player;
} optDialog_t;

/* Parses the fixture and points `o` at its frames, as EscMenuOptionsPanel_Load does; no page is made of them yet. */
bool opt_dialog_load(EscMenuOptionsPanel_t *o);
/* The dialog loaded into hud.options and its pages made, as UI_LoadHudMenu does; false when the fixture lacks a frame. */
bool opt_dialog_begin(optDialog_t *d);
void opt_dialog_end(optDialog_t *d);
/* The player's command, as a click on a button sends it: "wc3_menu_options_video", "wc3_menu_options_video hdr". */
void opt_dialog_command(optDialog_t const *d, cstring_t command);

/* True when every shown frame under root hangs from one a window writes before it. */
bool opt_anchors_resolve(frameDef_t const *root);
/* True when frame hangs from above: one of its vertical anchors is on it. */
bool opt_below(frameDef_t const *frame, frameDef_t const *above);
/* The shown frame under root with that action. */
frameDef_t *opt_action(frameDef_t const *root, cstring_t action);
/* The shown checkbox, slider or pop-up under root that sets a cvar on the client, whatever values its action names. */
frameDef_t *opt_control(frameDef_t const *root, cstring_t cvar);
/* The shown words beside a checkbox: the text centred on it. */
frameDef_t *opt_beside(frameDef_t const *root, frameDef_t const *box);
/* The words that name a setting: those beside its checkbox, or the label its slider or pop-up hangs from. */
frameDef_t *opt_label(frameDef_t const *root, cstring_t cvar);

#endif
