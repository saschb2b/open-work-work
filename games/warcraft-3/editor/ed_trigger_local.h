/*
 * ed_trigger_local.h - what the Trigger Editor's two files share (ed_trigger.c, ed_trigger_ui.c): its strings and
 * icons, its state and the edits. Nothing else includes it.
 */
#ifndef ed_trigger_local_h
#define ed_trigger_local_h

#include "ed_local.h"

#define ED_TRIG_ROOT (-1)        // the chosen row: the map itself, whose pane holds the custom script code
#define ED_TRIG_CATEGORY 0x10000 // the chosen row: a category's index plus this; below it a trigger's index

/* What the tree's rows and the window's strings are: World Editor's own, by WorldEditStrings.txt's keys
 * (ed_trigger.c's ed_trig_keys). */
typedef enum {
    TS_EVENTS, TS_CONDITIONS, TS_ACTIONS, TS_NEW_TRIGGER, TS_NEW_CATEGORY, TS_NEW_COMMENT, TS_COMMENT, TS_FUNCTIONS,
    TS_CODE, TS_CODE_COMMENT, TS_CODE_TEXT, TS_ENABLED, TS_INIT_ON, TS_RUN_INIT, TS_TIP_VARS, TS_TIP_CATEGORY,
    TS_TIP_TRIGGER, TS_TIP_COMMENT, TS_CM_DELETE, TS_CM_CATEGORY, TS_CM_TRIGGER, TS_CM_COMMENT, TS_CM_ENABLED,
    TS_CM_INIT_ON, TS_RENAME, TS_TO_TEXT, TS_VARIABLES, TS_VAR_NAME, TS_VAR_TYPE, TS_VAR_VALUE, TS_VAR_ARRAY,
    TS_SUB_LOOP, TS_SUB_IF, TS_SUB_THEN, TS_SUB_ELSE, TS_SUB_ANDOR, TS_NAME_EXISTS, TS_NAME_SPACES, TS_NO_VALUE,
    TS_UNDO_ADD_TRIGGER, TS_UNDO_ADD_CATEGORY, TS_UNDO_DELETE_TRIGGER, TS_UNDO_DELETE_CATEGORY, TS_UNDO_MOVE_TRIGGER,
    TS_UNDO_MOVE_CATEGORY, TS_UNDO_MODIFY_TRIGGER, TS_UNDO_MODIFY_CATEGORY, TS_UNDO_CONVERT_TRIGGER,
    TS_UNDO_ADD_VAR, TS_UNDO_MODIFY_VAR, TS_UNDO_DELETE_VAR, TS_TITLE,
    TS_COUNT
} edTrigString_t;

/* The tree's and the functions' icons, by [WorldEditArt]'s keys of UI\WorldEditData.txt. */
typedef enum {
    TI_CATEGORY, TI_CATEGORY_OPEN, TI_TRIGGER, TI_TRIGGER_OFF, TI_TRIGGER_DISABLED, TI_COMMENT, TI_EVENT,
    TI_CONDITION, TI_ACTION, TI_VARIABLES, TI_NEW_CATEGORY, TI_NEW_TRIGGER, TI_NEW_COMMENT, TI_COUNT
} edTrigIcon_t;

/* The module's state: the open map's triggers as last read from the document, the data they are shown with and the
 * window's choice. ed_trigger.c owns it; ed_trigger_ui.c draws it. */
typedef struct {
    bool have;                /* t holds the document's triggers */
    bool shown, focus;        /* the window is up; it takes the front on its next frame */
    bool stale;               /* an edit changed the triggers since war3map.j was last written from them */
    bool run;                 /* the history's last edit is the run of typing under way */
    int32_t sel;              /* ED_TRIG_ROOT, a trigger's index, or ED_TRIG_CATEGORY plus a category's */
    uint32_t gen;             /* adds one whenever t is read again: the window's text fields load from it */
    uint32_t edits;           /* adds one at every commit, a run of typing's growth too: what the tools' caches
                               * (ed_trigrefs.c, ed_trigcheck.c) were worked out for, with gen */
    w3Triggers_t t;
    stbIniCache_t data, words; /* UI\TriggerData.txt and UI\TriggerStrings.txt */
    char *data_text, *words_text;
    char text[TS_COUNT][ED_MAX_STRING];
    PATHSTR art[TI_COUNT];
    uint32_t icons[TI_COUNT]; /* GL textures; 0 until the window first draws, or where the data has no icon */
    edRect_t vars;            /* [VariablesDialog]'s size */
    int32_t vars_border, vars_bottom;
} edTrigState_t;

extern edTrigState_t edt;

/* edt.t, changed in place, becomes the document's two files as one edit named name; typing makes it part of the run
 * of typing under way when the last edit is one. False, said, when it cannot be written: edt.t is read again. */
bool Ed_TrigCommit(edTrigString_t name, bool typing);
wtgTrigger_t *Ed_TrigSel(void);
wtgCategory_t *Ed_TrigSelCategory(void);
/* The edits; each is one command. */
void Ed_TrigNewCategory(void);
void Ed_TrigNewTrigger(bool comment);
void Ed_TrigDelete(void);
bool Ed_TrigRename(cstring_t name);
void Ed_TrigToggle(uint32_t *flag);
void Ed_TrigMove(int32_t from, int32_t to);
bool Ed_TrigCanConvert(void);
void Ed_TrigConvert(void);
/* A function in words, as UI\TriggerStrings.txt lays it out, into out; a function's icon (its category's). */
void Ed_TrigFuncText(wtgFunc_t const *f, char *out, size_t size);
void Ed_TrigParamText(wtgParam_t const *p, char *out, size_t size);
uint32_t Ed_TrigFuncIcon(wtgFunc_t const *f);
/* A variable type's name as the Variables dialog shows it. */
cstring_t Ed_TrigTypeName(cstring_t type, char *out);
void Ed_TrigAskRename(void);
void Ed_TrigAskVariables(void);
/* A row chosen from outside the tree (References, the Console, the Command Palette): its category opened, the tree
 * scrolled to it on the next frame (ed_trigger_ui.c). */
void Ed_TrigReveal(int32_t sel);
/* Group id scrolled so its row'th row of LAY_LABEL rows stands a third down its h pixels (ed_trigger_ui.c). */
void Ed_TuiScroll(cstring_t id, uint32_t row, float h);

#endif
