/*
 * ed_object.h - World Editor's Object Editor (docs/editor/object-editor.md): a window as WorldEditLayout.txt's
 * [ObjectEditor] sizes it with a tab for each kind of object, the kind's standard and custom objects as a tree on the
 * left and the chosen object's fields on the right, every field the kind's *MetaData.slk lists with its World Editor
 * name and its value, a changed one marked, an upgrade's fields that have a value per level once for each level.
 * Changing or resetting a field, making a custom object (World Editor's new id), copying, pasting, resetting or
 * deleting one is one edit (CMD_OBJECTS) of the kind's object file and war3map.wts.
 * ed_object.c holds the data and the edits, ed_object_ui.c the window and its dialogs; the fields and values come from
 * games/warcraft-3/common/w3_objects.c, as maptool -objects reads them.
 */
#ifndef ed_object_h
#define ed_object_h

#include "ed_unit.h"
#include "ed_props.h"
#include "games/warcraft-3/common/w3_objects.h"

#define ED_OBJ_LEVELS 3     // tree levels between a root and an object: a unit's race, melee or campaign, and group;
                            // an ability's race and class, an upgrade's race alone
#define ED_OBJ_CLASSES 3    // nodes below a race in a tab with a list table: an ability's Units, Heroes and Items
#define ED_OBJ_MAX_OPEN 256 // tree nodes open at once; opening one more closes the oldest (logged)
#define ED_OBJ_LABEL (2 * ED_MAX_STRING + 4) // bytes; a field's "Category - Name", both World Editor strings
#define ED_OBJ_NUM 64       // bytes; a number field's value as text: "%.9g" of a float is 16 at most, kept wide
#define ED_OBJ_CHANGED_R 192   // a changed value's colour, red; Gameplay Constants' list marks with it too
#define ED_OBJ_CHANGED_B 192   // and blue: a purple apart from the list's text
#define ED_OBJ_TREE 0.38f      // the tree's share of the window's width (TODO: World Editor's is its code's, not compared)
#define ED_OBJ_UNDO 256        // bytes; an edit's name in the Edit menu (ed_object_undo.c), which is 320 pixels wide

/* What a number field makes of a typed text (Ed_ObjWithin, ed_object.c; the value dialog acts on it): no number, a
 * number within the field's limits, or one a limit cut. */
typedef enum { FIT_NAN, FIT_OK, FIT_CUT } edObjFit_t;

/* The strings each tab shows, a key per kind (ed_obj_kind_keys): the tab, the roots, the new object dialog's title
 * and base list, the text dialog's message, the list's column heads, the value dialog's title ("%s" the field), the
 * Edit menu's items and, for a kind with levels, a leveled field's prefix ("%d" its level). */
typedef enum {
    OK_TAB, OK_STANDARD, OK_CUSTOM, OK_CREATE, OK_BASE, OK_ENTERSTRING, OK_FIELDNAME, OK_FIELDVALUE, OK_EDITVALUE,
    OK_NEW, OK_DELETE, OK_COPY, OK_PASTE, OK_RESETSEL, OK_LEVEL, OK_COUNT
} edObjKindText_t;

/* The strings every tab shares (ed_obj_keys): a doodad's repeated field's suffix ("%d" its variation), the choice of
 * nothing for a field that can be empty, the new object's name; the View menu's raw data item, the Edit menu's Find
 * items, the Find dialog's title, label and case box, and Shift as a menu writes it before a key. */
typedef enum {
    OT_TITLE, OT_MODIFY, OT_RESET, OT_ENTERNUMBER, OT_TRUE, OT_FALSE, OT_DOODVAR, OT_NONE, OT_NAME,
    OT_RAW, OT_FIND, OT_FINDNEXT, OT_FINDPREV, OT_FINDTITLE, OT_FINDLABEL, OT_FINDCASE, OT_SHIFT, OT_COUNT
} edObjText_t;

