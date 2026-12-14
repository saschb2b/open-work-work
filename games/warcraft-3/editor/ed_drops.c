/*
 * ed_drops.c - a placed record's drops by name (ed_drops.h, docs/editor/inspector.md#items-dropped). A random item is
 * stored as 'Y', its class letter ('i' Permanent to 'o' Miscellaneous, 'Y' any class), 'I' and its level's digit ('/'
 * any level), as war3map.j's ChooseRandomItemEx reads it (w3_jassgen_tables.c); its name is the Unit palette's words
 * for it: World Editor's "Random Item", the level menu's entry and the class menu's entry.
 */
#include "ed_drops.h"
#include "ed_names.h"
#include "ed_objprops.h"
#include "editor/edp.h"
#include <ctype.h>
#include <math.h>
#include <stdio.h>

#define ED_RAND_ANY '/' // a random item id's level character for any level
#define ED_CHANCE_W 0.2f // of the row; an item's chance column, "100%" with room, the name taking the rest

int32_t Ed_RandClass(uint32_t id) {
    char const *c = (char const *)&id;
    int32_t const k = c[1] == 'Y' ? 0 : c[1] - 'i' + 1;
    bool const rand = c[0] == 'Y' && c[2] == 'I' && (c[3] == ED_RAND_ANY || isdigit((unsigned char)c[3]));
    return rand && k >= 0 && k < ED_CLASSES ? k : -1;
}

/* The id World Editor stores for a random item of a level (0 any, else the level + 1, 0 to 9) and a class (0 any). */
uint32_t Ed_RandItem(uint32_t level, uint32_t cls) {
    return MAKEFOURCC('Y', cls ? 'i' + cls - 1 : 'Y', 'I', level ? '0' + MIN(level - 1, 9) : ED_RAND_ANY);
}

/* The drops in list order: the record's own sets when it has any (Use Custom Item Table, which leaves no table),
 * else the items of the war3map.w3i table it names. More than ED_MAX_DROPS items are cut, logged once. */
uint32_t Ed_Drops(edDropSrc_t const *src, edDrop_t out[ED_MAX_DROPS], w3iItemTable_t const **from) {
    static bool logged;
    w3iFile_t const *w3i = ed.doc.w3i;
    uint32_t n = 0, total = 0;
    *from = NULL;
    FOR_LOOP(s, src->nsets) FOR_EACH_ARRAY(dooDrop_t, d, src->sets[s].items) {
        if (n < ED_MAX_DROPS) out[n++] = (edDrop_t){ s, d->id, d->chance };
        total++;
    }
    FOR_LOOP(t, !src->nsets && w3i && src->table != (uint32_t)W3_NO_INDEX ? ARRAY_COUNT(w3i->itemTables) : 0) {
        if (w3i->itemTables[t].number != src->table) continue;
        *from = &w3i->itemTables[t];
        FOR_LOOP(s, ARRAY_COUNT((*from)->sets)) FOR_EACH_ARRAY(w3iItem_t, d, (*from)->sets[s].items) {
            if (n < ED_MAX_DROPS) out[n++] = (edDrop_t){ s, d->id, d->chance };
            total++;
        }
        break;
    }
    if (total > n && !logged) logged = true, fprintf(stderr, "editor: a drop list of %u items shows its first %u\n", total, n);
    return n;
}

