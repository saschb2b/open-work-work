/*
 * ed_mapscript.h - the map script the editor writes from the map's own files (ed_mapscript.c,
 * docs/editor/map-script.md), as World Editor 1.29.2 does on every save: the whole script for a map without one, and
 * the generated parts of a script that is there. ed_doc.c calls it at a save, ed_props.c on a dialog's OK,
 * ed_newmap.c for the triggers a new map starts with.
 */
#ifndef ed_mapscript_h
#define ed_mapscript_h

#include "games/warcraft-3/common/w3_jassgen.h"
#include "games/warcraft-3/common/w3_sounds.h"

/* A file as the game finds it for the map: the map's own (an imported sound) before the data's. Its bytes and their
 * count, below 0 without it; Ed_MapRelease gives them back. One file at a time. */
int Ed_MapRead(cstring_t name, void **buf);
void Ed_MapRelease(void *buf);
/* A new sound of a file as World Editor's Sound Editor makes it (w3_sounds.h), its label looked up in the data's
 * UI\SoundInfo tables. */
bool Ed_MapNewSound(w3sFile_t const *w3s, cstring_t path, bool music, w3sSound_t *out);

/* A script's generated parts rewritten from the open map's files, with w3i as its properties (a dialog's copy, or
 * the document's): the new text in out, the caller's to free. Nothing is rewritten, logged, without the data's
 * tables. */
w3JassResult_t Ed_MapScriptParts(w3iFile_t const *w3i, uint8_t const *script, uint32_t size, w3Text_t *out);
/* What a rewrite did, on the status bar (WESTRING_CUSTOMSCRIPT with the parts' names) and in the log: once per map
 * for parts rewritten, once for a script in another form. */
void Ed_MapScriptTell(w3JassResult_t r);
/* A map closed: the next one opened is told again, also at the same path. */
void Ed_MapScriptReset(void);
/* At a save: a map without a script gets the whole one when the editor reads its triggers (said in the log when it
 * does not), a map with one gets its parts rewritten. True when war3map.j changed. */
bool Ed_MapScriptSave(void);
/* The triggers World Editor gives a new map, their names from its strings; false, logged, without its data. */
bool Ed_MapScriptTriggers(bool tft, w3Triggers_t *out);

#endif
