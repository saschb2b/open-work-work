/*
 * ed_object_find.c - finding an object and a field in World Editor's Object Editor (ed_object_find.h,
 * docs/editor/object-find.md). View > Display Values As Raw Data (WESTRING_MENU_OE_TOGGLERAWDATA) shows each object
 * of the tree and of the new object dialog with its id, each field with the id its modification has in the object
 * file (unam, uhpm ...) and each value as the file or the tables hold it. Edit > Find (WESTRING_MENU_OE_FIND) asks for
 * a text in WorldEditLayout.txt's [FindDialog] and chooses the first object of the tab whose row holds it; Find Next
 * and Find Previous go on from the chosen one. World Editor 1.29.2's data has this one Find for the Object Editor (one
 * dialog section, one set of menu strings): its field list has no search of its own, and neither has this one.
 * ed_state names the tab, the chosen object and field and the field's value, so a script reads ids instead of rows.
 */
/* strcasestr is a GNU extension that glibc declares only under _GNU_SOURCE. Ubuntu 22.04's left it undeclared, and
 * the implicit int declaration cut the pointer it returns; common/shared.h supplies it on Windows. */
#define _GNU_SOURCE
#include "ed_object_find.h"
#include "ed_object_names.h"

#define ED_OBJ_STATE_KEY 32 // bytes; one of ed_state's keys with a number or an id after it (" oe_level=4294967295")

/* ed_state's names for the tabs: identifiers, as its palette names are, not World Editor's texts. */
static cstring_t const ed_obj_tabs[W3O_KINDS] = {
    [W3O_UNITS] = "units",
    [W3O_ITEMS] = "items",
    [W3O_DESTS] = "destructables",
    [W3O_DOODADS] = "doodads",
    [W3O_ABILITIES] = "abilities",
    [W3O_BUFFS] = "buffs",
    [W3O_UPGRADES] = "upgrades",
};

/* An object as the tree and the new object dialog show it: its name, or in raw data its id (a custom object's with
 * its base's after a colon) and its name in brackets. TODO: World Editor 1.29.2 puts these together in its code; the
 * forms "hfoo (Footman)" and "h000:hfoo (Guard)" are not compared with it running. */
void Ed_ObjRowText(edObj_t const *o, char *out, size_t size) {
    if (!edoe.raw) snprintf(out, size, "%s", o->name);
    else if (o->custom) snprintf(out, size, "%.4s:%.4s (%s)", (char const *)&o->id, (char const *)&o->base, o->name);
    else snprintf(out, size, "%.4s (%s)", (char const *)&o->id, o->name);
}

/* A field as the list names it: World Editor's label (Ed_ObjLabel), in raw data after the field's id. TODO: the form
 * "uhpm (Stats - Hit Points)" is not compared with World Editor 1.29.2 running. */
void Ed_ObjFieldText(uint32_t field, uint32_t level, char *out, size_t size) {
    char label[3 * ED_MAX_STRING];
    Ed_ObjLabel(field, level, label, sizeof(label));
    if (edoe.raw) snprintf(out, size, "%.4s (%s)", (char const *)&edoe.data[edoe.tab].fields[field].id, label);
    else snprintf(out, size, "%s", label);
}

/* A field's value as the list shows it: World Editor's text for it (Ed_ObjShown), object ids by their objects' names
 * (ed_object_names.c), in raw data the value as stored: a choice's data, a bool's 0 or 1, a WESTRING_ key, the ids (a
 * war3map.wts reference shows its text in both). */
void Ed_ObjValueText(w3ObjField_t const *f, cstring_t value, char *out, size_t size) {
    if (edoe.raw) snprintf(out, size, "%s", value);
    else if (!Ed_ObjIdsShown(f, value, out, size)) Ed_ObjShown(f, value, out, size);
}

void Ed_ObjToggleRaw(void) { edoe.raw = !edoe.raw; }
bool Ed_ObjIsRaw(void) { return edoe.raw; }

/* Whether an object's row holds Find's text, in either case unless the dialog's box is ticked. TODO: only ASCII
 * letters lose their case (an "Ä" does not find an "ä"); World Editor 1.29.2 is not compared. */
static bool Ed_ObjFinds(edObj_t const *o) {
    char row[2 * ED_MAX_STRING + 16];
    Ed_ObjRowText(o, row, sizeof(row));
    return (edoe.find_case ? strstr(row, edoe.find) : strcasestr(row, edoe.find)) != NULL;
}

/* The first object from index from on, step by step around the tab's objects in the tree's order, that holds Find's
 * text: chosen, the nodes above it opened and the tree scrolled to it. With none the choice stays. */