/* An item's name: a random item's in the Unit palette's words, an item's as the palette names it, else its id. */
void Ed_DropName(uint32_t id, char out[ED_MAX_STRING]) {
    char const *c = (char const *)&id;
    int32_t const cls = Ed_RandClass(id);
    edUnitObj_t const *o = cls < 0 ? Ed_UnitObjOf(id) : NULL;
    char level[ED_MAX_STRING];
    if (cls < 0 && o && o->b.text[0]) snprintf(out, ED_MAX_STRING, "%s", o->b.text);
    else if (cls < 0) snprintf(out, ED_MAX_STRING, "%.4s", c);
    if (cls < 0) return;
    if (c[3] == ED_RAND_ANY) snprintf(level, sizeof(level), "%s", edu.text[U_ANYLEVEL]);
    else snprintf(level, sizeof(level), "%.*s %c", ED_MAX_STRING / 2, edu.text[U_LEVEL], c[3]);
    snprintf(out, ED_MAX_STRING, "%.*s (%.*s, %.*s)", ED_MAX_STRING / 3, Ed_NameText(EN_RANDITEM), ED_MAX_STRING / 3,
             level, ED_MAX_STRING / 4, edu.classes[cls]);
}

/* The level an item stands for: a random item's digit, an item's ItemData.slk Level. */
int32_t Ed_DropLevel(uint32_t id) {
    char const *c = (char const *)&id;
    edUnitObj_t const *o = Ed_RandClass(id) < 0 ? Ed_UnitObjOf(id) : NULL;
    if (Ed_RandClass(id) >= 0) return c[3] == ED_RAND_ANY ? -1 : c[3] - '0';
    return o && o->kind == W3_UK_ITEM ? (int32_t)o->level : -1;
}

/* The Inspector's Items Dropped: the map's item table by name when the record uses one, then each set under World
 * Editor's "Item Set" and its number, an item a row with its chance before its name, both rows the dock's whole width
 * and a name too long for it wrapped onto more lines (a random item's is long; it was cut in a narrow dock); None for
 * a record that drops nothing. A table number war3map.w3i lacks shows as that number, so the broken link is seen. */
void Ed_InspectDrops(struct nk_context *nk, edDropSrc_t const *src, bool *open) {
    edDrop_t drops[ED_MAX_DROPS];
    w3iItemTable_t const *from;
    uint32_t const n = Ed_Drops(src, drops, &from);
    char label[ED_MAX_STRING], name[ED_MAX_STRING];
    struct nk_color const muted = Edp_Theme()->text_muted, text = Edp_Theme()->text;
    struct nk_vec2 const pad = nk->style.text.padding;
    float const line = nk->style.font->height + 2 * pad.y;
    if (!Edp_Section(nk, edo.text[O_TAB_DROPS], open)) return;
    if (!src->nsets && src->table != (uint32_t)W3_NO_INDEX) {
        snprintf(name, sizeof(name), "%u", src->table);
        Edp_PropStatic(nk, edo.text[O_DROPS_TABLE], from && from->name ? from->name : name);
    }
    if (!n && (src->nsets || src->table == (uint32_t)W3_NO_INDEX)) Edp_PropStatic(nk, edo.text[O_DROPS], edo.text[O_NONE]);
    FOR_LOOP(i, n) {
        if (!i || drops[i].set != drops[i - 1].set) {
            snprintf(label, sizeof(label), "%.*s %u", ED_MAX_STRING / 2, edo.text[O_DROPS_SET], drops[i].set + 1);
            nk_layout_row_dynamic(nk, EDP_ROW_H, 1);
            nk_label_colored(nk, label, NK_TEXT_LEFT, muted);
        }
        snprintf(label, sizeof(label), "%u%%", drops[i].chance);
        Ed_DropName(drops[i].id, name);
        float const w = nk_window_get_content_region(nk).w * (1.0f - ED_CHANCE_W) - 2 * pad.x, need = Ed_TextWidth(name);
        float const lines = w > 0 && need > w ? ceilf(need / w) + 1 : 1; /* one more: words wrap before the edge */
        nk_layout_row(nk, NK_DYNAMIC, MAX(EDP_ROW_H, lines * line), 2, (float[]){ ED_CHANCE_W, 1.0f - ED_CHANCE_W });
        nk_label_colored(nk, label, NK_TEXT_ALIGN_TOP | NK_TEXT_ALIGN_RIGHT, muted);
        nk_label_colored_wrap(nk, name, text);
    }
}
