/*
 * ed_own.c - the editor's own strings (ed_own.h): UI\OpenWorkWorkEditStrings.txt read as World Editor's strings file
 * is, through the data's search order, so a map's or a locale's archive can replace it.
 */
#include "ed_own.h"
#include <stdio.h>
#include <stdlib.h>

#define ED_OWN_FILE "UI\\OpenWorkWorkEditStrings.txt"
#define ED_OWN_SECTION "OpenWorkWorkEditStrings"

void Ed_OwnTexts(cstring_t const *keys, char (*out)[ED_MAX_STRING], uint32_t count) {
    char *text = Ed_ReadText(ED_OWN_FILE);
    stbIniCache_t ini = { 0 };
    bool const ok = text && Stb_IniCacheLoadBuffer(&ini, text);
    if (text && !ok) fprintf(stderr, "editor: " ED_OWN_FILE " does not parse\n");
    FOR_LOOP(i, count) {
        cstring_t const value = ok ? Stb_IniCacheFind(&ini, ED_OWN_SECTION, keys[i]) : NULL;
        if (!value) fprintf(stderr, "editor: " ED_OWN_FILE " has no %s\n", keys[i]);
        snprintf(out[i], ED_MAX_STRING, "%s", value ? value : keys[i]);
    }
    Stb_IniCacheFree(&ini);
    free(text);
}
