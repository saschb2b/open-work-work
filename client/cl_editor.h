/*
 * cl_editor.h - the editor host (client/cl_editor.c, docs/editor.md): finding the editor module, running it in the
 * launcher's window, and starting the game for its test-play. Engine code: it names no game rule.
 */
#ifndef cl_editor_h
#define cl_editor_h

#include "client/editor.h"

/* The module (libeditor) is beside the engine's libraries and has its entry point: the launcher's Editor button
 * (cl_editor_lib.c, like CL_Editor). */
bool CL_EditorPresent(void);
/* -editor [map]: true when the start asks for the editor; *map is the map after it, or NULL. */
bool CL_EditorArgs(int argc, cstring_t const *argv, cstring_t *map);
/* Load the module and run it in this window until it closes; the process's exit status. */
int CL_Editor(cstring_t map);
/* The loop CL_Editor runs, for a module entry point already at hand (tests link the editor in). */
int CL_EditorRun(getEditorAPI_t get, cstring_t map);
/* Arguments as one Windows command line, quoted the way the C runtime splits them again; false when it does not fit. */
bool CL_EditorCommandLine(cstring_t const *argv, uint32_t count, string_t out, size_t size);

#endif
