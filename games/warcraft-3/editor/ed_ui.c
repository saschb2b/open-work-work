/*
 * ed_ui.c - the editor's own window parts: the menu bar (File, Edit, View), the Open, Save As and unsaved-changes
 * dialogs, the status bar, keyboard shortcuts and test-play. Menu items are a table: each runs one action, and its key
 * runs the same action from the keyboard.
 */
#include "ed_local.h"
#include <ctype.h>

#define ED_ITEM_H 24.0f    // pixels; a menu item's or a list row's height
#define ED_MENU_W 56.0f    // pixels; a menu title's width in the bar
#define ED_POPUP_W 240.0f  // pixels; an open menu's width
#define ED_DIALOG_W 560.0f // pixels; the dialogs' width
#define ED_LIST_H 300.0f   // pixels; the Open dialog's map list
#define ED_PAD 6.0f        // pixels; Nuklear's window padding and spacing around a menu's rows

typedef struct {
    cstring_t label, keys;   /* keys: the shortcut as the menu shows it */
    SDL_Keycode key;         /* with Ctrl, unless it is Delete */
    void (*run)(void);
    bool (*can)(void);       /* NULL: always */
} edItem_t;

static void Ed_CmdOpen(void);
static void Ed_CmdSave(void);
static void Ed_CmdSaveAs(void);
static void Ed_CmdQuit(void);
static void Ed_CmdDelete(void);
static bool Ed_HasMap(void);
static bool Ed_HasSelection(void);

static edItem_t const ed_file_items[] = {
    { "Open...", "Ctrl+O", SDLK_o, Ed_CmdOpen, NULL },
    { "Save", "Ctrl+S", SDLK_s, Ed_CmdSave, Ed_HasMap },
    { "Save As...", "", 0, Ed_CmdSaveAs, Ed_HasMap },
    { "Test Map", "Ctrl+F9", SDLK_F9, Ed_TestPlay, Ed_HasMap },
    { "Quit", "Ctrl+Q", SDLK_q, Ed_CmdQuit, NULL },
};

static edItem_t const ed_edit_items[] = {
    { "Undo", "Ctrl+Z", SDLK_z, Ed_Undo, Ed_CanUndo },
    { "Redo", "Ctrl+Y", SDLK_y, Ed_Redo, Ed_CanRedo },
    { "Delete", "Del", SDLK_DELETE, Ed_CmdDelete, Ed_HasSelection },
};

static struct {
    cstring_t title;
    edItem_t const *items;
    uint32_t count;
} const ed_menus[] = {
    { "File", ed_file_items, sizeof(ed_file_items) / sizeof(*ed_file_items) },
    { "Edit", ed_edit_items, sizeof(ed_edit_items) / sizeof(*ed_edit_items) },
};

static bool Ed_HasMap(void) { return ed.doc.open; }
static bool Ed_HasSelection(void) { return ed.doc.open && ed.sel.index >= 0; }
static void Ed_CmdDelete(void) { Ed_Delete(ed.sel.layer, (uint32_t)ed.sel.index); }
static void Ed_CmdQuit(void) { Ed_Ask(AFTER_QUIT); }

static void Ed_ListMap(cstring_t path, void *user) {
    if (ed.num_maps < ED_MAX_MAPS) snprintf(ed.maps[ed.num_maps++], sizeof(*ed.maps), "%s", path);
    (void)user;
}

static void Ed_CmdOpen(void) {
    if (!ed.maps && !(ed.maps = malloc(ED_MAX_MAPS * sizeof(*ed.maps)))) {
        Ed_Fail("Out of memory for the map list");
        return;
    }
    ed.num_maps = 0;
    ed.ei.FS_ListMaps(Ed_ListMap, NULL);
    ed.name[0] = '\0';
    ed.dialog = DLG_OPEN, ed.focus = true;
}

