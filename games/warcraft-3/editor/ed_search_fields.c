/* Object Editor destinations for the palette. Match the object first so opening Ctrl+K never materializes
 * hundreds of thousands of object/field/level combinations or changes the current selection. */
#include "ed_search.h"
#include "editor/edp_theme.h"
#include <stdio.h>
#include <string.h>

#define ED_FIELD_PREFIX 3 // letters before expanding a field-only prefix to every object with that field

/* The metadata table is stable until editor shutdown. Its row and level share the platform's index. */
static void Ed_SearchEdit(void *user, uint32_t index) {
    edSearchObject_t const *key = user;
    w3ObjData_t const *data = &edoe.data[key->kind];
    uint32_t const n = ARRAY_COUNT(data->fields), id = data->fields[index % n].id;
    if (Ed_SearchPickObject(key->kind, key->id) && !Ed_ObjEditField(id, index / n))
        fprintf(stderr, "editor: %.4s no longer has field %.4s at level %u\n", (char *)&key->id, (char *)&id, index / n);
}

/* Take the longest leading object name or raw id. Leave at least one word for the field. */
static cstring_t Ed_SearchSplit(cstring_t query, cstring_t name, uint32_t id, int32_t *score) {
    char part[EDP_CMD_QUERY_MAX], raw[5];
    if (!strchr(query, ' ')) return NULL;
    snprintf(raw, sizeof(raw), "%.4s", (char const *)&id);
    snprintf(part, sizeof(part), "%s", query);
    for (char *end; (end = strrchr(part, ' '));) {
        *end = '\0';
        cstring_t rest = query + (end - part) + 1;
        rest += strspn(rest, " ");
        if (!*part || !*rest) continue;
        *score = MAX(Edp_FuzzyScore(part, name), Edp_FuzzyScore(part, raw));
        if (*score >= 0) return rest;
    }
    return NULL;
}

/* A repeated row is addressed by appending its number to either its name or id, e.g. "RXhw greq 3". */
void Ed_SearchFields(edSearchResults_t *results, cstring_t query, edSearchObject_t *key, cstring_t name) {
    int32_t prefix = 0;
    cstring_t term = Ed_SearchSplit(query, name, key->id, &prefix);
    size_t const len = strlen(query);
    if (!term && len < ED_FIELD_PREFIX) return;
    w3ObjKind_t const k = key->kind;
    w3ObjData_t const *d = &edoe.data[k];
    edObj_t const o = { .id = key->id, .base = key->base, .use = key->use, .custom = key->id != key->base };
    uint32_t levels = 0;
    FOR_LOOP(i, ARRAY_COUNT(d->fields)) {
        w3ObjField_t const *f = &d->fields[i];
        char resolved[ED_OBJ_LABEL + ED_MAX_STRING];
        cstring_t label = f->effect ? Ed_ObjBaseLabel(k, &o, i, resolved) : edoe.labels[k][i];
        label += edoe.named[k][i];
        bool const bare = len >= ED_FIELD_PREFIX && (!strncasecmp(label, query, len) ||
                          (len == sizeof(f->id) && !strncasecmp((char const *)&f->id, query, len)));
        if (!bare && !term) continue;
        if (!Ed_ObjFieldFor(k, &o, f)) continue;
        if (!levels && W3_ObjLeveled(d, f)) levels = Ed_ObjLevelsFor(k, &o);
        uint32_t const cols = W3_ObjColumns(d, f), top = W3_ObjLeveled(d, f) ? levels : cols > 1 ? cols : 0;
        cstring_t q = bare ? query : term;
        for (uint32_t l = top ? 1 : 0; l <= top; l++) {
            char text[ED_OBJ_LABEL + ED_MAX_STRING + 16], suffix[16] = "";
            edpPaletteHit_t hit = { .category = "Field", .run = Ed_SearchEdit, .user = key,
                .index = l * ARRAY_COUNT(d->fields) + i, .tint = Edp_Theme()->accent, .icon = EDP_ICON_FIELD };
            if (l) snprintf(suffix, sizeof(suffix), " %u", l);
            snprintf(text, sizeof(text), "%s%s", label, suffix);
            snprintf(hit.detail, sizeof(hit.detail), "%.4s%s", (char const *)&f->id, suffix);
            int32_t const score = MAX(Edp_FuzzyScore(q, text), Edp_FuzzyScore(q, hit.detail));
            if (score < 0) continue;
            /* Splitting earns two word-start bonuses. Keep whole object names ahead of those partial matches. */
            hit.score = bare ? score / 2 : (prefix + score) * 3 / 4;
            snprintf(hit.label, sizeof(hit.label), "%.54s · %.68s", name, text);
            Edp_PaletteAddHit(results->hits, results->count, results->max, &hit);
        }
    }
}
