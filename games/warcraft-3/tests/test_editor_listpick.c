/*
 * test_editor_listpick.c - the asset picker's sound labels and model lists (games/warcraft-3/editor/ed_object_pick.c,
 * docs/editor/asset-picker.md) with test_editor.h's hand, in each edition on the pathing map. [ExtraIcons] and
 * [ExtraModels] list a row of The Frozen Throne (version 1) only in that edition. Modify Field on the Footman hXft's
 * Movement Sound (umsl, soundLabel) opens Choose Sound on the labels of the fixture's UI\SoundInfo tables, with Play
 * and Stop where the tabs are: "drain" keeps DrainLoop alone, Play plays its file in its folder, OK sets the label.
 * Its Special Art (uspa, modelList) opens Choose Model, where a click adds a model to the list's end and a second
 * click takes it away, leaving no comma at either end; each OK is one edit and Undo takes the last back.
 */
#include <stdio.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_object.h"
#include "games/warcraft-3/editor/ed_object_pick.h"
#include "games/warcraft-3/editor/ed_sound.h"

#define TL_TEXTS 8                             /* texts of the running edition one assertion holds at once */
#define TL_HXFT MAKEFOURCC('h', 'X', 'f', 't') /* the fixture's Footman */
#define TL_UMSL MAKEFOURCC('u', 'm', 's', 'l') /* a unit's Movement Sound, type soundLabel */
#define TL_USPA MAKEFOURCC('u', 's', 'p', 'a') /* a unit's Special Art, type modelList */
#define TL_FOOTMAN "Units\\Test\\Footman.mdl"  /* the game data's model, as the tables name it */

extern PATHSTR test_sound_played; /* test_editor_sound.c's stand-in mixer */

static struct {
    cstring_t expansion;
    char tag;
    cstring_t map;
} const tl_editions[] = {
    { "0", 'R', TE_PATHING },
    { "1", 'X', TE_PATHING_TFT },
};

static uint32_t tl_ed;
static char tl_start[MAX_PATHLEN]; /* the edition's [ExtraModels] row 00, with the tables' end */

static cstring_t TL_T(cstring_t text) {
    static char out[TL_TEXTS][ED_MAX_STRING];
    static uint32_t next;
    return TE_Tagged(text, tl_editions[tl_ed].tag, out[next++ % TL_TEXTS], ED_MAX_STRING);
}

/* The chosen object's value of a field as the Object Editor holds it. */
static cstring_t TL_Value(uint32_t id) {
    static char value[W3O_MAX_VALUE];
    w3ObjField_t const *f = W3_ObjField(&edoe.data[edoe.tab], id);
    return f && Ed_ObjValue(&edoe.objs[edoe.sel], f, 0, value, sizeof(value)) ? value : "";
}

/* Whether the list of a type's tab holds path. */
static bool TL_Lists(cstring_t type, bool imported, cstring_t path) {
    FOR_LOOP(i, Ed_PickList(type, imported, "")) if (!strcmp(Ed_PickPath(i), path)) return true;
    return false;
}

/* A click on a list's row: the first text drawn with the label, where TE_Click takes the last, which is the path field
 * under the list once the value names the row's entry. */
static bool TL_ClickRow(cstring_t label) {
    FOR_LOOP(i, te.num_texts) {
        struct nk_rect const r = te.texts[i].rect;
        if (strcmp(te.texts[i].text, label)) continue;
        TE_Down(r.x + r.w / 2, r.y + r.h / 2), te.release = true;
        return true;
    }
    return false;
}

TEST(editor_listpick, the_extras_list_the_rows_of_their_game_version) {
    FOR_LOOP(e, sizeof(tl_editions) / sizeof(*tl_editions)) {
        char icon[MAX_PATHLEN], model[MAX_PATHLEN];
        TE_Begin(NULL);
        Cvar_Set("fs_expansion", tl_editions[e].expansion);
        tl_ed = e;
        editorExport_t const ex = GetEditorAPI(&te_import);
        T_ASSERT(ex.Init(tl_editions[e].map));
        snprintf(icon, sizeof(icon), "ReplaceableTextures\\WorldEditUI\\TestTft-%c.blp", tl_editions[e].tag);
        snprintf(model, sizeof(model), "Objects\\Test\\TftOnly-%c.mdl", tl_editions[e].tag);
        T_EQ(TL_Lists("icon", false, icon), e == 1); /* version 1: The Frozen Throne's alone */
        T_EQ(TL_Lists("model", false, model), e == 1);
        T_EQ(TL_Lists("modelList", false, model), e == 1); /* a model list shows the models' list */
        snprintf(icon, sizeof(icon), "ReplaceableTextures\\WorldEditUI\\TestStart-%c.blp", tl_editions[e].tag);
        T_ASSERT(TL_Lists("icon", false, icon)); /* version 0: both editions */
        T_ASSERT(Ed_PickTakes("soundLabel") && Ed_PickTakes("modelList"));
        T_ASSERT(TL_Lists("soundLabel", false, "HumanGlueScreenLoop") && TL_Lists("soundLabel", false, "TestAbilitySound"));
        T_EQ(Ed_PickList("soundLabel", true, ""), 0u); /* a label names no file of the map */
        ex.Shutdown();
    }
    Cvar_Set("fs_expansion", "0");
}

