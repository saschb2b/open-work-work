/*
 * test_editor_import_uses.c - what uses an imported file (games/warcraft-3/common/w3_imports.c's W3_ImportUsers) and
 * the Import Manager's Find Uses (games/warcraft-3/editor/ed_import_uses.c, docs/editor/import-uses.md). On the
 * generated launch map the count takes the object data's text fields (a model's .mdl and a model without an end name
 * the imported .mdx, an element of a comma list counts) and the script's string literals (not a comment, its line)
 * besides the sounds. On the pathing map of each edition the Footman hXft's icon (uico) set to a dropped icon and a
 * script line naming it are two Console rows after the head; a click on the object's row opens the Object Editor on
 * the Footman with its icon's picker up.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_console.h"
#include "games/warcraft-3/editor/ed_dropfile.h"
#include "games/warcraft-3/editor/ed_import_uses.h"
#include "games/warcraft-3/editor/ed_object.h"

#define TU_HXFT MAKEFOURCC('h', 'X', 'f', 't') /* the pathing fixture's Footman */
#define TU_UICO MAKEFOURCC('u', 'i', 'c', 'o') /* a unit's icon, type icon */
#define TU_UMDL MAKEFOURCC('u', 'm', 'd', 'l') /* a unit's model; the fixture's metadata lacks it, the count needs none */
#define TU_AART MAKEFOURCC('a', 'a', 'r', 't') /* an ability's icons, a comma list */
#define TU_ICON "war3mapImported\\BTNTuHero.blp"
#define TU_MODEL "war3mapImported\\TuHero.mdx"

static struct {
    cstring_t expansion;
    char tag;
    cstring_t map;
} const tu_editions[] = {
    { "0", 'R', TE_PATHING },
    { "1", 'X', TE_PATHING_TFT },
};

static uint32_t tu_ed;

static PATHSTR tu_disk;   /* the icon dropped from disk */
static char tu_row[2 * ED_MAX_STRING + ED_OBJ_LABEL + 2]; /* the object's row as the Console shows it: a name and a
                                                           * label, as wide as both can be */

/* A text modification of base (a custom object id, 0: the standard base changed) in an object file of the map. */
static void TU_Mod(w3MapDoc_t *doc, cstring_t file, uint32_t base, uint32_t id, uint32_t field, cstring_t value) {
    w3MapFile_t *f = W3Map_Find(doc, file);
    objFile_t *obj = f ? f->data : calloc(1, sizeof(*obj));
    if (!f) obj->version = 2, f = W3Map_AddData(doc, file, obj);
    T_NOT_NULL(f);
    objRecord_t **list = id ? &obj->custom : &obj->original;
    uint32_t *count = id ? &ARRAY_COUNT(obj->custom) : &ARRAY_COUNT(obj->original);
    *list = realloc(*list, (*count + 1) * sizeof(**list));
    objSet_t *set = calloc(1, sizeof(*set));
    set->mods = calloc(1, sizeof(*set->mods)), ARRAY_COUNT(set->mods) = 1;
    set->mods[0] = (objMod_t){ .id = field, .type = OBJ_STRING, .value.s = strdup(value) };
    (*list)[(*count)++] = (objRecord_t){ .base = base, .id = id, .sets = set, .sets_count = 1 };
}

/* The map's war3map.j as text. */
static void TU_Script(w3MapDoc_t *doc, cstring_t text) {
    w3MapFile_t *f = W3Map_Find(doc, "war3map.j");
    if (!f) f = W3Map_AddData(doc, "war3map.j", calloc(1, sizeof(blobFile_t)));
    blobFile_t *blob = f ? f->data : NULL;
    T_NOT_NULL(blob);
    if (!blob) return;
    free(blob->bytes);
    blob->bytes = (uint8_t *)strdup(text), ARRAY_COUNT(blob->bytes) = (uint32_t)strlen(text);
}

static w3ImportUse_t tu_uses[8];
static uint32_t tu_count;
static void TU_Collect(w3ImportUse_t const *use, void *user) {
    (void)user;
    if (tu_count < 8) tu_uses[tu_count] = *use;
    tu_count++;
}

