/*
 * test_editor_objpick.c - the Object Editor's asset picker (games/warcraft-3/editor/ed_object_pick.c,
 * docs/editor/asset-picker.md) with test_editor.h's hand, in each edition on the pathing map. A dropped icon becomes
 * the map's import; Modify Field on the Footman hXft's icon (uico) opens the picker under World Editor's Choose Icon,
 * on the game data's tab, which lists [ExtraIcons]' row by its string and the fixture's two command buttons as
 * pictures; the filter "arch" keeps the archer alone, a click puts its path into the field, the Imported tab lists the
 * dropped icon, OK sets it as one edit and Undo takes it back. The models' list holds [ExtraModels]' row with the
 * tables' end and the game data's models. The fixture's strings and rows differ per edition and from retail's.
 */
#include <stdio.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_object.h"
#include "games/warcraft-3/editor/ed_object_pick.h"
#include "games/warcraft-3/editor/ed_dropfile.h"

#define TP_TEXTS 8                                      /* texts of the running edition one assertion holds at once */
#define TP_HXFT MAKEFOURCC('h', 'X', 'f', 't')          /* the fixture's Footman */
#define TP_UICO MAKEFOURCC('u', 'i', 'c', 'o')          /* a unit's icon, type icon */
#define TP_ARCHER "ReplaceableTextures\\CommandButtons\\BTNTestArcher.blp" /* game data (wc3fixturegen pathtex) */
#define TP_DROPPED "war3mapImported\\BTNDropArcher.blp" /* the dropped icon in the map */

static struct {
    cstring_t expansion;
    char tag;
    cstring_t map;
} const tp_editions[] = {
    { "0", 'R', TE_PATHING },
    { "1", 'X', TE_PATHING_TFT },
};

static uint32_t tp_ed;
static PATHSTR tp_disk; /* the icon dropped from disk */
static char tp_was[W3O_MAX_VALUE]; /* the Footman's icon before the edit */

static cstring_t TP_T(cstring_t text) {
    static char out[TP_TEXTS][ED_MAX_STRING];
    static uint32_t next;
    return TE_Tagged(text, tp_editions[tp_ed].tag, out[next++ % TP_TEXTS], ED_MAX_STRING);
}

static w3ObjField_t const *TP_Icon(void) { return W3_ObjField(&edoe.data[edoe.tab], TP_UICO); }

/* The chosen object's icon as the Object Editor holds it. */
static cstring_t TP_Value(void) {
    static char value[W3O_MAX_VALUE];
    return Ed_ObjValue(&edoe.objs[edoe.sel], TP_Icon(), 0, value, sizeof(value)) ? value : "";
}

static bool TP_Loaded(cstring_t name) {
    FOR_LOOP(i, te.num_textures) if (!strcmp(te.textures[i], name)) return true;
    return false;
}

/* Whether the list of a type's tab holds path, named name (NULL: any name). */
static bool TP_Lists(cstring_t type, bool imported, cstring_t path, cstring_t name) {
    FOR_LOOP(i, Ed_PickList(type, imported, "")) if (!strcmp(Ed_PickPath(i), path) && (!name || !strcmp(Ed_PickName(i), name))) return true;
    return false;
}

