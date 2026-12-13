/*
 * ed_trigcheck.h - the triggers war3map.j cannot be written from (ed_trigcheck.c, docs/editor/trigger-check.md). The
 * script generator has World Editor's form for most GUI functions, not for all (w3_jassgen_nest.c's W3_JassGuiFits); a
 * map whose changed triggers do not all fit keeps its old script. The check names each function that does not fit:
 * a mark on its trigger in the tree, Console rows that open it, and a question before Save and Test Map.
 */
#ifndef ed_trigcheck_h
#define ed_trigcheck_h

#include "editor/edp.h"

/* Why trigger trig is not written to war3map.j ("Action 3: DisplayTextToForce has an unset parameter"), NULL when it
 * is or when it is not a GUI trigger written at all (disabled, a comment, custom text). */
cstring_t Ed_TrigCheckBadge(int32_t trig);
/* The tree row's mark for a trigger the check names, its reason as the mark's tooltip (ed_trigger_ui.c). */
void Ed_TrigCheckMark(cstring_t badge);
/* Each problem as a Console warning that opens its function; how many there are. */
uint32_t Ed_TrigCheckLog(void);
/* Before a save or test-play (ed_script.c's Ed_ScriptReady): false, with the question up, when changed triggers do
 * not reach the script and the editor has not asked at this point of the history; asked once, the next try goes on,
 * so Yes, a second Ctrl+S or the agent's second ed_save saves. */
bool Ed_TrigCheckReady(bool test);
/* Ed_SaveAs's map path, before it writes (ed_doc.c): Yes to the question saves there, not at the document's path. */
void Ed_TrigCheckSaveAs(cstring_t path);
bool Ed_TrigCheckAsking(void);
void Ed_TrigCheckDialog(void);
void Ed_TrigCheckReset(void);

#endif
