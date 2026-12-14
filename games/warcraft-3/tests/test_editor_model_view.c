/*
 * test_editor_model_view.c - a model turning in a window (games/warcraft-3/editor/ed_model_view.c,
 * docs/editor/import-preview.md): the Import Manager's preview of a model and the model picker's. On the pathing map
 * of each edition a dropped model is chosen in the Import Manager; its preview is a marker image, and the view
 * ed_gl.c renders in the marker's place draws one entity, the model by its path in the archive. The Footman's model
 * field (umdl) set to the import's .mdl opens the picker, which previews the .mdx the engine reads; a value that names
 * no file says the model does not load.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_dropfile.h"
#include "games/warcraft-3/editor/ed_model_view.h"
#include "games/warcraft-3/editor/ed_object.h"

#define TM_MODEL "war3mapImported\\TmKnight.mdx"
#define TM_HXFT MAKEFOURCC('h', 'X', 'f', 't') /* the pathing fixture's Footman */
#define TM_UMDL MAKEFOURCC('u', 'm', 'd', 'l') /* a unit's model, type model */

static struct {
    cstring_t expansion;
    char tag;
    cstring_t map;
} const tm_editions[] = {
    { "0", 'R', TE_PATHING },
    { "1", 'X', TE_PATHING_TFT },
};

static uint32_t tm_ed;
static PATHSTR tm_disk;

/* The marker the frame drew for a view, rendered as ed_gl.c renders it: true when that drew the model alone. */
static bool TM_Rendered(void) {
    FOR_LOOP(i, te.num_images) {
        if (!Ed_ModelViewMarker((uint32_t)te.images[i].id)) continue;
        uint32_t const renders = te.renders;
        Ed_ModelViewRender((uint32_t)te.images[i].id, te.images[i].rect);
        T_EQ(te.renders, renders + 1);
        T_EQ(te.num_ents, 1u);
        return te.num_ents == 1 && !strcmp(TE_ModelName(te.ents[0].model), TM_MODEL);
    }
    return false;
}

static void TM_Step(void) {
    switch (te.stage) {
    case 0:
        if (!ed.doc.open) break;
        Ed_DropFiles((cstring_t[]){ tm_disk }, 1), te.wait = 1, te.stage++;
        break;
    case 1:
        if (!TE_Find("TmKnight.mdx")) break; /* the Import Manager with the dropped model chosen */
        T_ASSERT(TM_Rendered());
        Ed_ObjOpen(), te.wait = 1, te.stage++;
        break;
    case 2: {
        FOR_LOOP(i, ARRAY_COUNT(edoe.objs)) if (!edoe.objs[i].custom && edoe.objs[i].id == TM_HXFT) Ed_ObjSelect((int32_t)i);
        w3ObjField_t const *f = W3_ObjField(&edoe.data[edoe.tab], TM_UMDL);
        T_ASSERT(edoe.sel >= 0 && f && Ed_ObjSet(&edoe.objs[edoe.sel], f, 0, "war3mapImported\\TmKnight.mdl", true));
        T_ASSERT(Ed_ObjEditField(TM_UMDL, 0)); /* the picker: a model field */
        te.wait = 1, te.stage++;
        break;
    }
    case 3:
        T_ASSERT(TM_Rendered()); /* the .mdl as the .mdx the engine reads */
        snprintf(edoe.value, sizeof(edoe.value), "%s", "Units\\Test\\Nothing.mdl");
        te.wait = 1, te.stage++;
        break;
    case 4:
        T_ASSERT(TE_Find("This model does not load."));
        TE_Key(SDLK_ESCAPE, 0), Ed_ObjClose(), te.wait = 1, te.stage++;
        break;
    case 5: TE_Close(), te.stage++; break;
    case 6: {
        char no[ED_MAX_STRING];
        if (TE_Click(TE_Tagged("Nein-#", tm_editions[tm_ed].tag, no, sizeof(no)))) te.stage++;
        break;
    }
    }
}

TEST(editor_model_view, previews_turn_the_model_in_the_import_manager_and_the_picker) {
    snprintf(tm_disk, sizeof(tm_disk), "%s", Test_TempPath("TmKnight.mdx"));
    FILE *f = fopen(tm_disk, "wb");
    T_NOT_NULL(f);
    if (f) fputs("not a model, only the bytes the import holds", f), fclose(f);
    FOR_LOOP(e, sizeof(tm_editions) / sizeof(*tm_editions)) {
        TE_Begin(TM_Step);
        Cvar_Set("fs_expansion", tm_editions[e].expansion);
        tm_ed = e;
        TE_Run(tm_editions[e].map);
        T_EQ(te.stage, 7u);
    }
    Cvar_Set("fs_expansion", "0");
    remove(tm_disk);
}
