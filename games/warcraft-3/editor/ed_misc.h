/*
 * ed_misc.h - World Editor's Gameplay Constants and Game Interface (ed_misc.c, docs/editor/gameplay-constants.md): the
 * Advanced menu's two items open one dialog, WorldEditLayout.txt's [MiscDataDialog], on war3mapMisc.txt or
 * war3mapSkin.txt: "use custom" data, every field of the kind's metadata by its World Editor name with its value, a
 * changed one marked, Edit Value and Reset Value, values as raw data. OK is one edit (CMD_MISC) of the file and
 * war3map.wts. The fields and values come from games/warcraft-3/common/w3_misc.c, as maptool -misc reads them.
 * ed_ui.c puts the items in the menu and draws the dialog, ed_doc.c runs the edit, ed_we.c has it read its data.
 */
#ifndef ed_misc_h
#define ed_misc_h

#include "ed_props.h"
#include "games/warcraft-3/common/w3_misc.h"

/* The strings each kind has a key for (ed_misc_kind_keys): the check box and the value dialog's title ("%s" the
 * field). */
typedef enum { MK_USECUSTOM, MK_EDITVALUE, MK_COUNT } edMiscKindText_t;

/* The strings both kinds share (ed_misc_keys): the list's column heads, the two buttons, the raw data box. */
typedef enum { MS_FIELDNAME, MS_FIELDVALUE, MS_EDIT, MS_RESET, MS_RAW, MS_COUNT } edMiscText_t;

/* [MiscDataDialog]'s numbers, in pixels (ed_misc_layout): the dialog, the "use custom" box from the top left, the raw
 * data box from the bottom left, the list's border, where the list begins, a button's height and the room below the
 * list. */
typedef struct { int32_t dlg[2], custom[2], raw[2], border, list_y, button_h, bottom_h; } edMiscLayout_t;

/* Gameplay Constants and Game Interface, ed_misc.c's: each kind's data, read with World Editor's strings, and the
 * dialog while it is up. */
typedef struct {
    w3MiscData_t data[W3M_KINDS];
    char (*labels[W3M_KINDS])[ED_MAX_STRING]; /* each field's World Editor name, by the data's field order */
    uint32_t *order[W3M_KINDS];               /* the fields by name */
    char text[W3M_KINDS][MK_COUNT][ED_MAX_STRING], shared[MS_COUNT][ED_MAX_STRING];
    edMiscLayout_t lay;
    w3MiscKind_t kind;      /* the dialog's */
    blobFile_t *work;       /* a copy of the map's file, empty when it has none: what the dialog edits */
    wtsFile_t *wts;         /* a copy of war3map.wts; NULL when the map has none or keeps it as read */
    edBytes_t before[2];    /* the map's file and war3map.wts as the dialog opened */
    bool had;               /* the map had the file */
    bool custom;            /* "use custom": off, OK takes the file out of the map */
    bool raw;               /* keys and stored values show */
    int32_t sel;            /* the chosen field, an index of the data's fields; -1: none */
    bool editing, focus;    /* the value dialog is up; its text field takes the keyboard on its next frame */
    char value[W3M_MAX_VALUE];
} edMisc_t;

extern edMisc_t edmi;

/* CMD_MISC, Gameplay Constants' or Game Interface's edit: the kind's file and war3map.wts as bytes before and after
 * OK, which undo and redo put into the document; has: the map held the kind's file then. The command's layer is the
 * kind too, which names it in the Edit menu. The command owns the bytes. */
struct edMiscCmd {
    w3MiscKind_t kind;
    edBytes_t file[2][2];
    bool has[2];
};

void Ed_LoadMisc(stbIniCache_t const *strings);
void Ed_MiscLayout(stbIniCache_t const *layout);
void Ed_FreeMisc(void);
void Ed_CmdGameConstants(void);
void Ed_CmdGameInterface(void);
void Ed_MiscFrame(void);
/* A field's value in the dialog, the map's own or else the standard one, as stored; true when it is the map's. */
bool Ed_MiscValue(uint32_t field, char *out, size_t size);
/* Edit Value's OK and Reset Value on the dialog's copy: false, on the status bar, for a value the field refuses. */
bool Ed_MiscSet(uint32_t field, cstring_t text);
void Ed_MiscReset(uint32_t field);
/* The dialog's OK and Cancel. */
void Ed_MiscOK(void);
void Ed_MiscCancel(void);
void Ed_MiscApply(struct edMiscCmd const *c, bool forward);
void Ed_MiscFree(struct edMiscCmd *c);

#endif
