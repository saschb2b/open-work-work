/*
 * ed_trigrefs.h - Find References in the triggers (ed_trigrefs.c, docs/editor/trigger-references.md): every use of a
 * name in the open map's triggers, as UE5's Find References does for a Blueprint. A name is a global variable (with or
 * without udg_), a generated global (gg_rct_, gg_cam_, gg_trg_, gg_unit_, gg_snd_), an object id ('hfoo' or hfoo), a
 * preset or a GUI function. The walk reads every parameter, nested calls and array indices included, and each word of
 * the custom-text triggers and the custom script code. The References tab of the bottom dock lists the uses; a row
 * opens the Trigger Editor at the trigger and the function. The Variables dialog counts uses with it, rename rewrites
 * them and Delete lists them (ed_trigvars.c).
 */
#ifndef ed_trigrefs_h
#define ed_trigrefs_h

#include "editor/edp.h"
#include "games/warcraft-3/common/w3_triggers.h"

#define ED_REFS_ROW 200 // bytes; a use as its row shows it: the place and the function in words, cut

/* One use of a name: the trigger (ED_TRIG_ROOT for the custom script code), the top-level function it is in (-1 for a
 * text), the text's line (0 for a function) and how many times the name is used there. */
typedef struct {
    int32_t trig, func;
    uint32_t line, hits;
    char row[ED_REFS_ROW];
} edTrigRef_t;

/* The uses of name in the open map's triggers, each place once, the first max of them into out (NULL: only count);
 * the number of places. Loads the triggers when the Trigger Editor has not. */
uint32_t Ed_TrigRefsCollect(cstring_t name, edTrigRef_t *out, uint32_t max);
/* How often the map's triggers use variable i of edt.t.vars, worked out for all of them once per change. */
uint32_t Ed_TrigVarUses(uint32_t var);
/* Every use of variable from becomes to in edt.t, in the GUI functions and as udg_<name> in the texts, without a
 * commit (the caller's edit holds it); how many uses changed. */
uint32_t Ed_TrigRefsRename(cstring_t from, cstring_t to);
/* Every enabled GUI statement that uses variable var disabled in edt.t, as World Editor's delete of a variable still
 * in use does, without a commit (the delete's holds it); how many. Custom text keeps its udg_<var>. */
uint32_t Ed_TrigRefsDisable(cstring_t var);
/* The References tab, filled with name's uses and brought to the front: the entry point for menus, the Variables
 * dialog and the Command Palette. */
void Ed_TrigRefsFind(cstring_t name);
/* The trigger sel (or ED_TRIG_ROOT) chosen in the Trigger Editor, opened for it, and its top-level function func
 * (-1: none) chosen and scrolled to. False when the map's triggers do not open in the Trigger Editor. */
bool Ed_TrigGoto(int32_t sel, int32_t func);
/* The References tab, registered in the bottom dock beside the Console (ed_workspace.c). */
void Ed_TrigRefsRegister(edpDock_t *dock);
void Ed_TrigRefsReset(void);
/* The caret is in the References tab's field: plain keys are the field's (ed_script.c's Ed_ScriptTyping). */
bool Ed_TrigRefsTyping(void);
/* The Trigger Editor tree menu's Find References item for trigger g (its gg_trg_ global); true when chosen. */
bool Ed_TrigRefsMenuItem(wtgTrigger_t const *g);
/* "Action 3": top-level function func's kind and its number among g's functions of that kind, as the Trigger Editor
 * lists them. */
void Ed_TrigFuncPlace(wtgTrigger_t const *g, uint32_t func, char *out, size_t size);

#endif
