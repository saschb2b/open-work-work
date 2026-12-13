/*
 * ed_object.c - World Editor's Object Editor, its data and its edits (ed_object.h, docs/editor/object-editor.md): each
 * kind's fields from its *MetaData.slk with their World Editor names ([ObjectEditorCategories] and displayName), the
 * choices of UI\UnitEditorData.txt, a tab's standard objects (the palettes' lists) and the map's custom ones, a
 * field's value as the map, the base object or the tables give it, and every change as one CMD_OBJECTS edit of the
 * kind's object file and war3map.wts. ed_object_ui.c draws the window.
 */
#include "ed_object_limits.h"
#include "ed_models.h"
#include <stdlib.h>
#include "ed_object_newid.h"
#include "ed_object_filter.h"
#include "ed_object_undo.h"

#define ED_OBJ_NAME "Name"            /* the metadata field that names an object (unam, inam, bnam, dnam, gnam, anam) */
#define ED_OBJ_NAMES 2                // fields that can name an object of one kind: a buff's EditorName, else its Bufftip
#define ED_OBJ_SUFFIX "EditorSuffix"  /* the field shown after the name, as the palettes show it */
#define ED_OBJ_RACE "race"            /* the field the tree groups a list table's objects by (an upgrade's grac) */
#define ED_OBJ_EMPTY "_"              /* a table's cell that holds nothing: no suffix, no effect, no class */

/* The strings of each tab. */
static cstring_t const ed_obj_kind_keys[W3O_KINDS][OK_COUNT] = {
    [W3O_UNITS] = {
        "WESTRING_OE_TYPECAT_UNIT", "WESTRING_UE_STANDARDUNITS", "WESTRING_UE_CUSTOMUNITS",
        "WESTRING_UE_CREATECUSTOMUNIT", "WESTRING_UE_BASEUNIT", "WESTRING_UE_ENTERSTRING", "WESTRING_UE_FIELDNAME",
        "WESTRING_UE_FIELDVALUE", "WESTRING_UE_DLG_EDITVALUE", "WESTRING_MENU_OE_UNIT_NEW",
        "WESTRING_MENU_OE_UNIT_DELETE", "WESTRING_MENU_OE_UNIT_COPY", "WESTRING_MENU_OE_UNIT_PASTE",
        "WESTRING_MENU_OE_UNIT_RESETSEL",
    },
    [W3O_ITEMS] = {
        "WESTRING_OE_TYPECAT_ITEM", "WESTRING_IE_STANDARDITEMS", "WESTRING_IE_CUSTOMITEMS",
        "WESTRING_IE_CREATECUSTOMITEM", "WESTRING_IE_BASEITEM", "WESTRING_IE_ENTERSTRING", "WESTRING_IE_FIELDNAME",
        "WESTRING_IE_FIELDVALUE", "WESTRING_IE_DLG_EDITVALUE", "WESTRING_MENU_OE_ITEM_NEW",
        "WESTRING_MENU_OE_ITEM_DELETE", "WESTRING_MENU_OE_ITEM_COPY", "WESTRING_MENU_OE_ITEM_PASTE",
        "WESTRING_MENU_OE_ITEM_RESETSEL",
    },
    [W3O_DESTS] = {
        "WESTRING_OE_TYPECAT_DEST", "WESTRING_BE_STANDARDDESTS", "WESTRING_BE_CUSTOMDESTS",
        "WESTRING_BE_CREATECUSTOMDEST", "WESTRING_BE_BASEDEST", "WESTRING_BE_ENTERSTRING", "WESTRING_BE_FIELDNAME",
        "WESTRING_BE_FIELDVALUE", "WESTRING_BE_DLG_EDITVALUE", "WESTRING_MENU_OE_DEST_NEW",
        "WESTRING_MENU_OE_DEST_DELETE", "WESTRING_MENU_OE_DEST_COPY", "WESTRING_MENU_OE_DEST_PASTE",
        "WESTRING_MENU_OE_DEST_RESETSEL",
    },
    [W3O_DOODADS] = {
        "WESTRING_OE_TYPECAT_DOOD", "WESTRING_DE_STANDARDDOODS", "WESTRING_DE_CUSTOMDOODS",
        "WESTRING_DE_CREATECUSTOMDOOD", "WESTRING_DE_BASEDOOD", "WESTRING_DE_ENTERSTRING", "WESTRING_DE_FIELDNAME",
        "WESTRING_DE_FIELDVALUE", "WESTRING_DE_DLG_EDITVALUE", "WESTRING_MENU_OE_DOOD_NEW",
        "WESTRING_MENU_OE_DOOD_DELETE", "WESTRING_MENU_OE_DOOD_COPY", "WESTRING_MENU_OE_DOOD_PASTE",
        "WESTRING_MENU_OE_DOOD_RESETSEL",
    },
    [W3O_ABILITIES] = {
        "WESTRING_OE_TYPECAT_ABIL", "WESTRING_AE_STANDARDABILS", "WESTRING_AE_CUSTOMABILS",
        "WESTRING_AE_CREATECUSTOMABIL", "WESTRING_AE_BASEABIL", "WESTRING_AE_ENTERSTRING", "WESTRING_AE_FIELDNAME",
        "WESTRING_AE_FIELDVALUE", "WESTRING_AE_DLG_EDITVALUE", "WESTRING_MENU_OE_ABIL_NEW",
        "WESTRING_MENU_OE_ABIL_DELETE", "WESTRING_MENU_OE_ABIL_COPY", "WESTRING_MENU_OE_ABIL_PASTE",
        "WESTRING_MENU_OE_ABIL_RESETSEL", "WESTRING_AEVAL_LVL",
    },
    [W3O_BUFFS] = {
        "WESTRING_OE_TYPECAT_BUFF", "WESTRING_FE_STANDARDBUFFS", "WESTRING_FE_CUSTOMBUFFS",
        "WESTRING_FE_CREATECUSTOMBUFF", "WESTRING_FE_BASEBUFF", "WESTRING_FE_ENTERSTRING", "WESTRING_FE_FIELDNAME",
        "WESTRING_FE_FIELDVALUE", "WESTRING_FE_DLG_EDITVALUE", "WESTRING_MENU_OE_BUFF_NEW",
        "WESTRING_MENU_OE_BUFF_DELETE", "WESTRING_MENU_OE_BUFF_COPY", "WESTRING_MENU_OE_BUFF_PASTE",
        "WESTRING_MENU_OE_BUFF_RESETSEL",
    },
    [W3O_UPGRADES] = {
        "WESTRING_OE_TYPECAT_UPGR", "WESTRING_GE_STANDARDUPGRS", "WESTRING_GE_CUSTOMUPGRS",
        "WESTRING_GE_CREATECUSTOMUPGR", "WESTRING_GE_BASEUPGR", "WESTRING_GE_ENTERSTRING", "WESTRING_GE_FIELDNAME",
        "WESTRING_GE_FIELDVALUE", "WESTRING_GE_DLG_EDITVALUE", "WESTRING_MENU_OE_UPGR_NEW",
        "WESTRING_MENU_OE_UPGR_DELETE", "WESTRING_MENU_OE_UPGR_COPY", "WESTRING_MENU_OE_UPGR_PASTE",
        "WESTRING_MENU_OE_UPGR_RESETSEL", "WESTRING_GEVAL_LVL",
    },
};

/* The fields that name an object of a kind, the first with a value: Name, but a buff's EditorName (Blizzard's
 * "Blizzard (Caster)") and, for one without, its Bufftip. TODO: World Editor 1.29.2's tree names a buff in its code;
 * EditorName before Bufftip is not compared. */
