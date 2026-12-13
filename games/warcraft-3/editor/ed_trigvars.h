/*
 * ed_trigvars.h - the Trigger Editor's Variables dialog and Variable editor dialog (ed_trigvars.c,
 * docs/editor/trigger-variables.md): lists, creates, edits and deletes global variables in war3map.wtg as undoable
 * CMD_TRIGGERS edits, using [VariablesDialog] and [VariableDialog] of UI\WorldEditLayout.txt, World Editor's strings
 * and [TriggerTypes] of UI\TriggerData.txt.
 */
#ifndef ed_trigvars_h
#define ed_trigvars_h

#include "common/stb_slk.h"

void Ed_TrigVarsStrings(stbIniCache_t const *ini, stbIniCache_t const *art);
void Ed_TrigVarsLayout(stbIniCache_t const *ini);
void Ed_TrigVarsReset(void);
void Ed_TrigVarsDialog(void);
/* The Variables dialog up with variable var of edt.t.vars chosen and scrolled to, its filter emptied so it shows:
 * Ctrl+K's pick of a variable (ed_search.c). */
void Ed_TrigVarsChoose(uint32_t var);

#endif