/* Save As suggests the map's own name below Maps, where a map inside an archive is saved as a copy. */
static void Ed_CmdSaveAs(void) {
    cstring_t const back = strrchr(ed.doc.path, '\\'), fore = strrchr(ed.doc.path, '/');
    cstring_t const base = back > fore ? back + 1 : fore ? fore + 1 : ed.doc.path;
    int const len = ed.doc.disk[0] ? snprintf(ed.name, sizeof(ed.name), "%s", ed.doc.path)
                                   : snprintf(ed.name, sizeof(ed.name), "Maps\\%s", base);
    if (len >= (int)sizeof(ed.name)) ed.name[0] = '\0'; /* no suggestion rather than a cut one */
    ed.dialog = DLG_SAVE_AS, ed.focus = true;
}

static void Ed_CmdSave(void) {
    if (!ed.doc.disk[0]) Ed_CmdSaveAs();
    else Ed_Save();
}

/* What waited for the unsaved-changes question, now that it is answered (or there was nothing to ask). */
static void Ed_Finish(void) {
    edAfter_t const after = ed.after;
    ed.after = AFTER_NONE, ed.dialog = DLG_NONE;
    if (after == AFTER_OPEN) Ed_Open(ed.pending);
    else if (after == AFTER_QUIT) ed.quit = true;
}

void Ed_Ask(edAfter_t after) {
    ed.after = after;
    if (Ed_Dirty()) ed.dialog = DLG_DISCARD;
    else Ed_Finish();
}

void Ed_Shortcut(SDL_Event const *e) {
    bool const ctrl = e->key.keysym.mod & KMOD_CTRL;
    if (e->key.keysym.sym == SDLK_ESCAPE) ed.sel.index = -1;
    FOR_LOOP(m, sizeof(ed_menus) / sizeof(*ed_menus)) FOR_LOOP(i, ed_menus[m].count) {
        edItem_t const *it = &ed_menus[m].items[i];
        if (it->key && it->key == e->key.keysym.sym && ctrl == (it->key != SDLK_DELETE) && (!it->can || it->can())) {
            it->run();
            return;
        }
    }
}

/* Test-play: the document as it is now, written as Maps\Test\<name> in the user's folder, started in the game as a
 * process of its own. The document keeps its own path and its unsaved state. */
void Ed_TestPlay(void) {
    PATHSTR test;
    cstring_t const *args;
    uint32_t count;
    cstring_t const back = strrchr(ed.doc.path, '\\'), fore = strrchr(ed.doc.path, '/');
    cstring_t const base = back > fore ? back + 1 : fore ? fore + 1 : ed.doc.path;
    if (snprintf(test, sizeof(test), "Maps\\Test\\%s", base) >= (int)sizeof(test)) {
        Ed_Fail("%s: the name is too long for a test copy", base);
        return;
    }
    if (!Ed_WriteCopy(test) || !Ed_TestPlayArgs(test, &args, &count)) return;
    if (ed.ei.StartGame(args, count)) Ed_Status("Test-play started with %s", test);
    else Ed_Fail("The game did not start for %s", test);
}

static void Ed_Menu(edItem_t const *items, uint32_t count) {
    FOR_LOOP(i, count) {
        bool const can = !items[i].can || items[i].can();
        nk_layout_row(ed.nk, NK_DYNAMIC, ED_ITEM_H, 2, (float[]){ 0.66f, 0.34f });
        if (!can) nk_widget_disable_begin(ed.nk);
        bool const hit = nk_menu_item_label(ed.nk, items[i].label, NK_TEXT_LEFT);
        nk_label(ed.nk, items[i].keys, NK_TEXT_RIGHT);
        if (!can) nk_widget_disable_end(ed.nk);
        if (hit) items[i].run();
    }
}

/* The bars' window flags. While a dialog is up they take no input: Nuklear makes the window under a resting pointer
 * its active one, and every other window read-only, so with the pointer on a bar the dialog's field took no typing. */
static nk_flags Ed_BarFlags(void) { return NK_WINDOW_NO_SCROLLBAR | (ed.dialog != DLG_NONE ? NK_WINDOW_NO_INPUT : 0); }

