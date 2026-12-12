/*
 * ed_object_names.c - object ids in a field's value shown by their objects' names (ed_object_names.h,
 * docs/editor/object-filter.md). 1.29.2's metadata gives the fields that hold objects types of their own: a unit's
 * Abilities (uabi) is an abilityList, its Structures Built (ubui) a unitList, its Requirements (ureq) and an
 * upgrade's (greq) a techList. Their values are ids, which the field list showed as stored ("Adef,Aihn"); a map maker
 * reads names. The raw data view (Ctrl+D) still shows the ids.
 */
#include "ed_object_names.h"
#include <string.h>

#define ED_OBJ_ID_KINDS 3 // kinds a type's ids can be of: a techList holds units, upgrades and (rarely) items

/* The 1.29.2 metadata types that hold object ids, a list or one, and the kinds their ids are looked up in, in order
 * (UnitMetaData.slk, AbilityMetaData.slk, UpgradeMetaData.slk: types ending in List or Code). TODO: World Editor
 * 1.29.2 tells them apart in its code; these are its types' names, and that it names a techList's ids in this order
 * is not compared. */
static struct {
    cstring_t type;
    uint32_t count;
    w3ObjKind_t kinds[ED_OBJ_ID_KINDS];
} const ed_obj_id_types[] = {
    { "abilCode", 1, { W3O_ABILITIES } },
    { "abilityList", 1, { W3O_ABILITIES } },
    { "buffList", 1, { W3O_BUFFS } },
    { "heroAbilityList", 1, { W3O_ABILITIES } },
    { "itemList", 1, { W3O_ITEMS } },
    { "techList", 3, { W3O_UNITS, W3O_UPGRADES, W3O_ITEMS } },
    { "unitCode", 1, { W3O_UNITS } },
    { "unitList", 1, { W3O_UNITS } },
    { "upgradeCode", 1, { W3O_UPGRADES } },
    { "upgradeList", 1, { W3O_UPGRADES } },
};

/* An id's object of a kind by its name: a custom object of the map's object data with its base, else a standard
 * object of the tables. False when the kind has no such object (a techList's HERO, a typing error): the id shows. */
static bool Ed_ObjIdName(w3ObjKind_t kind, uint32_t id, char *out, size_t size) {
    objFile_t const *file = Ed_ObjFile(kind);
    objRecord_t const *r = NULL;
    FOR_LOOP(i, file ? ARRAY_COUNT(file->custom) : 0) if (file->custom[i].id == id) r = &file->custom[i];
    if (!r && !W3_ObjStandard(&edoe.data[kind], id)) return false;
    Ed_ObjName(kind, id, r ? r->base : id, out, size);
    return true;
}

bool Ed_ObjIdsShown(w3ObjField_t const *f, cstring_t value, char *out, size_t size) {
    uint32_t t = 0, n = sizeof(ed_obj_id_types) / sizeof(*ed_obj_id_types);
    size_t at = 0;
    while (t < n && (!f->type || strcmp(f->type, ed_obj_id_types[t].type))) t++;
    if (t == n) return false;
    out[0] = '\0';
    for (cstring_t v = value; *v && at + 1 < size;) {
        size_t const len = strcspn(v, ",");
        char name[2 * ED_MAX_STRING] = "";
        uint32_t id = 0;
        bool named = false;
        if (len == sizeof(id)) memcpy(&id, v, sizeof(id));
        FOR_LOOP(k, id ? ed_obj_id_types[t].count : 0)
            if (!named) named = Ed_ObjIdName(ed_obj_id_types[t].kinds[k], id, name, sizeof(name));
        at += (size_t)snprintf(out + at, size - at, "%s%.*s", at ? ", " : "", named ? (int)strlen(name) : (int)len,
                               named ? name : v);
        v += len + (v[len] == ',');
        at = MIN(at, size - 1);
    }
    return true;
}
