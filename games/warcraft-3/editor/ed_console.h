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
uint32_t Ed_ConsoleCount(void);
void Ed_ConsolePanelDraw(edpPanel_t *panel, struct nk_context *nk, struct nk_rect bounds);

#endif
