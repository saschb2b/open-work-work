/*
 * ed_tables.h - Advanced > Random Groups and Item Tables (ed_tables.c, ed_tables_set.c, ed_tables_items.c,
 * docs/editor/random-groups.md): World Editor 1.29.2's two dialogs on war3map.w3i's random unit tables and random item
 * tables, from UI\WorldEditLayout.txt's [RandomGroupsDialog], [RandomSetDialog], [ItemTablesDialog], [ItemTable] and
 * [UnitItemDialog] and UI\WorldEditStrings.txt. Their edit is the Scenario dialog's (ed_props.h): copies of the map's
 * files that Cancel drops; OK rewrites war3map.j's InitRandomGroups and item table functions (w3_jassgen_tables.c) and
 * makes one edit (CMD_PROPS). ed_ui.c puts the items in the menu and draws the dialog, ed_we.c has it read its data.
 */
#ifndef ed_tables_h
#define ed_tables_h

#include "ed_scen.h"

/* TODO: how many positions World Editor 1.29.2's menu offers is its code's, not compared. */
#define ED_TB_POSITIONS 10 // positions a random group has at most: the Positions menu's entries, a set's rows
#define ED_TB_NUM 12       // bytes; a number as a field or a column shows it, room for any uint32_t
#define ED_TB_ROWS 4096    // objects the chooser lists: 1.29.2's tables hold about 900 units and items in all
#define ED_TB_KINDS 3      // a position's types: units, buildings, items (war3map.w3i's 0, 1 and 2)
#define ED_TB_LEVELS 11    // the chooser's Any level menu at most: Any Level and the levels 0 to 9 a random item's id
                           // holds as one digit (ed_drops.c)

/* The dialogs' parts, each a key of a WorldEditLayout.txt section with _Pos and _Size after it (ed_tb_parts): the
 * Random Groups dialog's, the set dialog's (its row parts count from the row), the Item Tables dialog's, the item
 * table's (they count from the table) and the object chooser's. */
typedef enum {
    TB_RG_DLG, TB_RG_GROUPS_LABEL, TB_RG_GROUPS, TB_RG_ADD, TB_RG_DELETE, TB_RG_NAME_LABEL, TB_RG_NAME,
    TB_RG_POS_LABEL, TB_RG_POS, TB_RG_SETS, TB_RG_ADDSET, TB_RG_EDITSET, TB_RG_DELSET, TB_RG_COPYSET,
    TB_RS_DLG, TB_RS_TYPES_DLG, TB_RS_CHANCE_LABEL, TB_RS_CHANCE, TB_RS_BASE, TB_RS_LABEL, TB_RS_TYPES_LABEL,
    TB_RS_TYPES_MENU, TB_RS_EDIT, TB_RS_IMAGE, TB_RS_NAME,
    TB_IT_DLG, TB_IT_LABEL, TB_IT_LIST, TB_IT_ADD, TB_IT_DELETE, TB_IT_NAME_LABEL, TB_IT_NAME, TB_IT_TABLE,
    TB_TW_LIST, TB_TW_NEWSET, TB_TW_DELSET, TB_TW_NEWITEM, TB_TW_DELITEM, TB_TW_EDITITEM,
    TB_UI_DLG, TB_UI_PAL, TB_UI_CHANCE_LABEL, TB_UI_CHANCE, TB_UI_PCT, TB_UI_ANY, TB_UI_LEVEL, TB_UI_CLASS, TB_UI_ITEM,
    TB_UI_PAL_ANY,
    TB_COUNT
} edTablePart_t;

/* The numbers of WorldEditLayout.txt the dialogs read that are no part (ed_tb_values): what [RandomGroupsDialog]
 * counts from its right and lower edges, its first two columns' widths, the set dialog's chance field and rows, the
 * chooser's list edges and how far a chance field moves it down, a field's height and a list line's. */
typedef enum {
    TBV_RG_LIST_BOTTOM, TBV_RG_LIST_RIGHT, TBV_RG_BUTTONS_Y, TBV_RG_POS_LABEL_X, TBV_RG_POS_MENU_X, TBV_RG_NUM_W,
    TBV_RG_CHANCE_W, TBV_RS_CHANCE_W, TBV_RS_CHANCE_Y, TBV_RS_ROW_H, TBV_UI_PAL_RIGHT, TBV_UI_PAL_BOTTOM,
    TBV_UI_CHANCE_Y, TBV_UI_ANY_Y, TBV_EDIT_H,
    TBV_COUNT
} edTableValue_t;

/* The dialogs' strings: one key of UI\WorldEditStrings.txt each (ed_tb_keys); a position's types in a row. */
typedef enum {
    T_GROUPS, T_ADDGROUP, T_DELGROUP, T_ADDSET, T_EDITSET, T_DELSET, T_COPYSET, T_TYPE_UNIT,
    T_TYPE_BUILDING, T_TYPE_ITEM, T_GROUPNAME, T_UNTITLEDGROUP, T_SET, T_CHANCE, T_POSITIONS, T_EDITTYPES,
    T_RS_TITLE, T_RS_TYPES, T_RS_POSITION, T_RS_POS_SHORT, T_RS_EDIT,
    T_TABLES, T_ADDTABLE, T_DELTABLE, T_TABLENAME, T_UNTITLEDTABLE, T_NEWSET, T_DELITEMSET, T_NEWITEM, T_EDITITEM,
    T_DELITEM, T_NONE, T_CHOOSEUNIT, T_CHOOSEITEM, T_ANY, T_ITEM,
    T_COUNT
} edTableString_t;