static cstring_t const ed_obj_names[W3O_KINDS][ED_OBJ_NAMES] = {
    [W3O_UNITS] = { ED_OBJ_NAME },
    [W3O_ITEMS] = { ED_OBJ_NAME },
    [W3O_DESTS] = { ED_OBJ_NAME },
    [W3O_DOODADS] = { ED_OBJ_NAME },
    [W3O_ABILITIES] = { ED_OBJ_NAME },
    [W3O_BUFFS] = { "EditorName", "Bufftip" },
    [W3O_UPGRADES] = { ED_OBJ_NAME },
};

/* The nodes below a race in the tree of a kind whose list table has a sort column (AbilityData.slk's and
 * AbilityBuffData.slk's: unit, hero or item): an object sits under the node of its row's sort, under the first for any
 * other; key names the node. TODO: World Editor 1.29.2 builds its tree in its code. Its strings give the abilities
 * and the buffs an Items node each (WESTRING_AE_ITEMS, WESTRING_FE_ITEMS), which the sort column fits; the Units and
 * Heroes strings, the order and that it is this column are not compared with it running. */
typedef struct {
    cstring_t sort, key;
} edObjClass_t;

static edObjClass_t const ed_obj_classes[W3O_KINDS][ED_OBJ_CLASSES] = {
    [W3O_ABILITIES] = {
        { "unit", "WESTRING_UNITS" },
        { "hero", "WESTRING_UTYPE_HEROES" },
        { "item", "WESTRING_AE_ITEMS" },
    },
    [W3O_BUFFS] = {
        { "unit", "WESTRING_UNITS" },
        { "hero", "WESTRING_UTYPE_HEROES" },
        { "item", "WESTRING_FE_ITEMS" },
    },
};

/* The W3O_USE_* class the metadata picks an ability's fields by: the first whose field (a bool of AbilityData.slk)
 * its row sets, else a unit's. */
static struct {
    cstring_t field;
    uint8_t use;
} const ed_obj_uses[] = {
    { "hero", W3O_USE_HERO },
    { "item", W3O_USE_ITEM },
};

/* The strings every tab shares. TODO: WESTRING_NAME labels the new object dialog's name field; World Editor's own
 * dialog resource holds its text, not compared. */
static cstring_t const ed_obj_keys[OT_COUNT] = {
    [OT_TITLE] = "WESTRING_OBJECTEDITOR",
    [OT_MODIFY] = "WESTRING_MENU_OE_MODIFYFIELD",
    [OT_RESET] = "WESTRING_MENU_OE_RESETFIELD",
    [OT_ENTERNUMBER] = "WESTRING_UE_ENTERNUMBER",
    [OT_TRUE] = "WESTRING_TRUE",
    [OT_FALSE] = "WESTRING_FALSE",
    [OT_DOODVAR] = "WESTRING_OE_TYPECAT_SUFFIX_DOODVAR",
    [OT_NONE] = "WESTRING_NONE",
    [OT_NAME] = "WESTRING_NAME",
    [OT_RAW] = "WESTRING_MENU_OE_TOGGLERAWDATA",
    [OT_FIND] = "WESTRING_MENU_OE_FIND",
    [OT_FINDNEXT] = "WESTRING_MENU_OE_FINDNEXT",
    [OT_FINDPREV] = "WESTRING_MENU_OE_FINDPREV",
    [OT_FINDTITLE] = "WESTRING_FINDDLG_TITLE",
    [OT_FINDLABEL] = "WESTRING_FINDDLG_FIND",
    [OT_FINDCASE] = "WESTRING_FINDDLG_CASESENS",
    [OT_SHIFT] = "WESTRING_HOTKEY_MOD_SHIFT",
};

edObjects_t edoe;

/* An edit's arguments: the object and field it changes, the text a field takes or a new object's name, the base of a
 * new object, the object a paste copies; id: the new object's id, the dialog's or (0) set by the edit; act: an edit of a
 * whole object's Edit menu item, which names it (ed_object_undo.c). */
typedef struct {
    edObj_t const *o;
    w3ObjField_t const *f;
    uint32_t level, base, from, id;
    cstring_t text;
    edObjKindText_t act;
} edObjOp_t;

typedef bool (*edObjFn_t)(objFile_t *file, wtsFile_t *wts, edObjOp_t *op);

/* ------------------------------------------------------------------------------------------------ the data */

/* A text as a field shows it: a WESTRING_ key's string when World Editor's strings have it, else the text. A key the
 * strings lack shows as the key, which the window then shows plainly, where logging would repeat every frame. */
static void Ed_ObjText(cstring_t value, char *out, size_t size) {
    stbIniCache_t const *s = Ed_Strings();
    char shown[ED_MAX_STRING];
    if (strncmp(value, "WESTRING_", 9) || !s || !Stb_IniCacheFind(s, "WorldEditStrings", value))
        snprintf(out, size, "%s", value);
    else Ed_Resolve(s, value, shown), snprintf(out, size, "%s", shown);
}

/* fmt with its first %s or %d replaced by arg: World Editor's strings are data, never a format of the C library. */
void Ed_ObjFill(char *out, size_t size, cstring_t fmt, cstring_t arg) {
    cstring_t at = strstr(fmt, "%s");
    if (!at) at = strstr(fmt, "%d");
    if (at) snprintf(out, size, "%.*s%s%s", (int)(at - fmt), fmt, arg, at + 2);
    else snprintf(out, size, "%s", fmt);
}

/* A field type's choices and where their strings begin in edoe.choices; NULL when the type has none. */
static w3ObjEnum_t const *Ed_ObjType(cstring_t type, uint32_t *first) {
    uint32_t at = 0;
    FOR_EACH_ARRAY(w3ObjEnum_t, t, edoe.enums.types) {
        if (type && !strcmp(t->name, type)) return *first = at, ARRAY_COUNT(t->choices) ? t : NULL;
        at += ARRAY_COUNT(t->choices);
    }
    return NULL;
}

/* Each field's "Category - Name" ([ObjectEditorCategories] names the category's string), the fields by it, and every
 * choice's string. A category the data lacks shows its key, logged. TODO: World Editor 1.29.2 sorts the list as its
 * code does; by the label, as the list reads, is not compared. */
static void Ed_ObjLabels(w3ObjKind_t kind, stbIniCache_t const *strings, stbIniCache_t const *data) {
    w3ObjData_t *d = &edoe.data[kind];
    uint32_t const n = ARRAY_COUNT(d->fields);
    edoe.labels[kind] = n ? calloc(n, sizeof(*edoe.labels[kind])) : NULL;
    edoe.order[kind] = n ? malloc(n * sizeof(*edoe.order[kind])) : NULL;
    edoe.named[kind] = n ? calloc(n, sizeof(*edoe.named[kind])) : NULL;
    if (n && (!edoe.labels[kind] || !edoe.order[kind] || !edoe.named[kind])) {
        fprintf(stderr, "editor: out of memory for the Object Editor's %u fields\n", n);
        return;
    }
    FOR_LOOP(i, n) {
        w3ObjField_t const *f = &d->fields[i];
        char cat[ED_MAX_STRING], name[ED_MAX_STRING];
        cstring_t const key = data && f->category ? Stb_IniCacheFind(data, "ObjectEditorCategories", f->category) : 0;
        if (!key) fprintf(stderr, "editor: [ObjectEditorCategories] has no %s, the category of %.4s\n",
                          f->category ? f->category : "(none)", (char const *)&f->id);
        if (key) Ed_Resolve(strings, key, cat);
        else snprintf(cat, sizeof(cat), "%s", f->category ? f->category : "");
        Ed_Resolve(strings, f->display ? f->display : "", name);
        snprintf(edoe.labels[kind][i], sizeof(*edoe.labels[kind]), "%s - %s", cat, name);
        edoe.named[kind][i] = (uint16_t)MIN(strlen(cat) + 3, strlen(edoe.labels[kind][i]));
        uint32_t j = i;
        for (; j && strcasecmp(edoe.labels[kind][edoe.order[kind][j - 1]], edoe.labels[kind][i]) > 0; j--)
            edoe.order[kind][j] = edoe.order[kind][j - 1];
        edoe.order[kind][j] = i;
        if (f->type) W3_ObjEnum(&edoe.enums, f->type);
    }
}

