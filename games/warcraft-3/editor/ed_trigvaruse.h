/*
 * ed_trigvaruse.h - the Variables dialog's uses (ed_trigvaruse.c, docs/editor/trigger-variables.md): a filter over the
 * names, how often each variable is used, Find References for the chosen one, and World Editor's question before a
 * variable still in use is deleted, which lists the uses and disables the functions holding them, as World Editor does.
 */
#ifndef ed_trigvaruse_h
#define ed_trigvaruse_h

#include "ed_local.h"

/* Delete on variable var: true when it is in use and the question is up in place of the delete. */
bool Ed_TvUseAsk(uint32_t var);
bool Ed_TvUseAsking(void);
/* The question: 1 for Yes (the uses' functions disabled and listed in the Console; the caller deletes, so the delete's
 * one edit holds both), 0 for No, -1 while it is asked. */
int Ed_TvUseDraw(void);
void Ed_TvUseReset(void);
/* The filter field and Find References in the dialog's toolbar row, at x, y, w by h (Ed_Put's space); sel is the
 * chosen variable or -1. Find References closes the dialog. */
void Ed_TvUseBar(float x, float y, float w, float h, int32_t sel);
/* A rename that rewrote uses uses of was to now, on the status bar and in the Console. */
void Ed_TvUseRenamed(cstring_t was, cstring_t now, uint32_t uses);
/* Whether variable var's name holds the filter. */
bool Ed_TvUseShown(uint32_t var);
/* The Uses column's head, and variable var's count in it. */
cstring_t Ed_TvUseHead(void);
void Ed_TvUseCount(uint32_t var, char *out, size_t size);

#endif
