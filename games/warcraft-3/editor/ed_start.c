/*
 * ed_start.c - the Start panel (ed_start.h, docs/editor/start-page.md). World Editor 1.29.2 opens on a new map and has
 * no start page; a map downloaded to a folder the game does not read could only be opened by moving it first. Unity
 * Hub and Unreal's Project Browser open on the projects worked on last: the editor's centre, while no map is open,
 * lists the recent maps (ed_recent.c) first, as what is touched every session sits one click away (the game-design
 * skill's menus-and-screens page, "chunk by frequency"), above New, Open and Open Map File, and a map file dropped
 * onto the window opens wherever it lies. A file from outside the game's folders is copied into the user's Maps
 * folder first (editorImport_t.ImportMap, as a map dropped onto the game's menu is): the download is never written.
 */
#include "ed_start.h"
#include "ed_newmap.h"
#include "ed_recent.h"
#include "ed_search.h"
#include "ed_workspace.h"
#include <stdio.h>

#define ED_START_W 560.0f   // pixels; the card's width at most: a recent map's path and the three buttons in a row
#define ED_START_PAD 16.0f  // pixels; the card's inner margin and its distance from the centre's edges
#define ED_START_DROP_H 40.0f // pixels; the drop hint's two wrapped lines at the editor's font

bool Ed_StartFile(cstring_t disk) {
    PATHSTR path;
    if (!ed.ei.ImportMap(disk, path, sizeof(path)))
        return Ed_Fail(S_ERROR_CANTOPEN, disk, "not a map file (.w3m or .w3x) the game reads, or the user's Maps "
                       "folder does not take it"), false;
    snprintf(ed.pending, sizeof(ed.pending), "%s", path);
    Ed_Ask(AFTER_OPEN);
    return true;
}

void Ed_StartPick(void) {
    PATHSTR disk;
    if (ed.ei.PickMapFile(disk, sizeof(disk))) Ed_StartFile(disk);
}

/* The recent maps as rows, a click opening one; a line saying where they come from while there are none. */
static void Ed_StartRecent(struct nk_context *nk) {
    edpTheme_t const *t = Edp_Theme();
    nk_layout_row_dynamic(nk, EDP_ROW_H, 1);
    nk_label_colored(nk, ED_START_RECENT, NK_TEXT_LEFT, t->text_muted);
    if (!Ed_RecentCount()) nk_label_colored(nk, ED_START_NONE, NK_TEXT_LEFT, t->text_disabled);
    FOR_LOOP(i, Ed_RecentCount()) {
        if (!nk_select_label(nk, Ed_RecentPath(i), NK_TEXT_LEFT, false)) continue;
        snprintf(ed.pending, sizeof(ed.pending), "%s", Ed_RecentPath(i));
        Ed_Ask(AFTER_OPEN);
        return; /* opening it reorders the list */
    }
}

void Ed_StartFrame(void) {
    struct nk_context *nk = ed.nk;
    if (ed.doc.open || ed.dialog != DLG_NONE) return; /* a dialog (Open's own list, New Map) has the centre alone */
    struct nk_rect const c = Ed_WorkspaceCenterRect();
    float const w = MIN(ED_START_W, c.w - 2 * ED_START_PAD);
    float const h = 3 * EDP_ROW_H + ED_START_DROP_H + (float)(MAX(Ed_RecentCount(), 1) + 1) * (EDP_ROW_H + 4) + 4 * ED_START_PAD;
    struct nk_rect const r = nk_rect(c.x + (c.w - w) / 2, c.y + MAX(ED_START_PAD, (c.h - h) / 3), w, MIN(h, c.h));
    nk_flags const fl = NK_WINDOW_BORDER | (Edp_PaletteIsOpen() ? NK_WINDOW_NO_INPUT : 0);
    if (w > 0 && nk_begin(nk, "ed_start", r, fl)) {
        nk_layout_row_dynamic(nk, EDP_ROW_H, 1);
        nk_label(nk, Ed_Text(S_APPNAME), NK_TEXT_LEFT);
        nk_layout_row_dynamic(nk, EDP_ROW_H, 3);
        if (Edp_ButtonAccent(nk, Ed_Text(S_MENU_NEW))) Ed_CmdNewMap();
        if (nk_button_label(nk, Ed_Text(S_MENU_OPEN))) Ed_CmdOpen();
        if (nk_button_label(nk, ED_START_OPENFILE)) Ed_StartPick();
        nk_layout_row_dynamic(nk, ED_START_DROP_H, 1);
        nk_label_colored_wrap(nk, ED_START_DROP, Edp_Theme()->text_muted);
        Ed_StartRecent(nk);
    }
    nk_end(nk);
}