void Ed_LoadObjEditor(stbIniCache_t const *strings) {
    char *text = Ed_ReadText("UI\\WorldEditData.txt");
    stbIniCache_t data = { 0 };
    bool const ok = text && Stb_IniCacheLoadBuffer(&data, text);
    uint32_t n = 0;
    Ed_FreeObjEditor();
    FOR_LOOP(k, W3O_KINDS) {
        FOR_LOOP(t, OK_COUNT) {
            if (ed_obj_kind_keys[k][t]) Ed_Resolve(strings, ed_obj_kind_keys[k][t], edoe.text[k][t]);
        }
        FOR_LOOP(c, ED_OBJ_CLASSES) {
            if (ed_obj_classes[k][c].key) Ed_Resolve(strings, ed_obj_classes[k][c].key, edoe.classes[k][c]);
        }
    }
    FOR_LOOP(t, OT_COUNT) Ed_Resolve(strings, ed_obj_keys[t], edoe.shared[t]);
    edoe.enums = (w3ObjEnums_t){ .read = ed.ei.FS_ReadFile, .release = ed.ei.FS_FreeFile };
    if (!W3_LoadObjEnums(&edoe.enums)) fprintf(stderr, "editor: the Object Editor's fields have no choices\n");
    FOR_LOOP(k, W3O_KINDS) {
        uint32_t const levels = w3_obj_kinds[k].levels;
        edoe.data[k] = (w3ObjData_t){ .read = ed.ei.FS_ReadFile, .release = ed.ei.FS_FreeFile };
        if (W3_LoadObjData(&edoe.data[k], k, &edoe.enums)) Ed_ObjLabels(k, strings, ok ? &data : NULL);
        if (levels && !W3_ObjField(&edoe.data[k], levels))
            fprintf(stderr, "editor: %s has no %.4s: its objects show one level\n", w3_obj_kinds[k].meta,
                    (char const *)&levels);
    }
    FOR_EACH_ARRAY(w3ObjEnum_t, t, edoe.enums.types) n += ARRAY_COUNT(t->choices);
    if (n && !(edoe.choices = calloc(n, sizeof(*edoe.choices)))) fprintf(stderr, "editor: out of memory for choices\n");
    FOR_EACH_ARRAY(w3ObjEnum_t, t, edoe.enums.types) FOR_EACH_ARRAY(w3ObjChoice_t, c, t->choices)
        if (edoe.choices) Ed_Resolve(strings, c->key, edoe.choices[edoe.num_choices++]);
    Stb_IniCacheFree(&data), free(text);
    Ed_ObjLimitsLoad();
    Ed_ObjFilterLoad();
    edoe.loaded = true;
}

void Ed_FreeObjEditor(void) {
    FOR_LOOP(k, W3O_KINDS) W3_FreeObjData(&edoe.data[k]), free(edoe.labels[k]), free(edoe.order[k]), free(edoe.named[k]);
    W3_FreeObjEnums(&edoe.enums);
    free(edoe.choices), free(edoe.objs);
    edoe = (edObjects_t){ .sel = -1, .field = -1 };
}

objFile_t *Ed_ObjFile(w3ObjKind_t kind) {
    w3MapFile_t const *f = ed.doc.open ? W3Map_Find(&ed.doc.map, w3_obj_kinds[kind].file) : NULL;
    return f ? f->data : NULL;
}

static wtsFile_t *Ed_ObjWts(void) {
    w3MapFile_t const *f = ed.doc.open ? W3Map_Find(&ed.doc.map, "war3map.wts") : NULL;
    return f ? f->data : NULL;
}

/* The open map is The Frozen Throne's: its war3mapUnits.doo is subversion 11, the Unit palette's rule. */
bool Ed_ObjTft(void) {
    unitsFile_t const *u = ed.doc.place[LAYER_UNITS];
    return u && u->subver >= 11;
}

static w3ObjField_t const *Ed_ObjNamed(w3ObjKind_t kind, cstring_t name) {
    FOR_EACH_ARRAY(w3ObjField_t, f, edoe.data[kind].fields) if (f->field && !strcmp(f->field, name)) return f;
    return NULL;
}

/* ------------------------------------------------------------------------------------------------ values */

/* A field's value of an object of a kind as text: its own modification, a custom object's base's modification, else
 * the tables' value of its base; a number as World Editor writes it, a war3map.wts reference as its text. False, out
 * empty, when none has one. TODO: that a custom object inherits its base's map modifications is the game's rule
 * (g_metadata.c); World Editor 1.29.2's is not compared. */
static bool Ed_ObjValueOf(w3ObjKind_t kind, edObj_t const *o, w3ObjField_t const *f, uint32_t level, char *out,
                          size_t size) {
    objFile_t const *file = Ed_ObjFile(kind);
    objMod_t const *m = file ? W3_ObjMod(W3_ObjRecord(file, o->id), f->id, level) : NULL;
    w3ObjValue_t v;
    if (!m && file && o->custom) m = W3_ObjMod(W3_ObjRecord(file, o->base), f->id, level);
    if (m) {
        v = (w3ObjValue_t){ (objType_t)m->type };
        if (m->type == OBJ_STRING) v.v.s = W3_TextOf(Ed_ObjWts(), m->value.s ? m->value.s : "");
        else if (m->type == OBJ_INT) v.v.i = m->value.i;
        else v.v.f = m->value.f;
        return W3_ObjFormat(&v, out, size), true;
    }
    if (!W3_ObjBase(&edoe.data[kind], o->base, f, level, out, size)) return false;
    /* A number's cell that holds no number is none: AbilityData.slk writes "-" for a level's cost an ability does not
     * have, and the field shows 0. TODO: that World Editor 1.29.2 shows 0 there is not compared. */
    if (f->store != OBJ_STRING && !W3_ObjParse(f->store, out, &v)) v = (w3ObjValue_t){ f->store };
    if (f->store != OBJ_STRING) W3_ObjFormat(&v, out, size);
    return true;
}

/* What a value field of an upgrade effect (Base, Mod, Code) holds for an object: UpgradeEffectMetaData's row for the
 * effect the object has in the field's slot. NULL for any other field, and when the effect has no such value. */
static w3ObjEffect_t const *Ed_ObjEffectOf(w3ObjKind_t kind, edObj_t const *o, w3ObjField_t const *f) {
    w3ObjField_t const *named = W3_ObjEffectField(&edoe.data[kind], f);
    char value[W3O_MAX_VALUE];
    uint32_t effect;
    if (!named || !Ed_ObjValueOf(kind, o, named, 0, value, sizeof(value)) || strlen(value) != sizeof(effect))
        return NULL;
    memcpy(&effect, value, sizeof(effect));
    return W3_ObjEffect(&edoe.data[kind], f, effect);
}

/* How many levels an object of a kind with levels has: its levels field's value (an upgrade's glvl), from 1 to the
 * field's maxVal; 1 for any other kind. */