/* A dialog of the window: a field's value (number, text, choice or flag), a new custom object's name and base, or
 * Find's text. */
typedef enum { OD_NONE, OD_FIELD, OD_NEW, OD_FIND } edObjDialog_t;

/* An object a tab lists: its id and base (its id for a standard one), the W3O_USE_* class its fields are picked by,
 * its name as the tree shows it, and where the tree puts it under its root (depth levels): units by race, melee or
 * campaign and group, items by class, destructables and doodads by category, upgrades by race (a choice of the race
 * field's type), abilities and buffs by race and class (ed_obj_classes), each an index of the matching names. A custom object of a base the tab does not list sits right
 * under its root (depth 0). */
typedef struct {
    uint32_t id, base;
    bool custom;
    uint8_t use, depth;
    uint8_t at[ED_OBJ_LEVELS];
    char name[2 * ED_MAX_STRING];
} edObj_t;

/* The Object Editor, ed_object.c's: the data of every kind, read with World Editor's strings, and the window's state. */
typedef struct {
    w3ObjEnums_t enums;
    w3ObjData_t data[W3O_KINDS];
    char (*labels[W3O_KINDS])[ED_OBJ_LABEL];       /* each field's "Category - Name", by the data's field order */
    uint16_t *named[W3O_KINDS];                   /* bytes of each label before its Name: the category and " - " */
    uint32_t *order[W3O_KINDS];                   /* common fields first, then by label */
    char (*choices)[ED_MAX_STRING];               /* every choice's string, the enums' types and choices in order */
    uint32_t num_choices;
    char text[W3O_KINDS][OK_COUNT][ED_MAX_STRING], shared[OT_COUNT][ED_MAX_STRING];
    char classes[W3O_KINDS][ED_OBJ_CLASSES][ED_MAX_STRING]; /* the nodes below a race (ed_obj_classes) */
    bool loaded, open;
    w3ObjKind_t tab;
    ARRAY(edObj_t, objs);                         /* the tab's objects, standard then custom, each by name */
    uint32_t opened[ED_OBJ_MAX_OPEN], num_open;   /* the open nodes' keys */
    int32_t sel;                                  /* the chosen object, an index of objs; -1: none */
    int32_t field;                                /* the chosen field, an index of the data's fields; -1: none */
    uint32_t level;                               /* the chosen field's level: a repeated or leveled field's 1 on,
                                                   * else 0 */
    edObjDialog_t dialog;
    char value[W3O_MAX_VALUE];                    /* OD_FIELD: the text field; OD_NEW: the name; OD_FIND: the text */
    int32_t choice;                               /* OD_FIELD: the choice picked; OD_NEW: the base, an index of objs */
    bool focus;                                   /* the dialog's text field takes the keyboard on its next frame */
    bool free;                                    /* OD_FIELD: the edit keeps to no limits (ed_object_limits.h) */
    uint32_t copied;                              /* Copy's object, 0: none; its kind is copy_kind */
    w3ObjKind_t copy_kind;
    bool front;                                   /* just opened: the window takes the keyboard on its next frame */
    bool raw;                                     /* Display Values As Raw Data: ids and stored values show */
    char find[ED_MAX_STRING];                     /* the text Find last looked for; empty: none yet */
    bool find_case;                               /* Find tells upper and lower case apart */
} edObjects_t;

extern edObjects_t edoe;

/* CMD_OBJECTS: the kind's object file and war3map.wts as bytes before and after the edit (empty: the map had no such
 * file then), which undo and redo decode into the document, and the edit's name in the Edit menu (ed_object_undo.c;
 * empty: World Editor's Object Editor). The command owns them. */
struct edObjCmd {
    w3ObjKind_t kind;
    edBytes_t file[2][2];
    char name[ED_OBJ_UNDO];
};

