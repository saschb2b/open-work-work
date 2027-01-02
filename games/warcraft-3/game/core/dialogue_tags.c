/* Reforged's faces read cues inside the dialogue's text; the text shown has none (docs/games/warcraft-3/reforged-art.md). */
#include "dialogue_tags.h"

/* The end of a cue that starts at `p`, or NULL: "[name type=...]", and once one was met also "[/name]". */
static cstring_t FaceCue_End(cstring_t p, bool inside) {
    cstring_t const end = *p == '[' ? strchr(p, ']') : NULL, type = end ? strstr(p, " type=") : NULL;
    return end && ((type && type < end) || (inside && p[1] == '/')) ? end + 1 : NULL;
}

void G_StripFaceCues(cstring_t text, string_t out, uint32_t out_size) {
    uint32_t used = 0;
    bool inside = false;
    for (cstring_t p = text ? text : ""; *p && used + 1 < out_size;) {
        cstring_t const end = FaceCue_End(p, inside);
        if (end) p = end, inside = true;
        else out[used++] = *p++;
    }
    if (out_size) out[used] = '\0';
}