uint32_t Ed_ObjLevelsFor(w3ObjKind_t kind, edObj_t const *o) {
    w3ObjField_t const *f = W3_ObjField(&edoe.data[kind], w3_obj_kinds[kind].levels);
    char value[W3O_MAX_VALUE];
    if (!f || !Ed_ObjValueOf(kind, o, f, 0, value, sizeof(value))) return 1;
    return (uint32_t)MAX(1, MIN(atoi(value), f->maxv && atoi(f->maxv) > 0 ? atoi(f->maxv) : 1));
}

uint32_t Ed_ObjLevels(edObj_t const *o) { return Ed_ObjLevelsFor(edoe.tab, o); }

bool Ed_ObjValue(edObj_t const *o, w3ObjField_t const *f, uint32_t level, char *out, size_t size) {
    return Ed_ObjValueOf(edoe.tab, o, f, level, out, size);
}

/* A value as the list shows it: a bool as World Editor's True or False, each comma element of a field whose type has
 * choices as the choice's string (nothing, for a field that can be empty, as WESTRING_NONE), a WESTRING_ key as its
 * string. */
void Ed_ObjShown(w3ObjField_t const *f, cstring_t value, char *out, size_t size) {
    uint32_t first = 0;
    w3ObjEnum_t const *t = Ed_ObjType(f->type, &first);
    size_t at = 0;
    if (f->type && !strcmp(f->type, "bool")) {
        snprintf(out, size, "%s", edoe.shared[atoi(value) ? OT_TRUE : OT_FALSE]);
        return;
    }
    if (!t) return Ed_ObjText(value, out, size);
    if (f->empty && (!value[0] || !strcmp(value, ED_OBJ_EMPTY))) {
        snprintf(out, size, "%s", edoe.shared[OT_NONE]);
        return;
    }
    out[0] = '\0';
    for (cstring_t v = value; *v && at + 1 < size;) {
        size_t const len = strcspn(v, ",");
        cstring_t shown = NULL;
        FOR_LOOP(i, MIN(ARRAY_COUNT(t->choices), edoe.num_choices - first)) {
            cstring_t const data = t->choices[i].data;
            if (strlen(data) == len && !strncmp(data, v, len)) shown = edoe.choices[first + i];
        }
        int const n = shown ? (int)strlen(shown) : (int)len;
        at += (size_t)snprintf(out + at, size - at, "%s%.*s", at ? ", " : "", n, shown ? shown : v);
        v += len + (v[len] == ',');
        at = MIN(at, size - 1);
    }
}

bool Ed_ObjModified(edObj_t const *o, w3ObjField_t const *f, uint32_t level) {
    objFile_t const *file = Ed_ObjFile(edoe.tab);
    return file && W3_ObjMod(W3_ObjRecord(file, o->id), f->id, level);
}

/* Whether the list shows a field for an object: its use* columns take the object's class. The version column does not
 * mark The Frozen Throne's fields, as 1.29.2's War3.mpq holds the same metadata with it (139 of UnitMetaData.slk's 267
 * rows are version 1, every row of DestructableMetaData.slk's and DoodadMetaData.slk's), so every field shows.
 * TODO: whether World Editor 1.29.2 hides some fields in a Reign of Chaos map is not compared. A value field of an
 * upgrade effect shows when the object's effect has that value (Ed_ObjEffectOf), which then names it. TODO: that World
 * Editor 1.29.2 hides the others is not compared; its displayName "Effect 1 - %s" has no name to take without one. */
bool Ed_ObjFieldFor(w3ObjKind_t kind, edObj_t const *o, w3ObjField_t const *f) {
    w3ObjData_t const *d = &edoe.data[kind];
    /* An ability's own fields (what its Data A to Data I are) and the fields it alone lacks, by its base. */
    if (!W3_ObjFieldFor(f, o->use) || !W3_ObjFieldOf(d, f, o->base)) return false;
    return !W3_ObjEffectField(d, f) || Ed_ObjEffectOf(kind, o, f);
}

bool Ed_ObjFieldShown(edObj_t const *o, w3ObjField_t const *f) { return Ed_ObjFieldFor(edoe.tab, o, f); }

/* Search and the window both need the actual upgrade effect name in place of the metadata's placeholder. */
cstring_t Ed_ObjBaseLabel(w3ObjKind_t k, edObj_t const *o, uint32_t field, char *out) {
    cstring_t label = edoe.labels[k][field];
    w3ObjEffect_t const *e = o ? Ed_ObjEffectOf(k, o, &edoe.data[k].fields[field]) : NULL;
    if (!e) return label;
    char named[ED_MAX_STRING];
    Ed_Resolve(Ed_Strings(), e->display ? e->display : "", named);
    Ed_ObjFill(out, ED_OBJ_LABEL + ED_MAX_STRING, label, named);
    return out;
}

/* A field of the chosen object as the list names it: its "Category - Name", an effect's value field with the effect's
 * own name in its "%s", a doodad's repeated field with its variation after it, an upgrade's leveled field with its
 * level before it ("Level 2 - Text - Name"). TODO: World Editor 1.29.2 puts the level's string and the label together
 * in its code; that order and the " - " between them are not compared. */
void Ed_ObjLabel(uint32_t field, uint32_t level, char *out, size_t size) {
    w3ObjData_t const *d = &edoe.data[edoe.tab];
    w3ObjField_t const *f = &d->fields[field];
    char var[ED_MAX_STRING], num[16], text[ED_OBJ_LABEL + ED_MAX_STRING];
    cstring_t label = Ed_ObjBaseLabel(edoe.tab, edoe.sel >= 0 ? &edoe.objs[edoe.sel] : NULL, field, text);
    snprintf(num, sizeof(num), "%u", level);
    if (W3_ObjLeveled(d, f)) {
        Ed_ObjFill(var, sizeof(var), edoe.text[edoe.tab][OK_LEVEL], num);
        snprintf(out, size, "%s - %s", var, label);
        return;
    }
    Ed_ObjFill(var, sizeof(var), edoe.shared[OT_DOODVAR], num);
    /* The 1.29.2 value begins with a space (" <Variation %d>"), which the INI reader trims: it goes back here. */
    snprintf(out, size, "%s%s%s", label, f->repeat && var[0] != ' ' ? " " : "", f->repeat ? var : "");
}

/* The level an object's naming field is read at: an upgrade's Name and EditorSuffix have a value per level, and the
 * first names it. */
static uint32_t Ed_ObjNameLevel(w3ObjKind_t kind, w3ObjField_t const *f) {
    return W3_ObjLeveled(&edoe.data[kind], f) ? 1 : 0;
}

/* An object's name as the tree and the palettes show it: its Name, a space and its EditorSuffix ("_" is none), each
 * as the map's object data or the tables give it; its id when it has no name, logged. */
static void Ed_ObjNameOf(w3ObjKind_t kind, edObj_t const *o, char *out, size_t size) {
    w3ObjField_t const *more = Ed_ObjNamed(kind, ED_OBJ_SUFFIX);
    char value[W3O_MAX_VALUE], text[ED_MAX_STRING], suffix[ED_MAX_STRING] = "";
    uint32_t const ml = more ? Ed_ObjNameLevel(kind, more) : 0;
    bool named = false;
    for (uint32_t i = 0; i < ED_OBJ_NAMES && !named; i++) {
        w3ObjField_t const *name = ed_obj_names[kind][i] ? Ed_ObjNamed(kind, ed_obj_names[kind][i]) : NULL;
        named = name && Ed_ObjValueOf(kind, o, name, Ed_ObjNameLevel(kind, name), value, sizeof(value)) && value[0];
    }
    if (named) Ed_ObjText(value, text, sizeof(text));
    else snprintf(text, sizeof(text), "%.4s", (char const *)&o->id),
         fprintf(stderr, "editor: the Object Editor's %.4s has no name\n", text);
    if (more && Ed_ObjValueOf(kind, o, more, ml, value, sizeof(value)) && value[0] && strcmp(value, ED_OBJ_EMPTY))
        Ed_ObjText(value, suffix, sizeof(suffix));
    snprintf(out, size, "%s%s%s", text, suffix[0] ? " " : "", suffix);
}

