/*
 * ed_ownstr.c - the editor's own strings (ed_ownstr.h): UI\OpenWorkWorkEditStrings.txt read as World Editor's strings
 * are, so a map's or a locale's archive can override it.
 */
#include "ed_ownstr.h"

static cstring_t const ed_own_file = "UI\\OpenWorkWorkEditStrings.txt";
static cstring_t const ed_own_section = "OpenWorkWorkEditStrings";

void Ed_OwnStrings(cstring_t const *keys, uint32_t count, char (*out)[ED_MAX_STRING]) {
    char *own = Ed_ReadText(ed_own_file);
    stbIniCache_t ini = { 0 };
    bool const ok = own && Stb_IniCacheLoadBuffer(&ini, own);
    FOR_LOOP(i, count) {
        cstring_t const text = ok ? Stb_IniCacheFind(&ini, ed_own_section, keys[i]) : NULL;
        if (!text) fprintf(stderr, "editor: %s has no %s\n", ed_own_file, keys[i]);
        snprintf(out[i], ED_MAX_STRING, "%s", text ? text : keys[i]);
    }
    Stb_IniCacheFree(&ini), free(own);
}
