/*
 * ed_melee.h - whether the open map is a melee map (ed_melee.c, docs/editor/melee.md): war3map.w3i's melee flag
 * follows World Editor's rule (games/warcraft-3/common/w3_melee.c) with every edit, as part of that edit. ed_we.c
 * hands it the strings, ed_doc.c an edit and its Undo and Redo, ed_script.c a run of typing, ed_ui.c draws its word on
 * the status bar.
 */
#ifndef ed_melee_h
#define ed_melee_h

#include "common/stb_slk.h"

/* World Editor's texts Ed_MeleeText gives: the status bar's word, Yes, No, the warning, then each reason's
 * (MELEE_REASONS + a W3_NM_* of w3_melee.h). */
typedef enum { MELEE_STAT, MELEE_YES, MELEE_NO, MELEE_WARNING, MELEE_REASONS } edMeleeText_t;

/* World Editor's strings for the status bar and the warning, and UI\TriggerData.txt's default triggers. */
void Ed_LoadMelee(stbIniCache_t const *ini);
cstring_t Ed_MeleeText(uint32_t which);
/* The reasons (1 << W3_NM_*) the open map is no melee map for by World Editor's rule, judged again once the map is
 * at another revision (ed_changes.c); 0 for a melee map or no map. */
uint32_t Ed_MeleeWhy(void);
/* After an edit, and after each change of a run of typing in war3map.j: the flag is set to what the rule says of the
 * document, and the last edit of the history remembers that it changed it (edCmd_t's melee). A map nothing was done
 * to keeps the flag it came with. A map that stops being a melee map says so on the status bar with World Editor's
 * warning. */
void Ed_MeleeSync(void);
/* An edit that changed the flag is undone or redone: the flag changes back. */
void Ed_MeleeToggle(void);
/* The status bar's "Melee Map: Yes" (WESTRING_STAT_MELEE, WESTRING_YES, WESTRING_NO) into out; empty when the map
 * keeps its war3map.w3i as read. */
void Ed_MeleeStatus(char *out, size_t size);

#endif
