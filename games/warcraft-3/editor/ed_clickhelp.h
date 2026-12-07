/*
 * ed_clickhelp.h - World Editor's click helpers (ed_clickhelp.c, docs/editor/click-helpers.md): the model it stands
 * on a placement whose own model is too small, too thin or too high to click, and the View menu's switch for them.
 */
#ifndef ed_clickhelp_h
#define ed_clickhelp_h

#include "ed_local.h"

void Ed_LoadClickHelp(stbIniCache_t const *data);
void Ed_ClickHelpClose(void);
bool Ed_ClickHelper(renderEntity_t const *of, renderEntity_t *out);
void Ed_ClickHelpMenu(void);

#endif
