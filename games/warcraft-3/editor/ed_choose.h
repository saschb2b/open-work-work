/*
 * ed_choose.h - a script chooses a palette's object by its id (ed_choose.c, docs/editor/choose-by-id.md): the console
 * command ed_choose, which ed_control.c adds beside the other scripted-control commands.
 */
#ifndef ed_choose_h
#define ed_choose_h

#include "ed_local.h"

#define ED_ID_LEN 4 // characters; an object id as the tables and ed_state write it (hfoo, H00B, LTlt)

/* ed_choose id [owner]: the Unit or Doodad palette's object of that id chosen as clicks choose it. */
void Ed_Choose_f(void);

#endif
