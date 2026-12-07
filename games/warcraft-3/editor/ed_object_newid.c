/*
 * ed_object_newid.c - the id of a new custom object chosen in the new object dialog (ed_object_newid.h,
 * docs/editor/object-new-id.md). The field has no part in [NewObjectDialog], which is 1.29.2's: it takes the name
 * field's line from the name field's right end to the base list's, behind World Editor's own "ID"
 * (WESTRING_CE_BUTTON_ID); what is wrong with a typed id stands on the base label's line, in the editor's own words
 * (UI\OpenWorkWorkEditStrings.txt). A map's script names objects by these ids ('h001'), so one that says what the
 * object is ('hGRD') is worth choosing.
 */
#include "ed_object_newid.h"
#include "ed_own.h"
#include <ctype.h>
#include <stdio.h>

#define ED_NEWID_KEY "WESTRING_CE_BUTTON_ID"
#define ED_NEWID_LEN 4 // characters of an object id
#define ED_NEWID_BAD nk_rgb(192, 0, 0) /* the label and the reason of an id that cannot be used: a changed value's red */

/* Why an id cannot be used: the editor's own strings, by ed_newid_keys. */
typedef enum { NI_FORM, NI_HERO, NI_TAKEN, NI_COUNT } edNewIdWhy_t;

static cstring_t const ed_newid_keys[NI_COUNT] = {
    [NI_FORM] = "OWWSTRING_OE_NEWID_FORM",
    [NI_HERO] = "OWWSTRING_OE_NEWID_HERO",
    [NI_TAKEN] = "OWWSTRING_OE_NEWID_TAKEN",
};

static struct {
    char id[ED_NEWID_LEN + 1];    /* the field's text */
    char given[ED_NEWID_LEN + 1]; /* the id World Editor's rule gave when the field last followed it */
    uint32_t base;                /* the base given is for; 0: none yet */
    char why[NI_COUNT][ED_MAX_STRING];
    bool loaded;                  /* why is read */
} edni;

void Ed_ObjNewIdOpen(void) { edni.id[0] = edni.given[0] = '\0', edni.base = 0; }

static cstring_t Ed_ObjNewIdWhy(edNewIdWhy_t w) {
    if (!edni.loaded) Ed_OwnTexts(ed_newid_keys, edni.why, NI_COUNT), edni.loaded = true;
    return edni.why[w];
}

bool Ed_ObjNewIdFree(objFile_t const *file, uint32_t base, uint32_t id, cstring_t *why) {
    w3ObjData_t const *d = &edoe.data[edoe.tab];
    char const *c = (char const *)&id, *b = (char const *)&base;
    *why = Ed_ObjNewIdWhy(NI_FORM);
    FOR_LOOP(i, ED_NEWID_LEN) if (!isalnum((unsigned char)c[i]) || (unsigned char)c[i] > 127) return false;
    *why = Ed_ObjNewIdWhy(NI_HERO);
    if (edoe.tab == W3O_UNITS && !isupper((unsigned char)c[0]) != !isupper((unsigned char)b[0])) return false;
    *why = Ed_ObjNewIdWhy(NI_TAKEN);
    return !W3_ObjStandard(d, id) && !(file && W3_ObjRecord(file, id));
}

/* The field's text as an id: 0 unless it is whole and free. */
static uint32_t Ed_ObjNewIdTyped(uint32_t base, cstring_t *why) {
    uint32_t id = 0;
    *why = Ed_ObjNewIdWhy(NI_FORM);
    if (strlen(edni.id) != ED_NEWID_LEN) return 0;
    memcpy(&id, edni.id, ED_NEWID_LEN);
    return Ed_ObjNewIdFree(Ed_ObjFile(edoe.tab), base, id, why) ? id : 0;
}

uint32_t Ed_ObjNewIdField(uint32_t base, bool *enter) {
    struct nk_context *nk = ed.nk;
    edRect_t const *name = &ed.parts[PART_NO_NAME], *nl = &ed.parts[PART_NO_NAME_LABEL], *pal = &ed.parts[PART_NO_PAL];
    edRect_t const *pl = &ed.parts[PART_NO_PAL_LABEL];
    char label[ED_MAX_STRING];
    cstring_t why;
    Ed_Resolve(Ed_Strings(), ED_NEWID_KEY, label);
    /* The id follows the chosen base (a unit's begins with its base's letter) until another is typed. */
    if (base != edni.base) {
        static objFile_t const none;
        objFile_t const *file = Ed_ObjFile(edoe.tab);
        uint32_t const id = W3_ObjNewId(file ? file : &none, &edoe.data[edoe.tab], base);
        bool const follows = !edni.base || !strcmp(edni.id, edni.given);
        snprintf(edni.given, sizeof(edni.given), "%.4s", id ? (char const *)&id : "");
        if (follows) memcpy(edni.id, edni.given, sizeof(edni.id));
        edni.base = base;
    }
    uint32_t const id = Ed_ObjNewIdTyped(base, &why);
    float const gap = (float)nl->x, lw = Ed_TextWidth(label) + gap, x = (float)(name->x + name->w) + gap;
    float const right = (float)(pal->x + pal->w), px = (float)(pl->x + pl->w);
    Ed_Put(x, (float)nl->y, lw, (float)nl->h);
    if (id) nk_label(nk, label, NK_TEXT_LEFT);
    else nk_label_colored(nk, label, NK_TEXT_LEFT, ED_NEWID_BAD);
    Ed_Put(x + lw, (float)name->y, right - x - lw, (float)name->h);
    nk_flags const sig = NK_EDIT_FIELD | NK_EDIT_SIG_ENTER;
    *enter = nk_edit_string_zero_terminated(nk, sig, edni.id, sizeof(edni.id), nk_filter_ascii) & NK_EDIT_COMMITED;
    if (id) return id;
    Ed_Put(px, (float)pl->y, right - px, (float)pl->h);
    nk_label_colored(nk, why, NK_TEXT_RIGHT, ED_NEWID_BAD);
    return 0;
}
