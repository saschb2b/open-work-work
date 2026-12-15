/*
 * ed_trigtext.c - a parameter's value as World Editor's trigger text shows it (ed_trigtext.h). A GUI trigger keeps a
 * region, a camera or a trigger as its generated global (gg_rct_Spawn_Area, W3_VarName of the name) and a placed
 * unit or destructable as gg_unit_<id>_<number>; the text showed those and TRIGSTR_ keys where World Editor shows
 * "Spawn Area <gen>", "Footman 0001 <gen>" and the string. The name is found by making each object's global again
 * and comparing, so it is the object's own name with its spaces.
 */
#include "ed_trigtext.h"
#include "ed_trigger_local.h"
#include "ed_object.h"
#include "ed_tables.h"
#include "games/warcraft-3/common/w3_jassgen_local.h" /* W3_VarName */
#include "games/warcraft-3/common/w3_props.h"

#define ED_TT_PLACED 8 // bytes of gg_unit_ and gg_dest_: the id follows

/* The named objects a generated global stands for. */
typedef enum { TT_REGION, TT_CAMERA, TT_TRIGGER, TT_KINDS } edTtKind_t;

static cstring_t const ed_tt_prefix[TT_KINDS] = {
    [TT_REGION] = "gg_rct_",
    [TT_CAMERA] = "gg_cam_",
    [TT_TRIGGER] = "gg_trg_",
};

static cstring_t const ed_tt_placed[] = { "gg_unit_", "gg_dest_" };
static cstring_t const ed_tt_types[TT_KINDS] = { "rect", "camerasetup", "trigger" };

static void const *Ed_TtFile(cstring_t name) {
    w3MapFile_t const *f = W3Map_Find(&ed.doc.map, name);
    return f ? f->data : NULL;
}

/* Object i of kind's name, NULL past the last. */
static cstring_t Ed_TtName(edTtKind_t kind, uint32_t i) {
    w3rFile_t const *w3r = kind == TT_REGION ? Ed_TtFile("war3map.w3r") : NULL;
    w3cFile_t const *w3c = kind == TT_CAMERA ? Ed_TtFile("war3map.w3c") : NULL;
    if (w3r) return i < ARRAY_COUNT(w3r->regions) ? w3r->regions[i].name : NULL;
    if (w3c) return i < ARRAY_COUNT(w3c->cameras) ? w3c->cameras[i].name : NULL;
    if (kind == TT_TRIGGER) return i < ARRAY_COUNT(edt.t.triggers) ? edt.t.triggers[i].name : NULL;
    return NULL;
}

/* Use the same names and prefixes to create a reference as to display it. Skip comment rows. */
cstring_t Ed_TrigNamedValue(cstring_t type, uint32_t i, char *key) {
    FOR_LOOP(k, TT_KINDS) if (!strcmp(type, ed_tt_types[k])) {
        cstring_t const name = Ed_TtName((edTtKind_t)k, i);
        if (!name) return NULL;
        if (k == TT_TRIGGER && edt.t.triggers[i].comment) return "";
        W3_VarName(ed_tt_prefix[k], name, key, ED_MAX_STRING);
        return name;
    }
    return NULL;
}

bool Ed_TrigValueText(cstring_t value, char *out, size_t size) {
    char gen[1 + ED_MAX_STRING], var[ED_MAX_STRING], name[ED_MAX_STRING]; /* gen: the space, then the string */
    wtsFile_t const *wts = Ed_TtFile("war3map.wts");
    if (!strncmp(value, "TRIGSTR_", 8)) {
        if (W3_TrigStr(wts, value) < 0) return false; /* a key the map's strings lack shows as it is */
        return snprintf(out, size, "%s", W3_TextOf(wts, value)), true;
    }
    if (strncmp(value, "gg_", 3)) return false;
    /* HACK: the strings reader trims a value's leading space, which retail's " <gen>" has and World Editor shows
     * ("Spawn Area <gen>"): it is put back while the reader has no form that keeps it */
    gen[0] = ' ', Ed_Resolve(Ed_Strings(), "WESTRING_GENVAR_SUFFIX", gen + 1);
    FOR_LOOP(k, TT_KINDS) {
        if (strncmp(value, ed_tt_prefix[k], strlen(ed_tt_prefix[k]))) continue;
        for (uint32_t i = 0; Ed_TtName((edTtKind_t)k, i); i++) {
            W3_VarName(ed_tt_prefix[k], Ed_TtName((edTtKind_t)k, i), var, sizeof(var));
            if (!strcmp(var, value)) return snprintf(out, size, "%s%s", Ed_TtName((edTtKind_t)k, i), gen), true;
        }
        return false;
    }
    FOR_LOOP(k, sizeof(ed_tt_placed) / sizeof(*ed_tt_placed)) {
        uint32_t id = 0;
        if (strncmp(value, ed_tt_placed[k], ED_TT_PLACED) || strlen(value) < ED_TT_PLACED + 6 || value[ED_TT_PLACED + 4] != '_') continue;
        memcpy(&id, value + ED_TT_PLACED, 4);
        return snprintf(out, size, "%s %s%s", Ed_TbObjectName(id, name, sizeof(name)), value + ED_TT_PLACED + 5, gen), true;
    }
    return false;
}