void Ed_ObjName(w3ObjKind_t kind, uint32_t id, uint32_t base, char *out, size_t size) {
    edObj_t const o = { .id = id, .base = base, .custom = id != base };
    Ed_ObjNameOf(kind, &o, out, size);
}

/* The W3O_USE_* class the metadata picks a unit's or an item's fields by. */
uint8_t Ed_ObjUse(w3UnitKind_t kind) {
    return kind == W3_UK_ITEM ? W3O_USE_ITEM : kind == W3_UK_BUILDING ? W3O_USE_BUILDING
         : kind == W3_UK_HERO ? W3O_USE_HERO : W3O_USE_UNIT;
}

/* An object's value of the field its class reads from a table column (a unit's and an item's Art are uico and iico),
 * as the field list holds it: the map's modification, a custom object's base's, else the tables'. What the editor
 * shows of an object outside the Object Editor (the Unit palette's icon) asks here, so both show the same. False, out
 * empty, when the metadata has no such field for the class or nothing gives it a value. */
bool Ed_ObjColumn(w3ObjKind_t kind, edObj_t const *o, cstring_t column, char *out, size_t size) {
    out[0] = '\0';
    FOR_EACH_ARRAY(w3ObjField_t, f, edoe.data[kind].fields)
        if (f->field && !strcmp(f->field, column) && W3_ObjFieldFor(f, o->use))
            return Ed_ObjValueOf(kind, o, f, Ed_ObjNameLevel(kind, f), out, size);
    return false;
}

/* ------------------------------------------------------------------------------------------------ the tree */

static int Ed_ObjOrder(void const *a, void const *b) {
    edObj_t const *x = a, *y = b;
    if (x->custom != y->custom) return x->custom - y->custom;
    FOR_LOOP(i, MIN(x->depth, y->depth)) if (x->at[i] != y->at[i]) return x->at[i] - y->at[i];
    if (x->depth != y->depth) return x->depth - y->depth;
    int const c = strcasecmp(x->name, y->name);
    return c ? c : (x->id > y->id) - (x->id < y->id);
}

static edObj_t *Ed_ObjPush(uint32_t id, uint32_t base, uint8_t use, uint8_t depth, uint8_t const *at) {
    edObj_t *o = &edoe.objs[ARRAY_COUNT(edoe.objs)++];
    *o = (edObj_t){ .id = id, .base = base, .custom = id != base, .use = use, .depth = depth };
    if (at) memcpy(o->at, at, depth);
    return o;
}

/* The standard objects of a kind no palette lists, the rows of its list table for the open map's edition that World
 * Editor lists (useInEditor), each under its race: the choice of the race field's type its row holds (one past the
 * choices for a race the type lacks); an ability or a buff then under its class (ed_obj_classes). An ability's
 * fields are picked by its hero and item columns (ed_obj_uses). TODO: World Editor 1.29.2's upgrade tree is its code's; that it groups by race, in this order, is not
 * compared. */
static void Ed_ObjListed(bool tft) {
    w3ObjData_t const *d = &edoe.data[edoe.tab];
    w3ObjField_t const *race = Ed_ObjNamed(edoe.tab, ED_OBJ_RACE);
    uint32_t first = 0, id;
    w3ObjEnum_t const *t = race ? Ed_ObjType(race->type, &first) : NULL;
    bool x = false, hidden = false;
    edObjClass_t const *cls = ed_obj_classes[edoe.tab];
    for (uint32_t i = 0; (id = W3_ObjListed(d, i, &x, &hidden)); i++) {
        char value[W3O_MAX_VALUE] = "";
        uint8_t at[ED_OBJ_LEVELS] = { t ? (uint8_t)ARRAY_COUNT(t->choices) : 0 };
        if ((x && !tft) || hidden) continue;
        if (race) W3_ObjBase(d, id, race, 0, value, sizeof(value));
        FOR_LOOP(c, t ? ARRAY_COUNT(t->choices) : 0) if (!strcmp(t->choices[c].data, value)) at[0] = (uint8_t)c;
        cstring_t const sort = W3_ObjSort(d, id);
        uint8_t use = w3_obj_kinds[edoe.tab].use ? W3O_USE_UNIT : 0;
        FOR_LOOP(c, ED_OBJ_CLASSES) if (sort && cls[c].sort && !strcasecmp(sort, cls[c].sort)) at[1] = (uint8_t)c;
        for (uint32_t u = sizeof(ed_obj_uses) / sizeof(*ed_obj_uses); use && u--;) {
            w3ObjField_t const *f = Ed_ObjNamed(edoe.tab, ed_obj_uses[u].field);
            if (f && W3_ObjBase(d, id, f, 0, value, sizeof(value)) && atoi(value)) use = ed_obj_uses[u].use;
        }
        Ed_ObjPush(id, id, use, cls[0].key ? 2 : 1, at);
    }
}

/* The tab's standard objects as the palettes list them for the open map (its edition): units under race, melee or
 * campaign and group, items under class, destructables and doodads under category. TODO: whether World Editor
 * 1.29.2's tree lists the objects the palettes hide (hiddenInEditor) and groups doodads by tileset is not compared. */
static void Ed_ObjStandard(bool tft) {
    w3PlaceTable_t const table = edoe.tab == W3O_DESTS ? W3_PLACE_DESTRUCTS : W3_PLACE_DOODADS;
    if (w3_obj_kinds[edoe.tab].list) return Ed_ObjListed(tft);
    FOR_EACH_ARRAY(edUnitObj_t, u, edu.objects) {
        bool const item = u->kind == W3_UK_ITEM;
        if (edoe.tab > W3O_ITEMS || u->base || u->kind == W3_UK_START || item != (edoe.tab == W3O_ITEMS) || !u->shown)
            continue;
        if (u->tft && !tft) continue;
        uint8_t const use = Ed_ObjUse(u->kind);
        uint8_t const at[ED_OBJ_LEVELS] = { item ? (uint8_t)u->cls : (uint8_t)u->race, (uint8_t)u->campaign,
                                            (uint8_t)u->group };
        Ed_ObjPush(u->b.value, u->b.value, use, item ? 1 : 3, at);
    }
    FOR_EACH_ARRAY(edObject_t, d, edd.objects) {
        uint8_t cat = (uint8_t)edd.num_cats;
        if (edoe.tab < W3O_DESTS || d->table != table || (d->row->version && !tft)) continue;
        FOR_LOOP(c, edd.num_cats)
            if (edd.cats[c].table == table && d->row->category && d->row->category[0] == (char)edd.cats[c].b.value)
                cat = (uint8_t)c;
        Ed_ObjPush(d->row->id, d->row->id, 0, 1, &cat);
    }
}

