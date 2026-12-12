/*
 * ed_object_undo.c - the name an Object Editor edit has in the Edit menu's Undo and Redo (ed_object_undo.h,
 * docs/editor/object-filter.md). World Editor's strings have no undo name for an Object Editor edit, and every one was
 * "Object Editor": after a few edits nobody knew what Undo would take back. The name says the object, the field
 * without its category and the value before and after, as the list shows them; the forms are the editor's own
 * strings (OWWSTRING_OE_UNDO_FIELD, _OBJECT). NotoSans, the editor's font, has no arrow glyph, so the shipped form
 * writes "->".
 */
#include "ed_object_undo.h"
#include "ed_object_filter.h"
#include "ed_object_find.h"
#include <string.h>

#define ED_OBJ_UNDO_ARGS 4   // "%s" a name's form fills at most: object, field, old value, new value
#define ED_OBJ_UNDO_VALUE 40 // bytes of a value a name keeps: a tooltip runs to hundreds, the menu is 320 pixels wide

/* Ed_ObjUndoBefore's: the field's value and the object's name before the edit. */
static char ed_obj_was[ED_OBJ_UNDO_VALUE + 4], ed_obj_who[2 * ED_MAX_STRING];

/* A form with each "%s" in turn replaced by the next of n texts; a form is data, never a format of the C library. */
static void Ed_ObjFillAll(char *out, size_t size, cstring_t fmt, cstring_t const *args, uint32_t n) {
    size_t at = 0;
    uint32_t next = 0;
    out[0] = '\0';
    for (cstring_t p = fmt; *p && at + 1 < size;) {
        cstring_t const s = next < n ? strstr(p, "%s") : NULL;
        size_t const len = s ? (size_t)(s - p) : strlen(p);
        at += (size_t)snprintf(out + at, size - at, "%.*s%s", (int)len, p, s ? args[next++] : "");
        p += len + (s ? 2 : 0), at = MIN(at, size - 1);
    }
}

/* A field's value as the list shows it, cut at ED_OBJ_UNDO_VALUE bytes (not inside a character) with "..." after. */
static void Ed_ObjUndoValue(edObj_t const *o, w3ObjField_t const *f, uint32_t level, char *out, size_t size) {
    char value[W3O_MAX_VALUE], shown[W3O_MAX_VALUE];
    size_t n;
    if (!Ed_ObjValue(o, f, level, value, sizeof(value))) value[0] = '\0';
    Ed_ObjValueText(f, value, shown, sizeof(shown));
    if ((n = strlen(shown)) <= ED_OBJ_UNDO_VALUE) return (void)snprintf(out, size, "%s", shown);
    for (n = ED_OBJ_UNDO_VALUE; n && ((unsigned char)shown[n] & 0xC0) == 0x80; n--) {}
    snprintf(out, size, "%.*s...", (int)n, shown);
}

/* A field as the list names it without its category ("Gold Cost", "Level 2 - Damage"): the label's first part, the
 * category and " - " (edoe.named), taken out where it stands. A field the tab's metadata does not list (Ed_ObjSetField
 * takes any id, as the map's file holds any) is named by its id, as raw data shows it. */
static void Ed_ObjUndoField(w3ObjField_t const *f, uint32_t level, char *out, size_t size) {
    w3ObjField_t const *known = W3_ObjField(&edoe.data[edoe.tab], f->id);
    uint32_t const i = known ? (uint32_t)(known - edoe.data[edoe.tab].fields) : 0;
    char label[3 * ED_MAX_STRING], cat[ED_OBJ_LABEL];
    if (!known) return (void)snprintf(out, size, "%.4s", (char const *)&f->id);
    Ed_ObjLabel(i, level, label, sizeof(label));
    snprintf(cat, sizeof(cat), "%.*s", edoe.named[edoe.tab] ? (int)edoe.named[edoe.tab][i] : 0, edoe.labels[edoe.tab][i]);
    char *at = cat[0] ? strstr(label, cat) : NULL;
    if (at) memmove(at, at + strlen(cat), strlen(at + strlen(cat)) + 1);
    snprintf(out, size, "%s", label);
}

void Ed_ObjUndoBefore(edObjUndo_t const *u) {
    ed_obj_was[0] = ed_obj_who[0] = '\0';
    if (u->o) Ed_ObjName(edoe.tab, u->o->id, u->o->base, ed_obj_who, sizeof(ed_obj_who));
    if (u->o && u->f) Ed_ObjUndoValue(u->o, u->f, u->level, ed_obj_was, sizeof(ed_obj_was));
}

/* A whole object's edit is its Edit menu item ("New Custom Unit..." without its dots) and the object's name, the one
 * it had (Delete) or the one it has now (New, Paste). */
void Ed_ObjUndoName(edObjUndo_t const *u, char *out, size_t size) {
    char field[3 * ED_MAX_STRING], now[ED_OBJ_UNDO_VALUE + 4], act[ED_MAX_STRING];
    if (u->o && u->f) {
        Ed_ObjUndoField(u->f, u->level, field, sizeof(field));
        Ed_ObjUndoValue(u->o, u->f, u->level, now, sizeof(now));
        cstring_t const args[ED_OBJ_UNDO_ARGS] = { ed_obj_who, field, ed_obj_was, now };
        return Ed_ObjFillAll(out, size, Ed_ObjFilterText(OF_UNDO_FIELD), args, ED_OBJ_UNDO_ARGS);
    }
    if (!u->o && u->id) Ed_ObjName(edoe.tab, u->id, u->base, ed_obj_who, sizeof(ed_obj_who));
    snprintf(act, sizeof(act), "%s", edoe.text[edoe.tab][u->act]);
    for (size_t n = strlen(act); n && (act[n - 1] == '.' || act[n - 1] == ' '); n--) act[n - 1] = '\0';
    Ed_ObjFillAll(out, size, Ed_ObjFilterText(OF_UNDO_OBJECT), (cstring_t[]){ act, ed_obj_who }, 2);
}
