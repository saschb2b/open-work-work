/*
 * ed_scripterr.h - where a line of war3map.j comes from, for the script check's errors (ed_scripterr.c,
 * docs/editor/trigger-check.md): World Editor's script names each trigger's part ("// Trigger: Spawn") and the map's
 * custom script code under its header, so a line inside one maps back to the trigger, or to the code's own line.
 */
#ifndef ed_scripterr_h
#define ed_scripterr_h

#include "editor/edp.h"

#define ED_PLACE_NONE (-2) // edScriptPlace_t.trig: the line is no trigger's and not the custom script code's

/* A line's source: trig is a trigger's index in the Trigger Editor's triggers, ED_TRIG_ROOT (-1) for the custom
 * script code, ED_PLACE_NONE for neither; line is the line in the custom-text trigger's or the code's own text (0 for
 * a GUI trigger, whose lines are the generator's). */
typedef struct {
    int32_t trig;
    uint32_t line;
} edScriptPlace_t;

/* The sources of lines[0..n) of the script text in one pass over it, into out. Loads the triggers when the Trigger
 * Editor has not; a trigger's name the triggers lack is ED_PLACE_NONE. */
void Ed_ScriptPlaces(uint8_t const *text, uint32_t len, uint32_t const *lines, uint32_t n, edScriptPlace_t *out);
/* "Trigger Spawn, line 4", "Custom Script Code, line 12" or "" for at, into out. */
void Ed_ScriptPlaceText(edScriptPlace_t const *at, char *out, size_t size);
/* Validate Map Triggers' answer when the check passes: an OK toast and Console row, or, when changed triggers do not
 * reach the script, the warning and a Console row for each function that keeps them out. */
void Ed_ScriptPassed(void);

#endif