static void TP_Step(void) {
    switch (te.stage) {
    case 0:
        if (!ed.doc.open) break;
        Ed_DropFiles((cstring_t[]){ tp_disk }, 1);
        Ed_ObjOpen(), te.wait = 1, te.stage++;
        break;
    case 1:
        FOR_LOOP(i, ARRAY_COUNT(edoe.objs)) if (!edoe.objs[i].custom && edoe.objs[i].id == TP_HXFT) Ed_ObjSelect((int32_t)i);
        T_ASSERT(edoe.sel >= 0 && TP_Icon() && Ed_PickTakes(TP_Icon()->type));
        snprintf(tp_was, sizeof(tp_was), "%s", TP_Value());
        T_ASSERT(Ed_ObjEditField(TP_UICO, 0));
        te.wait = 1, te.stage++;
        break;
    case 2:
        if (!TE_Find(TP_T("Symbol wählen-#"))) break;
        T_ASSERT(edoe.dialog == OD_FIELD);
        T_ASSERT(TE_Find("BTNTestKnight") && TE_Find("BTNTestArcher") && TE_Find(TP_T("Startposition-#")));
        T_NULL(TE_Find("BTNDropArcher")); /* the game data's tab first: the value is the game's */
        T_ASSERT(TP_Loaded(TP_ARCHER)); /* drawn as its picture */
        TE_Type("arch"), te.wait = 1, te.stage++;
        break;
    case 3:
        T_STREQ(edoe.value, tp_was); /* typing went into the filter, not the path */
        T_ASSERT(TE_Find("BTNTestArcher"));
        T_NULL(TE_Find("BTNTestKnight"));
        T_NULL(TE_Find(TP_T("Startposition-#")));
        if (TE_Click("BTNTestArcher")) te.wait = 1, te.stage++;
        break;
    case 4:
        T_STREQ(edoe.value, TP_ARCHER);
        if (TE_Click(TP_T("Geholte-#"))) te.wait = 1, te.stage++;
        break;
    case 5:
        T_NULL(TE_Find("BTNTestArcher"));
        if (TE_Click("BTNDropArcher")) te.wait = 1, te.stage++;
        break;
    case 6:
        T_STREQ(edoe.value, TP_DROPPED);
        if (TE_Click(TP_T("OK-#"))) te.wait = 1, te.stage++;
        break;
    case 7:
        T_EQ(ed.dialog, DLG_NONE);
        T_STREQ(TP_Value(), TP_DROPPED);
        T_EQ(ed.doc.done, 2u); /* the drop and the field */
        TE_Key(SDLK_z, KMOD_CTRL), te.wait = 1, te.stage++;
        break;
    case 8:
        T_STREQ(TP_Value(), tp_was);
        TE_Close(), te.stage++;
        break;
    case 9: if (TE_Click(TP_T("Nein-#"))) te.stage++; break;
    }
}

TEST(editor_objpick, the_icon_picker_lists_filters_and_sets_the_field) {
    snprintf(tp_disk, sizeof(tp_disk), "%s", Test_TempPath("BTNDropArcher.blp"));
    FILE *f = fopen(tp_disk, "wb");
    T_NOT_NULL(f);
    if (f) fputs("not a texture, only the bytes the import holds", f), fclose(f);
    FOR_LOOP(e, sizeof(tp_editions) / sizeof(*tp_editions)) {
        TE_Begin(TP_Step);
        Cvar_Set("fs_expansion", tp_editions[e].expansion);
        tp_ed = e;
        TE_Run(tp_editions[e].map);
        T_EQ(te.stage, 10u);
    }
    Cvar_Set("fs_expansion", "0");
    remove(tp_disk);
}

TEST(editor_objpick, the_model_list_holds_world_editors_extras_and_the_game_models) {
    FOR_LOOP(e, sizeof(tp_editions) / sizeof(*tp_editions)) {
        char path[MAX_PATHLEN];
        TE_Begin(NULL);
        Cvar_Set("fs_expansion", tp_editions[e].expansion);
        tp_ed = e;
        editorExport_t const ex = GetEditorAPI(&te_import);
        T_ASSERT(ex.Init(tp_editions[e].map));
        T_ASSERT(Ed_PickTakes("model") && !Ed_PickTakes("string")); /* modelList and soundLabel: test_editor_listpick.c */
        snprintf(path, sizeof(path), "Objects\\Test\\StartLocation-%c.mdl", tp_editions[e].tag);
        T_ASSERT(TP_Lists("model", false, path, TP_T("Startposition-#")));
        T_ASSERT(TP_Lists("model", false, "Units\\Test\\Footman.mdl", NULL)); /* the game's .mdx, as the tables name it */
        T_ASSERT(Ed_PickList("model", false, "footman") >= 1);
        T_STREQ(Ed_PickPath(0), "Units\\Test\\Footman.mdl");
        T_EQ(Ed_PickList("model", true, ""), 0u); /* the map imports no model */
        ex.Shutdown();
    }
    Cvar_Set("fs_expansion", "0");
}
