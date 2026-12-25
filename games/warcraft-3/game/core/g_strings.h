#ifndef G_STRINGS_H
#define G_STRINGS_H

#include "common/shared.h"

/* Clear transient WTS string-index and entity-name configstring lookup caches (level load/shutdown). */
void G_ResetStringCaches(void);

/* Takes a text that no label will show again out of the pool of names (G_NameConfigstring). */
void G_ForgetName(cstring_t name);

#endif