/* ed_object.c */
void Ed_LoadObjEditor(stbIniCache_t const *strings);
void Ed_FreeObjEditor(void);
void Ed_ObjOpen(void);
bool Ed_ObjCan(void);
void Ed_ObjTab(w3ObjKind_t tab);
objFile_t *Ed_ObjFile(w3ObjKind_t kind);
void Ed_ObjList(void);
uint32_t Ed_ObjKey(edObj_t const *o, uint32_t depth);
void Ed_ObjNode(edObj_t const *o, uint32_t depth, char *out, size_t size);
bool Ed_ObjIsOpen(uint32_t key);
void Ed_ObjToggle(uint32_t key, bool open);
void Ed_ObjSelect(int32_t i);
void Ed_ObjName(w3ObjKind_t kind, uint32_t id, uint32_t base, char *out, size_t size);
bool Ed_ObjColumn(w3ObjKind_t kind, edObj_t const *o, cstring_t column, char *out, size_t size);
uint8_t Ed_ObjUse(w3UnitKind_t kind);
void Ed_ObjLabel(uint32_t field, uint32_t level, char *out, size_t size);
/* Supply ED_OBJ_LABEL + ED_MAX_STRING bytes of scratch space for a resolved effect label. */
cstring_t Ed_ObjBaseLabel(w3ObjKind_t k, edObj_t const *o, uint32_t field, char *out);
bool Ed_ObjValue(edObj_t const *o, w3ObjField_t const *f, uint32_t level, char *out, size_t size);
void Ed_ObjShown(w3ObjField_t const *f, cstring_t value, char *out, size_t size);
bool Ed_ObjModified(edObj_t const *o, w3ObjField_t const *f, uint32_t level);
bool Ed_ObjFieldShown(edObj_t const *o, w3ObjField_t const *f);
bool Ed_ObjFieldFor(w3ObjKind_t kind, edObj_t const *o, w3ObjField_t const *f);
uint32_t Ed_ObjLevelsFor(w3ObjKind_t kind, edObj_t const *o);
uint32_t Ed_ObjLevels(edObj_t const *o);
bool Ed_ObjTft(void);
void Ed_ObjFill(char *out, size_t size, cstring_t fmt, cstring_t arg);
bool Ed_ObjSetField(edObj_t const *o, w3ObjField_t const *f, uint32_t level, cstring_t text);
bool Ed_ObjLimits(edObj_t const *o, w3ObjField_t const *f, cstring_t lim[2]);
edObjFit_t Ed_ObjWithin(edObj_t const *o, w3ObjField_t const *f, cstring_t text, bool free, char out[ED_OBJ_NUM]);
bool Ed_ObjSet(edObj_t const *o, w3ObjField_t const *f, uint32_t level, cstring_t text, bool free);
bool Ed_ObjResetField(edObj_t const *o, w3ObjField_t const *f, uint32_t level);
bool Ed_ObjNew(uint32_t base, cstring_t name, uint32_t id); /* id 0: World Editor's next free one */
bool Ed_ObjPaste(void);
bool Ed_ObjDelete(void);
bool Ed_ObjResetObject(void);
void Ed_ObjApply(struct edObjCmd const *c, bool forward);
void Ed_ObjFree(struct edObjCmd *c);
/* ed_object_ui.c */
void Ed_ObjFrame(void);
void Ed_ObjDialogFrame(void);
bool Ed_ObjShortcut(SDL_Event const *e);
bool Ed_ObjTextField(float x, float y, float w, float h);
void Ed_ObjClose(void);
void Ed_ObjReveal(void);
/* Another module's way to a value (#541's search): the chosen object's field of this id at a level, the list
 * scrolled to it and its value dialog open, as a double click on its row; false when no object is chosen or the tab
 * has no such field for it. */
bool Ed_ObjEditField(uint32_t id, uint32_t level);
/* ed_we.c: World Editor's strings, loaded until the data is freed; NULL when they do not parse */
stbIniCache_t const *Ed_Strings(void);
/* ed_unit.c: the Unit palette's objects again after the map's custom units and items changed */
void Ed_UnitCustoms(void);

#endif