static void Ed_ObjFindFrom(int32_t from, int32_t step) {
    int32_t const n = (int32_t)ARRAY_COUNT(edoe.objs);
    FOR_LOOP(k, edoe.find[0] ? (uint32_t)n : 0) {
        int32_t const i = ((from + step * (int32_t)k) % n + n) % n;
        if (!Ed_ObjFinds(&edoe.objs[i])) continue;
        Ed_ObjSelect(i);
        Ed_ObjReveal();
        return;
    }
}

void Ed_ObjFindNext(void) { Ed_ObjFindFrom(edoe.sel + 1, 1); }
void Ed_ObjFindPrev(void) { Ed_ObjFindFrom(edoe.sel - 1, -1); }
bool Ed_ObjCanFind(void) { return ARRAY_COUNT(edoe.objs) > 0; }
bool Ed_ObjCanFindAgain(void) { return ARRAY_COUNT(edoe.objs) > 0 && edoe.find[0]; }

void Ed_ObjFindOpen(void) {
    snprintf(edoe.value, sizeof(edoe.value), "%s", edoe.find);
    edoe.dialog = OD_FIND, ed.dialog = DLG_OBJECT, edoe.focus = true;
}

/* The Find dialog ([FindDialog]): World Editor's label, the text, the case box where CaseSensCheck_Pos puts it (the
 * section gives it no size: it runs to the text field's right edge, a label high), OK and Cancel. OK, or Enter,
 * keeps the text and the box for Find Next and chooses the first object from the top that holds the text. */
void Ed_ObjFindDialog(void) {
    struct nk_context *nk = ed.nk;
    edRect_t const *dlg = &ed.parts[PART_FD_DLG], *lab = &ed.parts[PART_FD_LABEL], *edit = &ed.parts[PART_FD_EDIT];
    edRect_t const *box = &ed.parts[PART_FD_CASE];
    float const w = (float)dlg->w, h = (float)dlg->h;
    bool const shown = Ed_DialogBegin("objfind", edoe.shared[OT_FINDTITLE], w, h);
    if (shown) {
        nk_bool cased = edoe.find_case;
        Ed_Put((float)lab->x, (float)lab->y, (float)lab->w, (float)lab->h);
        nk_label(nk, edoe.shared[OT_FINDLABEL], NK_TEXT_LEFT);
        /* Enter is OK wherever the keyboard is: a click on the case box takes it from the field. */
        bool const enter = Ed_ObjTextField((float)edit->x, (float)edit->y, (float)edit->w, (float)edit->h) ||
                           nk_input_is_key_pressed(&nk->input, NK_KEY_ENTER);
        Ed_Put((float)box->x, (float)box->y, (float)(edit->x + edit->w - box->x), (float)ed.lay[LAY_LABEL].height);
        nk_checkbox_label(nk, edoe.shared[OT_FINDCASE], &cased);
        edoe.find_case = cased;
        int const hit = Ed_Buttons(w, h, (edString_t[]){ S_OK, S_CANCEL }, 2);
        if (hit == 0 || enter) {
            /* A name is at most a string long: a longer text is cut there and finds nothing longer. */
            snprintf(edoe.find, sizeof(edoe.find), "%.*s", (int)sizeof(edoe.find) - 1, edoe.value);
            Ed_ObjClose();
            Ed_ObjFindFrom(0, 1);
        } else if (hit == 1) Ed_ObjClose();
    }
    Ed_DialogEnd(shown);
}

/* ed_state's keys while the window is open (docs/editor/scripted-control.md), the line's last: oe the tab, oe_raw the
 * view, oe_object the chosen object's id, oe_field the chosen field's id, oe_level its level or variation when it has
 * one, oe_value its value as stored, in quotes (a control character as a space, so the line stays one line). */
size_t Ed_ObjState(char *out, size_t size) {
    edObj_t const *o = edoe.sel >= 0 ? &edoe.objs[edoe.sel] : NULL;
    w3ObjField_t const *f = o && edoe.field >= 0 ? &edoe.data[edoe.tab].fields[edoe.field] : NULL;
    char value[W3O_MAX_VALUE] = "", level[ED_OBJ_STATE_KEY] = "", field[W3O_MAX_VALUE + 2 * ED_OBJ_STATE_KEY];
    if (!edoe.open) return 0;
    if (f) Ed_ObjValue(o, f, edoe.level, value, sizeof(value));
    for (char *c = value; *c; c++) if ((unsigned char)*c < ' ') *c = ' ';
    if (f && edoe.level) snprintf(level, sizeof(level), " oe_level=%u", edoe.level);
    if (f) snprintf(field, sizeof(field), " oe_field=%.4s%s oe_value=\"%s\"", (char const *)&f->id, level, value);
    else snprintf(field, sizeof(field), " oe_field=none");
    cstring_t const id = o ? (char const *)&o->id : "none";
    return (size_t)snprintf(out, size, " oe=%s oe_raw=%d oe_object=%.4s%s", ed_obj_tabs[edoe.tab], edoe.raw, id, field);
}