/* The menus; while a dialog is up they are shown greyed and do not open. */
static void Ed_MenuBar(void) {
    struct nk_context *nk = ed.nk;
    bool const modal = ed.dialog != DLG_NONE;
    if (nk_begin(nk, "menubar", nk_rect(0, 0, (float)ed.window.width, ED_MENU_H), Ed_BarFlags())) {
        if (modal) nk_widget_disable_begin(nk);
        nk_menubar_begin(nk);
        nk_layout_row_static(nk, ED_MENU_H - 2 * ED_PAD, (int)ED_MENU_W, 3);
        FOR_LOOP(m, sizeof(ed_menus) / sizeof(*ed_menus)) {
            float const h = ed_menus[m].count * (ED_ITEM_H + ED_PAD) + 3 * ED_PAD;
            if (!nk_menu_begin_label(nk, ed_menus[m].title, NK_TEXT_CENTERED, nk_vec2(ED_POPUP_W, h))) continue;
            Ed_Menu(ed_menus[m].items, ed_menus[m].count);
            nk_menu_end(nk);
        }
        if (nk_menu_begin_label(nk, "View", NK_TEXT_CENTERED, nk_vec2(ED_POPUP_W, LAYER_COUNT * (ED_ITEM_H + ED_PAD) + 3 * ED_PAD))) {
            nk_layout_row_dynamic(nk, ED_ITEM_H, 1);
            FOR_LOOP(i, LAYER_COUNT) nk_checkbox_label(nk, ed_places[i].name, &ed.layers[i]);
            nk_menu_end(nk);
        }
        nk_menubar_end(nk);
        if (modal) nk_widget_disable_end(nk);
    }
    nk_end(nk);
}

static void Ed_StatusBar(void) {
    struct nk_context *nk = ed.nk;
    char doc[MAX_PATHLEN + 64] = "No map";
    float const y = (float)ed.window.height - ED_STATUS_H;
    if (ed.doc.open) {
        edList_t const *doodads = Ed_List(LAYER_DOODADS), *units = Ed_List(LAYER_UNITS);
        snprintf(doc, sizeof(doc), "%s%s   %u doodads, %u units", ed.doc.path, Ed_Dirty() ? " *" : "",
                 doodads ? ARRAY_COUNT(doodads->recs) : 0, units ? ARRAY_COUNT(units->recs) : 0);
    }
    if (nk_begin(nk, "status", nk_rect(0, y, (float)ed.window.width, ED_STATUS_H), Ed_BarFlags())) {
        nk_layout_row_dynamic(nk, ED_STATUS_H - 2 * ED_PAD, 2);
        nk_label(nk, ed.crowded ? "Zoom in: not every marker fits in one frame" : ed.status, NK_TEXT_LEFT);
        nk_label(nk, doc, NK_TEXT_RIGHT);
    }
    nk_end(nk);
}

/* A dialog window in the middle of the window, in front; false when it is not shown this frame. */
static bool Ed_DialogBegin(cstring_t title, float height) {
    struct nk_rect const r = nk_rect((ed.window.width - ED_DIALOG_W) * 0.5f, (ed.window.height - height) * 0.5f,
                                     ED_DIALOG_W, height);
    bool const shown = nk_begin(ed.nk, title, r, NK_WINDOW_BORDER | NK_WINDOW_TITLE | NK_WINDOW_NO_SCROLLBAR);
    nk_window_set_focus(ed.nk, title);
    return shown;
}

/* The name field of Open and Save As, focused when the dialog opens; true when Enter was pressed in it. Not in a frame
 * with a mouse press, such as the menu click that opened the dialog: Nuklear would hand the focus to where that press
 * was, away from the field. */
static bool Ed_NameField(void) {
    struct nk_mouse_button const *left = &ed.nk->input.mouse.buttons[NK_BUTTON_LEFT];
    if (ed.focus && !(left->clicked && left->down)) nk_edit_focus(ed.nk, NK_EDIT_FIELD), ed.focus = false;
    nk_layout_row_dynamic(ed.nk, ED_ITEM_H + 4, 1);
    return nk_edit_string_zero_terminated(ed.nk, NK_EDIT_FIELD | NK_EDIT_SIG_ENTER, ed.name, sizeof(ed.name), NULL) &
           NK_EDIT_COMMITED;
}

