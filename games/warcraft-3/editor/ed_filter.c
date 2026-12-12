/*
 * ed_filter.c - instant search/filter for the Doodad and Unit palettes (docs/editor/ergonomics.md). Uses the editor
 * platform's Edp_SearchBox with placeholder OWWSTRING_PALETTE_FILTER from UI\OpenWorkWorkEditStrings.txt. While a
 * query is entered, the palette searches across all categories / races & items by display name or 4-char raw ID, and
 * Ed_FilterTyping() suppresses single-letter viewport shortcuts while the box holds focus.
 */
#include "ed_filter.h"
#include "ed_unit.h"
#include "editor/edp_inspect.h"
#include <ctype.h>
#include <string.h>

#define ED_FILTER_MAX 64 // bytes; search query buffer for one palette

static struct {
    char query[ED_FILTER_COUNT][ED_FILTER_MAX];
    char hint[ED_MAX_STRING];
    bool hint_read;
    bool typing;
} edf;

static void Ed_FilterLoadHint(void) {
    char *own = Ed_ReadText("UI\\OpenWorkWorkEditStrings.txt");
    stbIniCache_t ini = { 0 };
    bool const ok = own && Stb_IniCacheLoadBuffer(&ini, own);
    cstring_t const key = "OWWSTRING_PALETTE_FILTER";
    cstring_t const text = ok ? Stb_IniCacheFind(&ini, "OpenWorkWorkEditStrings", key) : NULL;
    if (!text) fprintf(stderr, "editor: UI\\OpenWorkWorkEditStrings.txt has no %s\n", key);
    snprintf(edf.hint, sizeof(edf.hint), "%s", text ? text : key);
    Stb_IniCacheFree(&ini), free(own), edf.hint_read = true;
}

/* Case-insensitive substring search without depending on POSIX strcasestr. */
static bool Ed_FilterContains(cstring_t hay, cstring_t needle) {
    if (!needle || !*needle) return true;
    if (!hay || !*hay) return false;
    size_t const nlen = strlen(needle);
    for (cstring_t p = hay; *p; p++) {
        size_t i = 0;
        while (i < nlen && p[i] && tolower((unsigned char)p[i]) == tolower((unsigned char)needle[i])) i++;
        if (i == nlen) return true;
    }
    return false;
}

void Ed_FilterReset(void) {
    FOR_LOOP(i, ED_FILTER_COUNT) edf.query[i][0] = '\0';
    edf.typing = false;
}

void Ed_FilterBeginFrame(void) { edf.typing = false; }

void Ed_FilterClear(edFilterKind_t kind) {
    if (kind < ED_FILTER_COUNT) edf.query[kind][0] = '\0';
}

bool Ed_FilterTyping(void) { return edf.typing; }

bool Ed_FilterActive(edFilterKind_t kind) {
    return kind < ED_FILTER_COUNT && edf.query[kind][0] != '\0';
}

void Ed_FilterBox(edFilterKind_t kind) {
    if (kind >= ED_FILTER_COUNT) return;
    if (!edf.hint_read) Ed_FilterLoadHint();
    struct nk_window const *win = ed.nk->current;
    nk_hash const seq = win ? win->edit.seq : 0;
    Edp_SearchBox(ed.nk, edf.query[kind], sizeof(edf.query[kind]), edf.hint);
    if (win && win->edit.active && win->edit.name == seq) edf.typing = true;
}

bool Ed_FilterMatch(edFilterKind_t kind, cstring_t name, uint32_t id) {
    if (kind >= ED_FILTER_COUNT || !edf.query[kind][0]) return true;
    char raw[5];
    memcpy(raw, &id, 4), raw[4] = '\0';
    return Ed_FilterContains(name, edf.query[kind]) || Ed_FilterContains(raw, edf.query[kind]);
}