/* The dialog over the main one: a set of a random group, the group's position types, or the object chooser. */
typedef enum { TBS_NONE, TBS_SET, TBS_TYPES, TBS_PICK } edTableSub_t;

/* An item table's buttons in [ItemTable]'s order. */
typedef enum { TBL_NEWSET, TBL_DELSET, TBL_NEWITEM, TBL_DELITEM, TBL_EDITITEM, TBL_COUNT } edItemButton_t;

/* An item table's list and buttons ([ItemTable]) over a table of sets: the Item Tables dialog's chosen table and a
 * placed object's own sets in its properties dialog (ed_objprops.c). Each caller has its texts (WESTRING_ITEMTABLE_CM_*,
 * WESTRING_UPROPS_DROPTABLE_*) and keeps what is chosen; the item chooser writes the table it was opened from. */
typedef struct {
    w3iItemTable_t *table;      /* NULL: none, every button grey but none */
    int32_t *row, *item;        /* the chosen set (-1 none) and its chosen item (-1 the set's own line) */
    cstring_t texts[TBL_COUNT]; /* the buttons' */
    cstring_t set;              /* a set's line: this and its number from 1 */
} edItemList_t;

/* What World Editor's data gives the dialogs, read with the strings (Ed_LoadTables). */
typedef struct {
    edRect_t parts[TB_COUNT];
    int32_t values[TBV_COUNT];
    char text[T_COUNT][ED_MAX_STRING];
} edTablesData_t;

/* The dialogs while one is up: its copies of the map's files, what is chosen, the name field of the chosen group or
 * table, and the dialog over it with what that one edits. */
typedef struct {
    bool items;         /* Item Tables; else Random Groups */
    edDialog_t back;    /* the dialog it was opened over, which its OK and Cancel go back to; DLG_NONE for the menu's */
    edCopies_t work;
    int32_t sel;        /* the chosen group or table; -1 none */
    int32_t row;        /* the chosen set of it; -1 none */
    int32_t item;       /* Item Tables: the chosen item of the set; -1 the set's own line */
    int32_t named;      /* the group or table name holds; -1 none */
    char name[ED_MAX_STRING];
    edTableSub_t sub, under; /* under: the dialog the chooser returns to (TBS_SET, or TBS_NONE for an item table) */
    int32_t editing;    /* the set (or an item table's item) the dialog over edits; -1 a new one */
    char chance[ED_TB_NUM]; /* the set dialog's chance field */
    char odds[ED_TB_NUM];   /* the chooser's, for an item table's item */
    uint32_t ids[ED_TB_POSITIONS], kinds[ED_TB_POSITIONS]; /* the set dialog's objects; the types dialog's types */
    uint32_t pos;       /* the chooser: the position it chooses for */
    uint32_t pick;      /* the chooser: the object chosen in its list; 0 none */
    uint32_t kind;      /* the chooser: the type it lists (0 units, 1 buildings, 2 items) */
    bool any;           /* the chooser of items: Any (a random item of alevel and aclass) is chosen, not Item */
    uint32_t alevel, aclass; /* Any's level menu (0 any, else the level + 1) and class menu (0 any, else a class) */
} edTables_t;

extern edTablesData_t edtd;
extern edTables_t edtb;

static inline float Ed_TbV(edTableValue_t v) { return (float)edtd.values[v]; }

/* ed_tables.c */
void Ed_LoadTables(stbIniCache_t const *strings);
bool Ed_CanItemTables(void);
void Ed_CmdRandomGroups(void);
void Ed_CmdItemTables(void);
void Ed_ItemTablesOver(void); /* Item Tables over the dialog that is up, which it goes back to */
void Ed_TablesFrame(void);
struct nk_rect Ed_Tb(edTablePart_t p);
/* A list of n more elements of size bytes each; NULL, logged, when memory runs out (the list stays). */
void *Ed_TbGrow(void *list, uint32_t count, uint32_t more, size_t size);
/* An object's button by its id (the Unit palette's objects), NULL for one no table lists; its name (a random item's
 * in the Unit palette's words, ed_drops.c), the id's four characters for one no table lists, WESTRING_NONE for 0. */
edButton_t *Ed_TbObject(uint32_t id);
cstring_t Ed_TbObjectName(uint32_t id, char *out, size_t size);
/* The name field of the chosen group or table at r; the map's item tables by name in a list at r. */
void Ed_TbNameField(struct nk_rect r, char **name);
void Ed_TbTableNames(struct nk_rect r);
/* A field at r on a text of size bytes that takes what filter lets through (NULL: anything). */
void Ed_TbField(struct nk_rect r, char *text, int size, nk_plugin_filter filter);
/* ed_tables_set.c: the dialogs over the main one; the chooser opens on a type with the object and chance it starts
 * from */
void Ed_TbSetOpen(int32_t row);
void Ed_TbTypesOpen(void);
void Ed_TbPickOpen(uint32_t kind, uint32_t id, uint32_t chance);
void Ed_TbSubFrame(void);
/* ed_tables_items.c: the list and buttons of l at r, the table at r's left and the buttons along its right edge */
void Ed_TbItemList(struct nk_rect r, edItemList_t const *l);
void Ed_PageItemTables(w3iFile_t *w);
void Ed_TbItemPicked(uint32_t id, uint32_t chance);
void Ed_TbFreeSets(w3iItemTable_t *t);

#endif
