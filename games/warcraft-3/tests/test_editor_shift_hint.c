/*
 * test_editor_shift_hint.c - the line beside a refused placement ghost (docs/editor/placement-ghost.md,
 * games/warcraft-3/editor/ed_ghost.c): it is the editor's own OWWSTRING_PLACE_SHIFT, read from
 * UI\OpenWorkWorkEditStrings.txt as the editor ships it; while Shift is held it and the model's red go and the
 * footprint stays; where the placement is fine there is none. On the pathing maps of both editions, with doodad 0
 * XTst's wall moved so that war3map.wpm holds it, the footman hXft and the flyer hXsp.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_doodad.h"
#include "games/warcraft-3/editor/ed_unit.h"

#define TS_STAGES 5 // the stage the step leaves

static struct {
    cstring_t expansion, map, saved;
} const ts_editions[] = {
    { "0", TE_PATHING, "Maps\\Scripted\\Hint.w3m" },
    { "1", TE_PATHING_TFT, "Maps\\Scripted\\Hint.w3x" },
};
static float const ts_wall[2] = { 64, -64 }, ts_on[2] = { 80, -48 };
static struct {
    char hint[256];
    uint32_t edition, fills;
} ts;

/* The hint as the shipped file has it: the rest of the key's line. */
static void TS_ReadHint(void) {
    void *buf = NULL;
    int const size = FS_ReadFileQ3("UI\\OpenWorkWorkEditStrings.txt", &buf);
    cstring_t const key = "OWWSTRING_PLACE_SHIFT=";
    T_ASSERT(size > 0);
    if (size <= 0) return;
    char *text = malloc((size_t)size + 1);
    memcpy(text, buf, (size_t)size), text[size] = '\0';
    FS_FreeFile(buf);
    char const *at = strstr(text, key);
    T_ASSERT(at != NULL);
    if (at) snprintf(ts.hint, sizeof(ts.hint), "%.*s", (int)strcspn(at + strlen(key), "\r\n"), at + strlen(key));
    free(text);
}

static bool TS_Choose(cstring_t id) {
    edd.object = edu.object = -1, edu.owner = 0;
    FOR_EACH_ARRAY(edUnitObj_t, o, edu.objects) if (o->b.value == FS_SLKKey(id)) edu.object = (int32_t)(o - edu.objects);
    te.wait = 1;
    return edu.object >= 0;
}

static bool TS_Red(void) {
    renderEntity_t const *e = te.num_ents ? &te.ents[te.num_ents - 1] : NULL;
    return e && e->tint_valid && e->tint.r > 2 * e->tint.g;
}

static void TS_Step(void) {
    struct nk_vec2 p;
    switch (te.stage) {
    case 0:
        if (!ed.doc.open || !Ed_Project(ts_on[0], ts_on[1], 0, &p)) break;
        ts.fills = te.fills;
        TS_ReadHint();
        T_ASSERT(strlen(ts.hint) > 8 && !TE_Find(ts.hint));
        Ed_Move(LAYER_DOODADS, 0, Ed_Pos(LAYER_DOODADS, 0), ts_wall);
        T_ASSERT(TS_Choose("hXft"));
        TE_Move(p.x, p.y), te.stage++;
        break;
    case 1: /* refused: red, its cell, and the line that says how to place it all the same */
        T_ASSERT(TS_Red() && te.fills == ts.fills + 1);
        T_ASSERT(TE_Find(ts.hint) != NULL);
        SDL_SetModState(KMOD_LSHIFT), te.wait = 1, te.stage++;
        break;
    case 2: /* Shift held: the click will place, so no red and no line; the cell in the way still shows */
        T_ASSERT(!TS_Red() && te.fills == ts.fills + 1);
        T_ASSERT(!TE_Find(ts.hint));
        SDL_SetModState(KMOD_NONE), te.wait = 1, te.stage++;
        break;
    case 3:
        T_ASSERT(TS_Red() && TE_Find(ts.hint));
        T_ASSERT(TS_Choose("hXsp"));
        te.stage++;
        break;
    case 4: /* the flyer goes there: nothing to say */
        T_ASSERT(!TS_Red() && te.fills == ts.fills && !TE_Find(ts.hint));
        edu.object = -1;
        TE_RemoveSaved(ts_editions[ts.edition].saved);
        T_ASSERT(Ed_SaveAs(ts_editions[ts.edition].saved));
        TE_Key(SDLK_q, KMOD_LCTRL), te.stage++; /* saved: it quits without a question */
        break;
    }
}

TEST(editor, a_refused_ghost_says_that_shift_places_it) {
    FOR_LOOP(e, sizeof(ts_editions) / sizeof(*ts_editions)) {
        ts.edition = e;
        TE_Begin(TS_Step);
        Cvar_Set("fs_expansion", ts_editions[e].expansion);
        TE_Run(ts_editions[e].map);
        T_EQ(te.stage, (uint32_t)TS_STAGES);
    }
    Cvar_Set("fs_expansion", "0");
}
