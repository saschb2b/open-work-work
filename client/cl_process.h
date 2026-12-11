/*
 * cl_process.h - this program started again as a process of its own (cl_process.c): the launcher's Play and Editor
 * (docs/first-run-setup.md) and the editor's test-play (docs/editor.md). Engine code: it names no game rule.
 */
#ifndef cl_process_h
#define cl_process_h

#include "common/shared.h"

#define CL_MAX_ARGS 32 // arguments a start passes after the program's own path; the launcher uses four, test-play five

/* This program again with args, not waited for; false (logged) when it cannot start: no path to itself, too many
 * arguments, or a platform that starts no second process (phones, tablets, the browser). */
bool CL_StartSelf(cstring_t const *args, uint32_t count);
/* Collect the started processes that ended, so none is left as a zombie; nothing where the system does it. */
void CL_ReapProcesses(void);
/* Number of currently running child processes started by CL_StartSelf (editor=true for -editor, false for the game). */
uint32_t CL_ProcessRunning(bool editor);
/* Consume the latest non-zero child exit reported by CL_ReapProcesses; false when none failed since the last call. */
bool CL_ProcessTakeFailure(bool *editor, int *code);

#endif
