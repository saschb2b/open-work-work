/*
 * ed_object_pickcat.c - the icon picker's categories (ed_object_pickcat.h, docs/editor/asset-picker.md). World Editor
 * 1.29.2's [IconDialog] names its categories in its code; here each is an Object Editor tab whose metadata has a field
 * of type icon, and its icons are the values the tab's standard objects give those fields in the profile files, as
 * the tables hold them. An index of those values, each a path without its end in lower case with a bit per tab,
 * answers which categories hold a game file. Design: docs/editor/asset-picker.md names the game-design references.
 */
#include "ed_object_pickcat.h"
#include "editor/edp.h"
#include "ed_escape.h"
#include <stdlib.h>

#define ED_PC_GROW 1024u // keys the index starts with and grows by: 1.29.2's profiles name about two thousand icons
#define ED_PC_KEY 260    // bytes; a key, a path of the archives (MAX_PATHLEN-sized) without its end

/* An icon the profile files name: its path in lower case without its end, and a bit for each tab whose objects name
 * it. The index owns the key. */
typedef struct {
    char *key;
    uint32_t tabs;
} edPickCatKey_t;

/* The categories, built at their first use after a load: names of Any and Other, the tab of each other category, the
 * index sorted by key, and the category shown. */
static struct {
    char any[ED_MAX_STRING], other[ED_MAX_STRING];
    bool built;
    uint32_t count, cur;
    w3ObjKind_t tab[ED_PICK_CATS];
    ARRAY(edPickCatKey_t, keys);
    uint32_t cap;
} edpc;

/* A path as the index keys it: lower case, backslashes, no spaces before it, its end cut. */
static void Ed_PickCatKey(cstring_t path, char *out, size_t size) {
    while (*path == ' ' || *path == '"') path++;
    snprintf(out, size, "%s", path);
    for (char *c = out; *c; c++) *c = *c == '/' ? '\\' : (char)tolower((unsigned char)*c);
    char *dot = strrchr(out, '.'), *quote = strchr(out, '"');
    if (quote) *quote = '\0';
    if (dot && !strchr(dot, '\\')) *dot = '\0';
}

static void Ed_PickCatAdd(cstring_t path, w3ObjKind_t k) {
    char key[ED_PC_KEY];
    Ed_PickCatKey(path, key, sizeof(key));
    if (!*key) return;
    if (ARRAY_COUNT(edpc.keys) == edpc.cap) {
        edPickCatKey_t *grown = realloc(edpc.keys, (edpc.cap + ED_PC_GROW) * sizeof(*grown));
        if (!grown) return (void)fprintf(stderr, "editor: out of memory for the icon picker's categories; %s is left out\n", path);
        edpc.keys = grown, edpc.cap += ED_PC_GROW;
    }
    char *copy = strdup(key);
    if (!copy) return (void)fprintf(stderr, "editor: out of memory for the icon picker's categories; %s is left out\n", path);
    edpc.keys[ARRAY_COUNT(edpc.keys)++] = (edPickCatKey_t){ copy, 1u << k };
}

/* Stb_IniCacheVisit's callback over a tab's profile files: a key that is one of the tab's icon fields, in the section
 * of a standard object of the tab, gives its values, a comma list for a field with a value per level. The value is
 * the one the tables answer with (W3_ObjBase's), not the line visited: a section two files hold is one object. */
static void Ed_PickCatVisit(cstring_t section, cstring_t key, cstring_t line, void *user) {
    w3ObjKind_t const k = (w3ObjKind_t)(uintptr_t)user;
    w3ObjData_t const *d = &edoe.data[k];
    uint32_t id = 0;
    bool icon = false;
    (void)line;
    FOR_EACH_ARRAY(w3ObjField_t, f, d->fields) icon |= f->type && !strcmp(f->type, "icon") && f->field && !strcasecmp(f->field, key);
    if (!icon || !section || strlen(section) != 4 || (memcpy(&id, section, 4), !W3_ObjStandard(d, id))) return;
    for (cstring_t p = Stb_IniCacheFind(&d->profile, section, key); p && *p; p = strchr(p, ',') ? strchr(p, ',') + 1 : NULL) {
        char one[ED_PC_KEY];
        if (sscanf(p, "%259[^,]", one) == 1) Ed_PickCatAdd(one, k);
    }
}

static int Ed_PickCatOrder(void const *a, void const *b) { return strcmp(((edPickCatKey_t const *)a)->key, ((edPickCatKey_t const *)b)->key); }

/* A tab with an icon field becomes a category and its objects' icons join the index; an icon field outside the
 * profile files (none in 1.29.2) is logged and left out. Then the index is sorted and each key kept once. */
