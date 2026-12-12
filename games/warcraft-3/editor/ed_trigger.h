/*
 * ed_trigger.h - the Trigger Editor (ed_trigger.c, ed_trigger_ui.c, docs/editor/triggers.md): the map's triggers
 * (war3map.wtg and war3map.wct, w3_triggers.h) as a tree of categories and triggers, each edit as one command.
 * ed_script.h includes it; ed_script.c hands it the strings and the layout and opens it for Module > Trigger Editor
 * when the map's triggers read, ed_doc.c an edit's Undo and Redo, ed_ui.c the window and its dialogs, ed_mapscript.c
 * asks whether the triggers changed, for war3map.j.
 */
#ifndef ed_trigger_h
#define ed_trigger_h

#include <SDL2/SDL.h>
#include "games/warcraft-3/common/w3_triggers.h"

/* CMD_TRIGGERS: one edit as both files' bytes before ([0]) and after ([1]) and the row chosen then. name is the
 * edit's undo name (an edTrigString_t). The command owns the bytes. */
typedef struct edTrigCmd {
    uint32_t name;
    w3Bytes_t wtg[2], wct[2];
    int32_t sel[2];
} edTrigCmd_t;

/* The undo name of an edit, as World Editor's Edit menu shows it. */
cstring_t Ed_TrigCmdName(edTrigCmd_t const *cmd);
void Ed_TrigStrings(stbIniCache_t const *ini);
void Ed_TrigLayout(stbIniCache_t const *ini);
void Ed_TrigReset(void);
/* The window for the open map; false, with the reason logged, when its triggers do not read (it has none, or a
 * function the data does not list): Module > Trigger Editor then shows war3map.j as text (ed_script.c). */
bool Ed_TrigOpen(void);
void Ed_TrigClose(void);
bool Ed_TrigShown(void);
/* The triggers changed since the script was written from them: a save writes war3map.j again (ed_mapscript.c). */
bool Ed_TrigStale(void);
void Ed_TrigWritten(void);
/* The run of typing under way ends: the next change is another edit (a save, as the script window's). */
void Ed_TrigEndRun(void);
void Ed_TrigApply(edTrigCmd_t const *cmd, bool forward);
void Ed_TrigFree(edTrigCmd_t *cmd);
/* ed_state's keys while the window is up. */
void Ed_TrigState(char *out, size_t size);
bool Ed_TrigTyping(void);
void Ed_TrigFrame(void);
void Ed_TrigDialog(void);
bool Ed_TrigShortcut(SDL_Event const *e);
/* Programmatic trigger access for ed_ai_obj.c (keeps ed_trigger_local.h private). */
bool Ed_TrigEnsure(void);
void Ed_TrigDump(void (*emit)(cstring_t line));
int32_t Ed_TrigAddNamed(cstring_t name, uint32_t cat_idx, bool custom);
bool Ed_TrigSetCustomCode(uint32_t trig_idx, cstring_t code);
/* A trigger's flags ed_trig_set changes (ed_ai_trig.c): the Trigger Editor's Enabled and Initially On. */
typedef enum { ED_TRIG_ENABLED, ED_TRIG_INITIALLY } edTrigFlag_t;
/* Turn a flag on or off as one undoable CMD_TRIGGERS edit, none when it already is; false for no such trigger, a
 * comment, or Initially On of a custom-text trigger, which World Editor does not offer either. */
bool Ed_TrigSetFlag(uint32_t trig_idx, edTrigFlag_t flag, bool on);
/* Delete a trigger as the Trigger Editor's Delete does; false for no such trigger. */
bool Ed_TrigDeleteAt(uint32_t trig_idx);
/* Replace the map's custom script code, the functions war3map.j holds before every trigger's, as one undoable
 * CMD_TRIGGERS edit; false when the map's war3map.wct is version 0, which has none. */
bool Ed_TrigSetHeader(cstring_t code);
/* Make a global variable, or change the map's one of that name, as the Variable editor's OK does (ed_trigvars.c): type
 * a [TriggerTypes] key a global may have, size 0 for no array, value "" for none. False with the reason in why. */
bool Ed_TrigSetVar(cstring_t name, cstring_t type, uint32_t size, cstring_t value, char *why, size_t whysz);

#endif