void Ed_ObjList(void) {
    objFile_t const *file = ed.doc.open ? Ed_ObjFile(edoe.tab) : NULL;
    uint32_t const keep = edoe.sel >= 0 && edoe.sel < (int32_t)ARRAY_COUNT(edoe.objs) ? edoe.objs[edoe.sel].id : 0;
    uint32_t n = ARRAY_COUNT(edu.objects) + ARRAY_COUNT(edd.objects) + (file ? ARRAY_COUNT(file->custom) : 0);
    bool tft, hidden;
    for (uint32_t i = 0; W3_ObjListed(&edoe.data[edoe.tab], i, &tft, &hidden); i++) n++;
    free(edoe.objs), edoe.objs = n ? malloc(n * sizeof(*edoe.objs)) : NULL, ARRAY_COUNT(edoe.objs) = 0, edoe.sel = -1;
    if (n && !edoe.objs) return (void)fprintf(stderr, "editor: out of memory for the Object Editor's %u objects\n", n);
    if (!ed.doc.open) return;
    Ed_ObjStandard(Ed_ObjTft());
    uint32_t const standard = ARRAY_COUNT(edoe.objs);
    for (objRecord_t const *r = file ? file->custom : NULL; file && r < file->custom + ARRAY_COUNT(file->custom); r++) {
        edObj_t const *base = NULL;
        FOR_LOOP(i, standard) if (edoe.objs[i].id == r->base) base = &edoe.objs[i];
        if (!base) fprintf(stderr, "editor: %s's custom %.4s is of %.4s, which the Object Editor does not list\n",
                           ed.doc.path, (char const *)&r->id, (char const *)&r->base);
        Ed_ObjPush(r->id, r->base, base ? base->use : (uint8_t)w3_obj_kinds[edoe.tab].use, base ? base->depth : 0,
                   base ? base->at : NULL);
    }
    FOR_EACH_ARRAY(edObj_t, o, edoe.objs) Ed_ObjNameOf(edoe.tab, o, o->name, sizeof(o->name));
    if (edoe.objs) qsort(edoe.objs, ARRAY_COUNT(edoe.objs), sizeof(*edoe.objs), Ed_ObjOrder);
    FOR_LOOP(i, ARRAY_COUNT(edoe.objs)) if (edoe.objs[i].id == keep) edoe.sel = (int32_t)i;
    if (edoe.sel < 0) edoe.field = -1;
}

/* A tree node's key: the root (custom or not), its depth and the path to it. */
/* A tree node's key: the tab (each tab's nodes open and close apart), the root, the depth and the levels above. */
uint32_t Ed_ObjKey(edObj_t const *o, uint32_t depth) {
    uint32_t key = (uint32_t)edoe.tab << 27 | (uint32_t)o->custom << 26 | depth << 24;
    FOR_LOOP(i, depth) key |= (uint32_t)o->at[i] << (16 - 8 * i);
    return key;
}

/* A node's name: the root's, a race's, Melee or Campaign, a group's, an item class's, a category's; for a kind with
 * a list table the race field's choice and below it the class's. */
void Ed_ObjNode(edObj_t const *o, uint32_t depth, char *out, size_t size) {
    uint32_t const at = depth ? o->at[depth - 1] : 0;
    w3ObjField_t const *race = w3_obj_kinds[edoe.tab].list ? Ed_ObjNamed(edoe.tab, ED_OBJ_RACE) : NULL;
    uint32_t first = 0;
    w3ObjEnum_t const *t = race ? Ed_ObjType(race->type, &first) : NULL;
    cstring_t text = !depth ? edoe.text[edoe.tab][o->custom ? OK_CUSTOM : OK_STANDARD]
                   : w3_obj_kinds[edoe.tab].list && depth > 1 ? edoe.classes[edoe.tab][MIN(at, ED_OBJ_CLASSES - 1)]
                   : w3_obj_kinds[edoe.tab].list ? (t && at < ARRAY_COUNT(t->choices) && first + at < edoe.num_choices
                                                    ? edoe.choices[first + at] : "?")
                   : edoe.tab == W3O_ITEMS ? edu.classes[MIN(at, ED_CLASSES - 1)]
                   : edoe.tab == W3O_UNITS && depth == 1 ? edu.races[MIN(at, ED_RACES - 1)]
                   : edoe.tab == W3O_UNITS && depth == 2 ? edu.text[at ? U_CAMPAIGN : U_MELEE]
                   : edoe.tab == W3O_UNITS ? edu.groups[MIN(at, ED_GROUPS - 1)]
                   : at < edd.num_cats ? edd.cats[at].b.text : "?";
    snprintf(out, size, "%s", text);
}

bool Ed_ObjIsOpen(uint32_t key) {
    FOR_LOOP(i, edoe.num_open) if (edoe.opened[i] == key) return true;
    return false;
}

/* A node opened or closed; opening one past ED_OBJ_MAX_OPEN closes the oldest, logged. */
void Ed_ObjToggle(uint32_t key, bool open) {
    FOR_LOOP(i, edoe.num_open) if (edoe.opened[i] == key) {
        if (!open) edoe.opened[i] = edoe.opened[--edoe.num_open];
        return;
    }
    if (!open) return;
    if (edoe.num_open == ED_OBJ_MAX_OPEN) {
        fprintf(stderr, "editor: the Object Editor has %d nodes open; the oldest closes\n", ED_OBJ_MAX_OPEN);
        memmove(edoe.opened, edoe.opened + 1, --edoe.num_open * sizeof(*edoe.opened));
    }
    edoe.opened[edoe.num_open++] = key;
}

/* An object chosen, the nodes above it opened. */
void Ed_ObjSelect(int32_t i) {
    edoe.sel = i, edoe.field = -1;
    FOR_LOOP(d, i >= 0 ? edoe.objs[i].depth + 1u : 0) Ed_ObjToggle(Ed_ObjKey(&edoe.objs[i], d), true);
}

void Ed_ObjOpen(void) {
    edoe.open = edoe.front = true;
    nk_window_show(ed.nk, "objects", NK_SHOWN);
    Ed_ObjList();
}

bool Ed_ObjCan(void) { return ed.doc.open && edoe.loaded; }

void Ed_ObjTab(w3ObjKind_t tab) {
    if (tab == edoe.tab) return;
    edoe.tab = tab, edoe.sel = edoe.field = -1;
    Ed_ObjList();
}

/* ------------------------------------------------------------------------------------------------ the edits */

/* A file of the document as bytes (none for a file the map lacks); false, logged, when it does not write. */
static bool Ed_ObjBytes(w3FileKind_t kind, void const *file, edBytes_t *out) {
    char err[160] = "";
    uint8_t *bytes = NULL;
    uint32_t size = 0;
    if (file && !W3_EncodeFile(kind, file, &bytes, &size, err, sizeof(err)))
        return Ed_Fail(S_ERROR_SYSTEM, W3_FileKindName(kind), "%s", err), false;
    out->bytes = bytes, ARRAY_COUNT(out->bytes) = size;
    return true;
}

static void *Ed_ObjDecode(w3FileKind_t kind, edBytes_t const *b) {
    char err[160] = "";
    void *file = W3_DecodeFile(kind, b->bytes, ARRAY_COUNT(b->bytes), &ed.doc.map.ctx, err, sizeof(err));
    if (!file) fprintf(stderr, "editor: %s as the Object Editor wrote it reads back wrong: %s\n", W3_FileKindName(kind),
                       err);
    return file;
}

/* The document's file takes work's contents (the old ones are freed with work), or the map takes work as a new file. */
static void Ed_ObjTake(cstring_t name, w3FileKind_t kind, void *work) {
    w3MapFile_t *doc = W3Map_Find(&ed.doc.map, name);
    union { objFile_t obj; wtsFile_t wts; } old;
    size_t const size = kind == W3F_WTS ? sizeof(wtsFile_t) : sizeof(objFile_t);
    if (doc && doc->data) memcpy(&old, doc->data, size), memcpy(doc->data, work, size), memcpy(work, &old, size);
    if (doc && doc->data) W3_FreeFile(kind, work);
    else if (!W3Map_AddData(&ed.doc.map, name, work))
        Ed_Fail(S_ERROR_SYSTEM, name, "out of memory for a new file"), W3_FreeFile(kind, work);
}