static void Ed_PickCatBuild(void) {
    edpc.built = true, edpc.count = 1;
    FOR_LOOP(k, W3O_KINDS) {
        w3ObjData_t const *d = &edoe.data[k];
        bool icon = false;
        FOR_EACH_ARRAY(w3ObjField_t, f, d->fields) {
            if (!f->type || strcmp(f->type, "icon")) continue;
            if (f->table < d->num_tables && !d->tables[f->table].schema) icon = true;
            else fprintf(stderr, "editor: %s's icon field %.4s is not in the profile files; the icon picker's categories leave it out\n", w3_obj_kinds[k].meta, (char const *)&f->id);
        }
        if (!icon) continue;
        edpc.tab[edpc.count++] = (w3ObjKind_t)k;
        Stb_IniCacheVisit(&d->profile, Ed_PickCatVisit, (void *)(uintptr_t)k);
    }
    edpc.count++; /* Other */
    if (edpc.count == 2) fprintf(stderr, "editor: no Object Editor tab has a field of type icon; the icon picker has no categories\n");
    if (edpc.keys) qsort(edpc.keys, ARRAY_COUNT(edpc.keys), sizeof(*edpc.keys), Ed_PickCatOrder);
    uint32_t n = 0;
    FOR_LOOP(i, ARRAY_COUNT(edpc.keys)) {
        if (n && !strcmp(edpc.keys[n - 1].key, edpc.keys[i].key)) edpc.keys[n - 1].tabs |= edpc.keys[i].tabs, free(edpc.keys[i].key);
        else edpc.keys[n++] = edpc.keys[i];
    }
    ARRAY_COUNT(edpc.keys) = n;
}

void Ed_PickCatFree(void) {
    FOR_LOOP(i, ARRAY_COUNT(edpc.keys)) free(edpc.keys[i].key);
    free(edpc.keys), edpc.keys = NULL, ARRAY_COUNT(edpc.keys) = 0, edpc.cap = 0;
    edpc.built = false, edpc.count = edpc.cur = 0;
}

void Ed_PickCatLoad(stbIniCache_t const *strings) {
    Ed_PickCatFree();
    Ed_Resolve(strings, "WESTRING_ANY", edpc.any), Ed_Resolve(strings, "WESTRING_IMP_TYPE_OTHER", edpc.other);
}

uint32_t Ed_PickCats(void) {
    if (!edpc.built && edoe.loaded) Ed_PickCatBuild(); /* the Object Editor's data is read after the picker's */
    return edpc.count;
}

cstring_t Ed_PickCatName(uint32_t c) {
    uint32_t const n = Ed_PickCats();
    return !c || c >= n ? edpc.any : c == n - 1 ? edpc.other : edoe.text[edpc.tab[c]][OK_TAB];
}

uint32_t Ed_PickCat(void) { return edpc.cur; }

void Ed_PickCatSet(uint32_t c) { edpc.cur = c < Ed_PickCats() ? c : 0; }

bool Ed_PickCatKeeps(cstring_t path) {
    uint32_t const n = Ed_PickCats();
    char key[ED_PC_KEY];
    if (!edpc.cur || edpc.cur >= n) return true;
    Ed_PickCatKey(path, key, sizeof(key));
    edPickCatKey_t const want = { key, 0 }, *hit = edpc.keys ? bsearch(&want, edpc.keys, ARRAY_COUNT(edpc.keys), sizeof(*edpc.keys), Ed_PickCatOrder) : NULL;
    uint32_t const tabs = hit ? hit->tabs : 0;
    return edpc.cur == n - 1 ? !tabs : (tabs & 1u << edpc.tab[edpc.cur]);
}

/* The drop-down: the category shown, and its list of every category, one row each. Its height is the rows' with the
 * combo's own padding and border (Nuklear's NK_PANEL_COMBO), not the window's, which the dialog sets to 0: with
 * those every category shows without a scroll bar. */
void Ed_PickCatCombo(float x, float y, float w) {
    struct nk_context *nk = ed.nk;
    struct nk_style_window const *s = &nk->style.window;
    uint32_t const n = Ed_PickCats();
    float const h = n * (EDP_ROW_H + s->spacing.y) + 2 * (s->combo_padding.y + s->combo_border);
    Ed_Put(x, y, w, EDP_ROW_H);
    if (!nk_combo_begin_label(nk, Ed_PickCatName(edpc.cur), nk_vec2(w, h))) return;
    Ed_EscapePopup();
    nk_layout_row_dynamic(nk, EDP_ROW_H, 1);
    FOR_LOOP(c, n) if (nk_combo_item_label(nk, Ed_PickCatName(c), NK_TEXT_LEFT)) edpc.cur = c;
    nk_combo_end(nk);
}
