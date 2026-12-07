/*
 * ed_module.h - what the Module menu's windows of whole map files share (ed_module.c): the Import Manager
 * (ed_import.h) and the Sound Editor (ed_sound.h). A window between the toolbar and the status bar with a menu bar of
 * its own, the keys of its items, a question with Yes and No, a prompt for one line, a dialog's text field, a tree
 * row, and World Editor's format strings filled without handing the data's text to printf.
 */
#ifndef ed_module_h
#define ed_module_h

#include "ed_filecmd.h"
#include "ed_escape.h"

#define ED_MOD_PAD 12.0f    // pixels; left and right of a menu title, and around a menu's items
#define ED_MOD_INDENT 16.0f // pixels; a tree row's step to the right for each level, as the Object Editor's
#define ED_MOD_LINES 6      // lines a question shows: its text is cut at each |n; a longer one is logged
#define ED_MOD_TEXT (2 * ED_MAX_STRING + MAX_PATHLEN) // bytes; a question or an error with a path and a count in it
#define ED_MOD_KEYS 0.3f    // of a menu's width; the column an item's key stands in, as the Object Editor's

/* One item of a module window's menu: its text (a string of the module, as shown), its key, what it runs and whether
 * it can. A table of them per menu is the module's (ed_import.c, ed_sound.c). */
typedef struct {
    cstring_t text;
    SDL_Keycode key;
    uint16_t mods;
    void (*run)(void);
    bool (*can)(void);
} edModItem_t;

typedef struct {
    edString_t title;
    edModItem_t const *items;
    uint32_t count;
} edModMenu_t;

/* One argument of a World Editor format string: kind is the conversion it fills ('s' a text, 'd' a whole number,
 * 'f' a number with the string's own precision), n the number. */
typedef struct {
    char kind;
    double n;
    cstring_t s;
} edArg_t;

/* A World Editor string longer than ED_MAX_STRING (a tip), quotes taken off; the key, logged, when the data has none. */
void Ed_ModLong(stbIniCache_t const *ini, cstring_t key, char *out, size_t size);
/* fmt with its conversions filled in order from args; one that no argument fits stays as written. */
void Ed_ModFormat(char *out, size_t size, cstring_t fmt, edArg_t const *args, uint32_t count);
/* What went wrong, in World Editor's words on the status bar, with the detail in the log. */
void Ed_ModSay(cstring_t text, cstring_t detail);
/* The window, in front when *front (the Module menu opened it). End is true when its close box was pressed. */
bool Ed_ModBegin(cstring_t id, cstring_t title, bool *front);
bool Ed_ModEnd(cstring_t id);
void Ed_ModMenu(edModMenu_t const *menus, uint32_t count);
/* A key press while the window is the active one: the item with that key runs when it can. True when one did. */
bool Ed_ModKeys(cstring_t id, edModMenu_t const *menus, uint32_t count, SDL_Event const *e);
/* A tree row at a depth: a node with its open or closed mark (symbol, an nk_symbol_type), or a leaf (-1). True when
 * a click changed its choice; *twice when it was double clicked. */
bool Ed_ModTreeRow(uint32_t depth, cstring_t text, int symbol, bool chosen, bool *twice);
/* A dialog's text field, focused when *focus (the dialog opened); true when Enter was pressed in it. */
bool Ed_ModField(struct nk_rect r, char *buf, int size, bool *focus);
/* World Editor's question under its name with Yes and No, as wide as its longest line: 0 Yes, 1 No (or Escape), -1
 * while it is up. */
int Ed_ModAsk(cstring_t id, cstring_t text);
/* [StringDialog] with one field under a title: 0 OK (or Enter), 1 Cancel, -1 while it is up. */
int Ed_ModPrompt(cstring_t id, cstring_t title, char *buf, int size, bool *focus);

#endif