/* After the object data changed: the models resolve again, the Unit palette lists the custom objects, the tree too.
 * f: the one field whose value was set or reset (NULL: anything, an undo or redo, a new or deleted object). Only the
 * kind's model field changes a model (W3_MapModelRow) and only the name and suffix fields the tree's rows, so any
 * other field keeps both: measured on Twisted Meadows and a map with 400 custom units (debug build), every edit took
 * 20 to 37 ms for the list and then one frame of 70 to 127 ms loading the viewport's models again, a hitch at each
 * value changed (docs/editor/object-edit-cost.md). */
static void Ed_ObjChanged(w3ObjField_t const *f) {
    bool named = !f || Ed_ObjNamed(edoe.tab, ED_OBJ_SUFFIX) == f;
    FOR_LOOP(i, ED_OBJ_NAMES) named |= ed_obj_names[edoe.tab][i] && Ed_ObjNamed(edoe.tab, ed_obj_names[edoe.tab][i]) == f;
    if (!f || W3_ModelMod(f->id)) Ed_ModelsClose();
    Ed_UnitCustoms();
    if (named) Ed_ObjList();
}

/* One edit of the tab's object file and war3map.wts: fn changes copies of them, decoded from their bytes; when the
 * bytes then differ the document takes the copies and the history the edit, else nothing happened. A map that keeps
 * the kind's file as read cannot be edited (logged); one that keeps war3map.wts as read takes texts into the object
 * data (logged). */
static bool Ed_ObjEdit(edObjFn_t fn, edObjOp_t *op) {
    w3ObjKindInfo_t const *k = &w3_obj_kinds[edoe.tab];
    w3MapFile_t const *mf = W3Map_Find(&ed.doc.map, k->file), *mw = W3Map_Find(&ed.doc.map, "war3map.wts");
    struct edObjCmd *c = calloc(1, sizeof(*c));
    void *work[2] = { NULL, NULL };
    w3FileKind_t const kinds[2] = { k->codec, W3F_WTS };
    bool ok = c && (!mf || mf->data), same = true;
    if (mf && !mf->data) Ed_Fail(S_ERROR_SYSTEM, k->file, "kept as read: the Object Editor cannot change it");
    if (mw && !mw->data) fprintf(stderr, "editor: %s keeps war3map.wts as read: texts in %s\n", ed.doc.path, k->file);
    ok = ok && Ed_ObjBytes(k->codec, mf ? mf->data : NULL, &c->file[0][0]);
    ok = ok && Ed_ObjBytes(W3F_WTS, mw ? mw->data : NULL, &c->file[1][0]);
    if (ok) Ed_ObjUndoBefore(&(edObjUndo_t){ op->o, op->f, op->level, op->id, op->base, op->act });
    if (ok) c->kind = edoe.tab, work[0] = mf ? Ed_ObjDecode(k->codec, &c->file[0][0]) : W3_ObjNewFile(edoe.tab);
    if (ok && mw && mw->data) work[1] = Ed_ObjDecode(W3F_WTS, &c->file[1][0]);
    ok = ok && work[0] && (!mw || !mw->data || work[1]) && fn(work[0], work[1], op);
    FOR_LOOP(i, ok ? 2 : 0) {
        edBytes_t const *was = &c->file[i][0], *now = &c->file[i][1];
        ok = ok && Ed_ObjBytes(kinds[i], work[i], &c->file[i][1]);
        same &= ok && ARRAY_COUNT(now->bytes) == ARRAY_COUNT(was->bytes) &&
                !memcmp(now->bytes, was->bytes, ARRAY_COUNT(was->bytes));
    }
    if (!ok || same) {
        FOR_LOOP(i, 2) if (work[i]) W3_FreeFile(kinds[i], work[i]);
        return Ed_ObjFree(c), false;
    }
    if (work[1]) Ed_ObjTake("war3map.wts", W3F_WTS, work[1]);
    Ed_ObjTake(k->file, k->codec, work[0]);
    Ed_ObjUndoName(&(edObjUndo_t){ op->o, op->f, op->level, op->id, op->base, op->act }, c->name, sizeof(c->name));
    Ed_Push(&(edCmd_t){ .kind = CMD_OBJECTS, .rec.objs = c });
    Ed_ObjChanged(op->f);
    return true;
}

void Ed_ObjApply(struct edObjCmd const *c, bool forward) {
    w3ObjKindInfo_t const *k = &w3_obj_kinds[c->kind];
    FOR_LOOP(i, 2) {
        cstring_t const name = i ? "war3map.wts" : k->file;
        w3FileKind_t const kind = i ? W3F_WTS : k->codec;
        edBytes_t const *b = &c->file[i][forward];
        w3MapFile_t *doc = W3Map_Find(&ed.doc.map, name);
        void *file;
        if (IS_ARRAY_EMPTY(b->bytes) && doc && !i) W3Map_Remove(&ed.doc.map, doc);
        else if (!IS_ARRAY_EMPTY(b->bytes) && (file = Ed_ObjDecode(kind, b))) Ed_ObjTake(name, kind, file);
    }
    Ed_ObjChanged(NULL);
}

void Ed_ObjFree(struct edObjCmd *c) {
    if (!c) return;
    FOR_LOOP(i, 2) free(c->file[i][0].bytes), free(c->file[i][1].bytes);
    free(c);
}

static bool Ed_ObjOpSet(objFile_t *file, wtsFile_t *wts, edObjOp_t *op) {
    w3ObjValue_t v;
    w3ObjData_t const *d = &edoe.data[edoe.tab];
    if (op->f->store == OBJ_STRING) return W3_ObjSetText(file, d, op->o->id, op->f, op->level, op->text, wts);
    if (!W3_ObjParse(op->f->store, op->text, &v)) return false;
    return W3_ObjSet(file, d, op->o->id, op->f, op->level, &v);
}

static bool Ed_ObjOpReset(objFile_t *file, wtsFile_t *wts, edObjOp_t *op) {
    (void)wts;
    return W3_ObjReset(file, op->o->id, op->f->id, op->level);
}

/* A new custom object of op->base named op->text (as World Editor's dialog names it, through war3map.wts), or a paste
 * of op->from: its modifications copied from the document's file, each war3map.wts text given an entry of its own so
 * the two objects' texts stay apart. TODO: whether World Editor 1.29.2 shares the entries is not compared. */
static bool Ed_ObjOpNew(objFile_t *file, wtsFile_t *wts, edObjOp_t *op) {
    w3ObjData_t const *d = &edoe.data[edoe.tab];
    objFile_t const *doc = Ed_ObjFile(edoe.tab);
    objRecord_t const *from = op->from && doc ? W3_ObjRecord(doc, op->from) : NULL;
    w3ObjField_t const *name = Ed_ObjNamed(edoe.tab, ed_obj_names[edoe.tab][0]);
    cstring_t why;
    /* An id the dialog chose (op->id set) is checked against the file the edit works on; else World Editor's next. */
    if (op->id && !Ed_ObjNewIdFree(file, op->base, op->id, &why))
        return Ed_Fail(S_ERROR_SYSTEM, "", "%.4s: %s", (char const *)&op->id, why), false;
    if (!op->id && !(op->id = W3_ObjNewId(file, d, op->base))) return Ed_Fail(S_ERROR_SYSTEM, "", "no new id is free"), false;
    if (!W3_ObjAdd(file, op->base, op->id, from)) return false;
    objRecord_t *r = W3_ObjRecord(file, op->id);
    FOR_LOOP(i, from ? ARRAY_COUNT(r->sets[0].mods) : 0) {
        objMod_t *m = &r->sets[0].mods[i];
        char *text;
        if (m->type != OBJ_STRING || W3_TrigStr(wts, m->value.s) < 0) continue;
        if (!(text = strdup(W3_TextOf(wts, m->value.s)))) return false;
        free(m->value.s), m->value.s = NULL;
        bool const ok = W3_SetText(&m->value.s, wts, text);
        free(text);
        if (!ok) return false;
    }
    /* A paste names its copy as the copied object is named, by the copied modifications or the base's own name: of a
     * standard object without modifications there is no record to copy (from NULL) and no name to set. */
    return op->from || !name || W3_ObjSetText(file, d, op->id, name, Ed_ObjNameLevel(edoe.tab, name), op->text, wts);
}