static bool Ed_Matches(cstring_t path, cstring_t filter) {
    for (cstring_t p = path; *p; p++) {
        size_t i = 0;
        while (filter[i] && p[i] && tolower((unsigned char)p[i]) == tolower((unsigned char)filter[i])) i++;
        if (!filter[i]) return true;
    }
    return !*filter;
}

static void Ed_OpenMap(cstring_t path) {
    snprintf(ed.pending, sizeof(ed.pending), "%s", path);
    ed.dialog = DLG_NONE;
    Ed_Ask(AFTER_OPEN);
}

/* Open: a filter that is also a path field, the maps the game can start, Open and Cancel. */
static void Ed_OpenDialog(void) {
    struct nk_context *nk = ed.nk;
    if (Ed_DialogBegin("Open Map", ED_LIST_H + 5 * ED_ITEM_H + 6 * ED_PAD)) {
        bool open = Ed_NameField();
        nk_layout_row_dynamic(nk, ED_LIST_H, 1);
        if (nk_group_begin(nk, "maps", NK_WINDOW_BORDER)) {
            nk_layout_row_dynamic(nk, ED_ITEM_H, 1);
            FOR_LOOP(i, ed.num_maps) {
                if (!Ed_Matches(ed.maps[i], ed.name)) continue;
                if (nk_button_label(nk, ed.maps[i])) Ed_OpenMap(ed.maps[i]);
            }
            nk_group_end(nk);
        }
        nk_layout_row_dynamic(nk, ED_ITEM_H + 4, 2);
        open |= nk_button_label(nk, "Open");
        if (nk_button_label(nk, "Cancel")) ed.dialog = DLG_NONE;
        if (open && ed.name[0]) Ed_OpenMap(ed.name);
    }
    nk_end(nk);
}

static void Ed_SaveAsDialog(void) {
    struct nk_context *nk = ed.nk;
    if (Ed_DialogBegin("Save Map As", 5 * ED_ITEM_H + 6 * ED_PAD)) {
        nk_layout_row_dynamic(nk, ED_ITEM_H, 1);
        nk_label(nk, "A map path below Maps, saved in your own folder:", NK_TEXT_LEFT);
        bool save = Ed_NameField();
        nk_layout_row_dynamic(nk, ED_ITEM_H + 4, 2);
        save |= nk_button_label(nk, "Save");
        if (nk_button_label(nk, "Cancel")) ed.dialog = DLG_NONE, ed.after = AFTER_NONE;
        if (save && Ed_SaveAs(ed.name)) {
            ed.dialog = DLG_NONE;
            if (ed.after != AFTER_NONE) Ed_Finish();
        }
    }
    nk_end(nk);
}

/* Unsaved changes before Open or Quit: Save (then go on), Discard (go on), Cancel (stay). */
static void Ed_DiscardDialog(void) {
    struct nk_context *nk = ed.nk;
    if (Ed_DialogBegin("Unsaved Changes", 4 * ED_ITEM_H + 6 * ED_PAD)) {
        nk_layout_row_dynamic(nk, ED_ITEM_H, 1);
        nk_labelf(nk, NK_TEXT_LEFT, "Save the changes to %s?", ed.doc.path);
        nk_layout_row_dynamic(nk, ED_ITEM_H + 4, 3);
        if (nk_button_label(nk, "Save")) {
            if (!ed.doc.disk[0]) Ed_CmdSaveAs();
            else if (Ed_Save()) Ed_Finish();
        }
        if (nk_button_label(nk, "Discard")) Ed_Finish();
        if (nk_button_label(nk, "Cancel")) ed.dialog = DLG_NONE, ed.after = AFTER_NONE;
    }
    nk_end(nk);
}

void Ed_UIFrame(void) {
    Ed_MenuBar();
    Ed_StatusBar();
    if (ed.dialog == DLG_OPEN) Ed_OpenDialog();
    else if (ed.dialog == DLG_SAVE_AS) Ed_SaveAsDialog();
    else if (ed.dialog == DLG_DISCARD) Ed_DiscardDialog();
}
