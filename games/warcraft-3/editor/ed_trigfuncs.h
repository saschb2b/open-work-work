/*
 * ed_trigfuncs.h - GUI Event, Condition, and Action authoring in the Trigger Editor (ed_trigfuncs.c,
 * docs/editor/trigger-functions.md): toolbar buttons, selectable function rows with context menu (Add, Enable
 * Function, Delete), and a data-driven function & parameter dialog backed by UI\TriggerData.txt and
 * UI\TriggerStrings.txt. Every edit commits through Ed_TrigCommit (CMD_TRIGGERS).
 */
#ifndef ed_trigfuncs_h
#define ed_trigfuncs_h

#include "common/stb_slk.h"
#include "ed_nuklear.h"
#include "ed_trigsearch.h"
#include "games/warcraft-3/common/w3_triggers.h"

void Ed_TrigFuncsStrings(stbIniCache_t const *ini, stbIniCache_t const *art);
void Ed_TrigFuncsReset(void);
bool Ed_TrigFuncsOpen(void);
void Ed_TrigFuncsToolbar(bool can_edit);
void Ed_TrigFuncsRow(wtgTrigger_t *g, uint32_t idx, uint32_t depth, uint32_t icon, cstring_t text);
void Ed_TrigFuncsMenu(wtgTrigger_t *g, struct nk_rect bounds);
void Ed_TrigFuncsDialog(void);
/* Borrow the localized rows until the next picker opens. The list and block pickers are mutually exclusive. */
edTrigPickRow_t const *Ed_TrigCatalog(wtgKind_t kind, uint32_t *count);
/* Top-level function func (-1: none) of the chosen trigger chosen in the function list and scrolled to on the next
 * frame (ed_trigrefs.c's Ed_TrigGoto). */
void Ed_TrigFuncsPick(int32_t func);
/* The function Ed_TrigFuncsPick chose, once, for the list to scroll to; -1 when none waits. */
int32_t Ed_TrigFuncsReveal(void);

#endif