static bool Ed_ObjOpDelete(objFile_t *file, wtsFile_t *wts, edObjOp_t *op) {
    (void)wts;
    if (op->o->custom) return W3_ObjRemove(file, op->o->id);
    objRecord_t *r = W3_ObjRecord(file, op->o->id);
    for (; r && !IS_ARRAY_EMPTY(r->sets) && ARRAY_COUNT(r->sets[0].mods); r = W3_ObjRecord(file, op->o->id))
        W3_ObjReset(file, op->o->id, r->sets[0].mods[0].id, r->sets[0].mods[0].level);
    return true;
}

/* A field takes a text: a number within the metadata's minVal and maxVal (a limit that is no number, such as TTName,
 * is World Editor's own length and not applied; an upgrade effect's value within the effect's own limits, as
 * UpgradeEffectMetaData gives them), a bool 0 or 1, any other the text. False when a number field's text
 * is no number (logged). TODO: whether World Editor 1.29.2 clamps or refuses a number past a limit is not compared;
 * the editor clamps, and its value dialog shows the clamped number first. */
bool Ed_ObjSetField(edObj_t const *o, w3ObjField_t const *f, uint32_t level, cstring_t text) {
    return Ed_ObjSet(o, f, level, text, false);
}

/* A number field's limits as the metadata writes them, lim[0] its minVal and lim[1] its maxVal (an upgrade effect's
 * value: the effect's own), NULL for one that is empty or no number. False for a text field and for a number without
 * either. */
bool Ed_ObjLimits(edObj_t const *o, w3ObjField_t const *f, cstring_t lim[2]) {
    w3ObjEffect_t const *e = Ed_ObjEffectOf(edoe.tab, o, f);
    cstring_t const raw[2] = { e ? e->minv : f->minv, e ? e->maxv : f->maxv };
    FOR_LOOP(i, 2) {
        char *end = NULL;
        if (raw[i] && *raw[i]) strtod(raw[i], &end);
        lim[i] = f->store != OBJ_STRING && end && !*end ? raw[i] : NULL;
    }
    return lim[0] || lim[1];
}

/* A number field's text as the number the field takes into out: within its limits, or as typed with free; whether it
 * was a number at all and whether a limit cut it. The value dialog shows a cut number before it is taken
 * (ed_object_ui.c). */
edObjFit_t Ed_ObjWithin(edObj_t const *o, w3ObjField_t const *f, cstring_t text, bool free, char out[ED_OBJ_NUM]) {
    w3ObjValue_t v;
    cstring_t lim[2];
    if (!W3_ObjParse(f->store, text, &v)) return FIT_NAN;
    double const typed = f->store == OBJ_INT ? v.v.i : (double)v.v.f;
    double x = typed;
    Ed_ObjLimits(o, f, lim);
    if (!free && lim[0]) x = MAX(x, strtod(lim[0], NULL));
    if (!free && lim[1]) x = MIN(x, strtod(lim[1], NULL));
    if (f->store == OBJ_INT) snprintf(out, ED_OBJ_NUM, "%d", (int32_t)x);
    else snprintf(out, ED_OBJ_NUM, "%.9g", x);
    return x != typed ? FIT_CUT : FIT_OK;
}

/* Ed_ObjSetField, or with free the unbounded edit World Editor makes with Shift held: the number as typed, past the
 * limits and below zero. TODO: World Editor 1.29.2 takes a negative real only with its Preferences' "Allow negative
 * real values in the Object Editor" set; the editor has no Preferences dialog yet, and its unbounded edit takes one. */
bool Ed_ObjSet(edObj_t const *o, w3ObjField_t const *f, uint32_t level, cstring_t text, bool free) {
    char num[ED_OBJ_NUM];
    edObjOp_t op = { .o = o, .f = f, .level = level, .text = text };
    if (f->store != OBJ_STRING) {
        if (Ed_ObjWithin(o, f, text, free, num) == FIT_NAN) {
            fprintf(stderr, "editor: %.4s takes a number, not %s\n", (char const *)&f->id, text);
            return false;
        }
        op.text = num;
    }
    return Ed_ObjEdit(Ed_ObjOpSet, &op);
}

bool Ed_ObjResetField(edObj_t const *o, w3ObjField_t const *f, uint32_t level) {
    edObjOp_t op = { .o = o, .f = f, .level = level };
    return Ed_ObjModified(o, f, level) && Ed_ObjEdit(Ed_ObjOpReset, &op);
}

/* The new object chosen in the tree. */
static bool Ed_ObjChoose(uint32_t id) {
    FOR_LOOP(i, ARRAY_COUNT(edoe.objs)) if (edoe.objs[i].id == id) Ed_ObjSelect((int32_t)i);
    return true;
}

bool Ed_ObjNew(uint32_t base, cstring_t name, uint32_t id) {
    edObjOp_t op = { .base = base, .text = name, .id = id, .act = OK_NEW };
    return Ed_ObjEdit(Ed_ObjOpNew, &op) && Ed_ObjChoose(op.id);
}

bool Ed_ObjPaste(void) {
    edObj_t const *o = NULL;
    FOR_EACH_ARRAY(edObj_t, it, edoe.objs) if (it->id == edoe.copied) o = it;
    edObjOp_t op = { .base = o ? o->base : 0, .from = edoe.copied, .act = OK_PASTE };
    return o && edoe.copy_kind == edoe.tab && Ed_ObjEdit(Ed_ObjOpNew, &op) && Ed_ObjChoose(op.id);
}

bool Ed_ObjDelete(void) {
    edObjOp_t op = { .o = edoe.sel >= 0 ? &edoe.objs[edoe.sel] : NULL, .act = OK_DELETE };
    return op.o && op.o->custom && Ed_ObjEdit(Ed_ObjOpDelete, &op);
}

/* Reset Selected: a standard object's modifications all removed, a custom object's too (it keeps its id and base).
 * TODO: whether World Editor 1.29.2 keeps a reset custom object's name is not compared. */
bool Ed_ObjResetObject(void) {
    edObjOp_t op = { .o = edoe.sel >= 0 ? &edoe.objs[edoe.sel] : NULL, .act = OK_RESETSEL };
    objFile_t const *file = Ed_ObjFile(edoe.tab);
    objRecord_t const *r = op.o && file ? W3_ObjRecord(file, op.o->id) : NULL;
    if (!r || IS_ARRAY_EMPTY(r->sets) || !ARRAY_COUNT(r->sets[0].mods)) return false;
    op.o = &(edObj_t){ .id = op.o->id, .base = op.o->base, .custom = false };
    return Ed_ObjEdit(Ed_ObjOpDelete, &op);
}