static void TL_Step(void) {
    switch (te.stage) {
    case 0:
        if (!ed.doc.open) break;
        Ed_ObjOpen(), te.wait = 1, te.stage++;
        break;
    case 1:
        FOR_LOOP(i, ARRAY_COUNT(edoe.objs)) if (!edoe.objs[i].custom && edoe.objs[i].id == TL_HXFT) Ed_ObjSelect((int32_t)i);
        T_ASSERT(edoe.sel >= 0 && Ed_ObjEditField(TL_UMSL, 0));
        te.wait = 1, te.stage++;
        break;
    case 2:
        if (!TE_Find("Choose Sound")) break;
        T_ASSERT(TE_Find("HumanGlueScreenLoop") && TE_Find("DrainLoop") && TE_Find(edsn.text[SK_PLAY]));
        T_NULL(TE_Find(TL_T("Geholte-#"))); /* no Imported tab */
        TE_Type("drain"), te.wait = 1, te.stage++;
        break;
    case 3:
        T_NULL(TE_Find("HumanGlueScreenLoop"));
        if (TE_Click("DrainLoop")) te.wait = 1, te.stage++;
        break;
    case 4:
        T_STREQ(edoe.value, "DrainLoop");
        test_sound_played[0] = '\0';
        if (TE_Click(edsn.text[SK_PLAY])) te.wait = 1, te.stage++;
        break;
    case 5:
        T_STREQ(test_sound_played, "TestUI\\Sounds\\LifeDrain.wav"); /* its first file in its folder */
        if (TE_Click(TL_T("OK-#"))) te.wait = 1, te.stage++;
        break;
    case 6:
        T_STREQ(TL_Value(TL_UMSL), "DrainLoop");
        T_STREQ(TL_Value(TL_USPA), "");
        T_ASSERT(Ed_ObjEditField(TL_USPA, 0));
        te.wait = 1, te.stage++;
        break;
    case 7:
        if (!TE_Find(TL_T("Modell wählen-#"))) break;
        TE_Type("footman"), te.wait = 1, te.stage++;
        break;
    case 8:
        if (TL_ClickRow(TL_FOOTMAN)) te.wait = 1, te.stage++;
        break;
    case 9:
        T_STREQ(edoe.value, TL_FOOTMAN); /* a click adds to the empty list */
        if (TL_ClickRow(TL_FOOTMAN)) te.wait = 1, te.stage++;
        break;
    case 10:
        T_STREQ(edoe.value, ""); /* a second click takes it away */
        if (TL_ClickRow(TL_FOOTMAN)) te.wait = 1, te.stage++;
        break;
    case 11:
        if (TE_Click(TL_T("OK-#"))) te.wait = 1, te.stage++;
        break;
    case 12:
        T_STREQ(TL_Value(TL_USPA), TL_FOOTMAN);
        T_ASSERT(Ed_ObjEditField(TL_USPA, 0)); /* again: the filter takes the keyboard again */
        te.wait = 1, te.stage++;
        break;
    case 13:
        if (!TE_Find(TL_T("Modell wählen-#"))) break;
        TE_Type("startl"), te.wait = 1, te.stage++;
        break;
    case 14:
        if (TL_ClickRow(tl_start)) te.wait = 1, te.stage++;
        break;
    case 15: {
        char both[2 * MAX_PATHLEN];
        snprintf(both, sizeof(both), "%s,%s", TL_FOOTMAN, tl_start);
        T_STREQ(edoe.value, both); /* to the list's end */
        if (TL_ClickRow(tl_start)) te.wait = 1, te.stage++;
        break;
    }
    case 16:
        T_STREQ(edoe.value, TL_FOOTMAN); /* the last entry leaves no comma */
        snprintf(edoe.value, sizeof(edoe.value), "%s,%s", tl_start, TL_FOOTMAN);
        if (TL_ClickRow(tl_start)) te.wait = 1, te.stage++;
        break;
    case 17:
        T_STREQ(edoe.value, TL_FOOTMAN); /* nor does the first */
        if (TL_ClickRow(tl_start)) te.wait = 1, te.stage++;
        break;
    case 18:
        if (TE_Click(TL_T("OK-#"))) te.wait = 1, te.stage++;
        break;
    case 19: {
        char both[2 * MAX_PATHLEN];
        snprintf(both, sizeof(both), "%s,%s", TL_FOOTMAN, tl_start);
        T_EQ(ed.dialog, DLG_NONE);
        T_STREQ(TL_Value(TL_USPA), both);
        T_EQ(ed.doc.done, 3u); /* the label and the list twice */
        TE_Key(SDLK_z, KMOD_CTRL), te.wait = 1, te.stage++;
        break;
    }
    case 20:
        T_STREQ(TL_Value(TL_USPA), TL_FOOTMAN);
        TE_Close(), te.stage++;
        break;
    case 21: if (TE_Click(TL_T("Nein-#"))) te.stage++; break;
    }
}

TEST(editor_listpick, sound_labels_and_model_lists_pick_in_the_object_editor) {
    FOR_LOOP(e, sizeof(tl_editions) / sizeof(*tl_editions)) {
        TE_Begin(TL_Step);
        Cvar_Set("fs_expansion", tl_editions[e].expansion);
        tl_ed = e;
        snprintf(tl_start, sizeof(tl_start), "Objects\\Test\\StartLocation-%c.mdl", tl_editions[e].tag);
        TE_Run(tl_editions[e].map);
        T_EQ(te.stage, 22u);
    }
    Cvar_Set("fs_expansion", "0");
}
