/*
 * ed_console.h - Bottom Drawer diagnostics console for the WC3 editor (ed_console.c).
 * Captures editor warnings, errors and lifecycle notices alongside quick JASS validation and map summary stats.
 */
#ifndef ed_console_h
#define ed_console_h

#include "editor/edp.h"

#define ED_CONSOLE_MAX 128  // ring-buffer log entries retained in the console drawer
#define ED_CONSOLE_LINE 220 // bytes; one formatted console message

void Ed_ConsoleInit(void);
void Ed_ConsoleClear(void);
void Ed_ConsoleLog(edpToastKind_t kind, cstring_t msg);
/* A row's link: a click on the row calls jump(a, b) (ed_trigrefs.c's Ed_TrigGoto opens a trigger at a function). */
typedef bool (*edConsoleJump_t)(int32_t a, int32_t b);
void Ed_ConsoleLogAt(edpToastKind_t kind, cstring_t msg, edConsoleJump_t jump, int32_t a, int32_t b);
uint32_t Ed_ConsoleCount(void);
/* Row i's text, oldest first (what a test or the AI bridge reads of rows the drawer has scrolled away); NULL past the
 * last. */
cstring_t Ed_ConsoleText(uint32_t i);
void Ed_ConsolePanelDraw(edpPanel_t *panel, struct nk_context *nk, struct nk_rect bounds);

#endif