TEST(editor_import_uses, objects_and_the_script_count_as_uses) {
    TE_Begin(NULL);
    editorExport_t const ex = GetEditorAPI(&te_import);
    T_ASSERT(ex.Init("Maps\\Launch-generated.w3m"));
    w3MapDoc_t *doc = &ed.doc.map;
    T_EQ(W3_ImportAdd(doc, "TuHero.mdx", false, (uint8_t const *)"model", 5), W3_IMP_OK);
    T_EQ(W3_ImportUses(doc, TU_MODEL), 0u);
    TU_Mod(doc, "war3map.w3u", MAKEFOURCC('h', 'f', 'o', 'o'), 0, TU_UMDL, "war3mapImported/tuhero.mdl"); /* tables' end */
    TU_Mod(doc, "war3map.w3u", MAKEFOURCC('h', 'f', 'o', 'o'), MAKEFOURCC('h', '0', '0', '0'), TU_UMDL, "war3mapImported\\TuHero");
    TU_Mod(doc, "war3map.w3a", MAKEFOURCC('A', 'H', 'b', 'z'), MAKEFOURCC('A', '0', '0', '0'), TU_AART, "a.blp,war3mapImported\\TuHero.mdx");
    TU_Mod(doc, "war3map.w3u", MAKEFOURCC('h', 'k', 'n', 'i'), 0, TU_UMDL, "war3mapImported\\TuHeroes.mdl"); /* another */
    TU_Script(doc, "function main takes nothing returns nothing\n"
                   "// \"war3mapImported\\\\TuHero.mdx\" in a comment\n"
                   "call AddSpecialEffect(\"war3mapImported\\\\TuHero.mdx\", 0, 0)\n"
                   "endfunction\n");
    tu_count = 0;
    T_EQ(W3_ImportUsers(doc, TU_MODEL, TU_Collect, NULL), 4u);
    T_EQ(tu_count, 4u);
    T_EQ(tu_uses[0].kind, W3_USE_OBJECT);
    T_EQ(tu_uses[0].at, (uint32_t)W3O_UNITS);
    T_EQ(tu_uses[0].obj, MAKEFOURCC('h', 'f', 'o', 'o'));
    T_EQ(tu_uses[0].field, TU_UMDL);
    T_EQ(tu_uses[1].obj, MAKEFOURCC('h', '0', '0', '0'));
    T_EQ(tu_uses[1].base, MAKEFOURCC('h', 'f', 'o', 'o'));
    T_EQ(tu_uses[2].at, (uint32_t)W3O_ABILITIES);
    T_EQ(tu_uses[2].obj, MAKEFOURCC('A', '0', '0', '0'));
    T_EQ(tu_uses[3].kind, W3_USE_SCRIPT);
    T_EQ(tu_uses[3].at, 3u); /* the call's line, not the comment's */
    /* an imported .mdl is named by its own path alone: the .mdx values, the bare one and the script do not name it */
    T_EQ(W3_ImportUses(doc, "war3mapImported\\TuHero.mdl"), 1u);
    ex.Shutdown();
}

static void TU_Step(void) {
    switch (te.stage) {
    case 0:
        if (!ed.doc.open) break;
        Ed_DropFiles((cstring_t[]){ tu_disk }, 1);
        Ed_ObjOpen(), te.wait = 1, te.stage++;
        break;
    case 1: {
        FOR_LOOP(i, ARRAY_COUNT(edoe.objs)) if (!edoe.objs[i].custom && edoe.objs[i].id == TU_HXFT) Ed_ObjSelect((int32_t)i);
        w3ObjField_t const *f = W3_ObjField(&edoe.data[edoe.tab], TU_UICO);
        T_ASSERT(edoe.sel >= 0 && f && Ed_ObjSet(&edoe.objs[edoe.sel], f, 0, TU_ICON, true));
        TU_Script(&ed.doc.map, "function main takes nothing returns nothing\ncall Preload(\"" "war3mapImported\\\\BTNTuHero.blp\")\nendfunction\n");
        char name[2 * ED_MAX_STRING];
        Ed_ObjName(W3O_UNITS, TU_HXFT, TU_HXFT, name, sizeof(name));
        snprintf(tu_row, sizeof(tu_row), "%s: %s", name, edoe.labels[W3O_UNITS][f - edoe.data[W3O_UNITS].fields]);
        Ed_ObjClose(), edoe.sel = -1;
        T_EQ(Ed_ImportFindUses(TU_ICON), 2u);
        uint32_t const n = Ed_ConsoleCount();
        T_ASSERT(n >= 3);
        if (n >= 3) {
            T_STREQ(Ed_ConsoleText(n - 3), tu_row);
            T_STREQ(Ed_ConsoleText(n - 2), "The map script, line 2");
            T_STREQ(Ed_ConsoleText(n - 1), TU_ICON " is used 2 times."); /* last: the drawer's top row */
        }
        te.wait = 1, te.stage++;
        break;
    }
    case 2:
        if (TE_Click(tu_row)) te.wait = 1, te.stage++;
        break;
    case 3:
        T_ASSERT(edoe.open && edoe.sel >= 0 && edoe.objs[edoe.sel].id == TU_HXFT);
        T_EQ(edoe.dialog, OD_FIELD);
        T_ASSERT(edoe.field >= 0 && edoe.data[edoe.tab].fields[edoe.field].id == TU_UICO);
        T_STREQ(edoe.value, TU_ICON);
        TE_Key(SDLK_ESCAPE, 0), te.wait = 1, te.stage++;
        break;
    case 4: TE_Close(), te.stage++; break;
    case 5: {
        char no[ED_MAX_STRING];
        if (TE_Click(TE_Tagged("Nein-#", tu_editions[tu_ed].tag, no, sizeof(no)))) te.stage++;
        break;
    }
    }
}

TEST(editor_import_uses, find_uses_lists_rows_that_open_the_object) {
    snprintf(tu_disk, sizeof(tu_disk), "%s", Test_TempPath("BTNTuHero.blp"));
    FILE *f = fopen(tu_disk, "wb");
    T_NOT_NULL(f);
    if (f) fputs("not a texture, only the bytes the import holds", f), fclose(f);
    FOR_LOOP(e, sizeof(tu_editions) / sizeof(*tu_editions)) {
        TE_Begin(TU_Step);
        Cvar_Set("fs_expansion", tu_editions[e].expansion);
        tu_ed = e;
        TE_Run(tu_editions[e].map);
        T_EQ(te.stage, 6u);
    }
    Cvar_Set("fs_expansion", "0");
    remove(tu_disk);
}
