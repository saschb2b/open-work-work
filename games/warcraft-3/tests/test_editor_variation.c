/*
 * test_editor_variation.c - the Doodad palette's placing options (docs/editor/palette-variation.md,
 * games/warcraft-3/editor/ed_variation.c): Place Random Variation with its list of variations, and Random Scale,
 * under World Editor's texts. On the pathing maps of both editions (tools/wc3fixturegen.py), whose tables differ:
 * XNon has 3 variations in Reign of Chaos and 2 in The Frozen Throne and draws its scale from 0.5 to 0.6 around a
 * default of 1; the destructable XBar has 4 and 6 and draws from 0.9 to 1.1 and from 1.2 to 1.4; XTst has 2 and 5.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_doodad.h"
#include "games/warcraft-3/editor/ed_variation.h"

#define TV_STAGES 9 // the stage the step leaves
#define TV_DRAWS 12 // placements of one object: enough that a random variation of 3 would not be the same 12 times

static struct {
    cstring_t expansion, map, saved;
    char letter;       /* the suffix of every fixture string */
    uint32_t non, tst; /* numVar of XNon and XTst */
    float bar;         /* XBar with Random Scale off: 1, kept inside its bounds */
} const tv_editions[] = {
    { "0", TE_PATHING, "Maps\\Scripted\\Variation.w3m", 'R', 3, 2, 1 },
    { "1", TE_PATHING_TFT, "Maps\\Scripted\\Variation.w3x", 'X', 2, 5, 1.2f },
};
#define TV_E (&tv_editions[tv.edition])

static struct {
    uint32_t edition, count;
} tv;

/* A variation's name as the list shows it: the fixture's WESTRING_DEVAL_VAR. */
static cstring_t TV_Var(uint32_t var) {
    static char buf[4][ED_MAX_STRING];
    static uint32_t n;
    char *s = buf[n++ & 3];
    snprintf(s, sizeof(buf[0]), "Spielart %u-%c", var, tv_editions[tv.edition].letter);
    return s;
}

static cstring_t TV_S(cstring_t text) {
    static char buf[4][ED_MAX_STRING];
    static uint32_t n;
    return TE_Tagged(text, tv_editions[tv.edition].letter, buf[n++ & 3], sizeof(buf[0]));
}

static uint32_t TV_Count(void) { return ARRAY_COUNT(Ed_List(LAYER_DOODADS)->recs); }
static dooDoodad_t const *TV_Rec(uint32_t i) { return &((dooDoodad_t const *)Ed_List(LAYER_DOODADS)->recs)[i]; }
static w3PlaceRow_t const *TV_Row(void) { return edd.objects[edd.object].row; }

/* TV_DRAWS placements of the chosen object in a row east of x; the first one's index. */
static uint32_t TV_Place(float y) {
    uint32_t const first = TV_Count();
    FOR_LOOP(i, TV_DRAWS) T_ASSERT(Ed_PlaceAt(-400 + 24.0f * i, y));
    T_EQ(TV_Count(), first + TV_DRAWS);
    return first;
}

/* The scale a row places at with Random Scale off: its default, 1 where it has none, inside its bounds. */
static float TV_Own(w3PlaceRow_t const *row) {
    float const own = row->defScale > 0 ? row->defScale : 1;
    return MIN(MAX(own, row->minScale), row->maxScale);
}

/* The saved map's last placement is XTst's of the last stage, variation and scale as placed. */
static void TV_CheckSaved(dooDoodad_t const *want) {
    uint32_t size = 0;
    uint8_t *saved = TE_ReadSaved(tv_editions[tv.edition].saved, &size);
    w3MapDoc_t doc;
    char err[160] = "";
    T_ASSERT(saved && W3Map_Open(&doc, saved, size, err, sizeof(err)));
    if (!saved) return;
    W3Map_Decode(&doc);
    w3MapFile_t const *df = W3Map_Find(&doc, "war3map.doo");
    dooFile_t const *doo = df ? df->data : NULL;
    T_ASSERT(doo && ARRAY_COUNT(doo->doodads) == TV_Count());
    if (doo && ARRAY_COUNT(doo->doodads) == TV_Count()) {
        dooDoodad_t const *d = &doo->doodads[TV_Count() - 1];
        T_ASSERT(d->id == want->id && d->variation == want->variation && d->scale[0] == want->scale[0]);
    }
    W3Map_Free(&doc);
    free(saved);
}

/* The palette shows both options on, under World Editor's texts, the list greyed. With Place Random Variation
 * clicked off the list offers XNon's three variations; the third chosen, every click places it, at a drawn scale.
 * With Random Scale off too they stand at the object's own scale. The destructable XBar keeps the chosen variation
 * and stands at 1; XTst, with two variations, takes its last. The preview under the pointer is the placement. */
static void TV_Step(void) {
    switch (te.stage) {
    case 0:
        if (!ed.doc.open) break;
        T_ASSERT(edv.random_var && edv.random_scl && edv.var == 0);
        T_ASSERT(Ed_DoodadChoose(FS_SLKKey("XNon")));
        T_EQ(TV_Row()->numVar, TV_E->non);
        te.wait = 1, te.stage++;
        break;
    case 1: {
        if (!TE_Find(TV_S("Zufallsvariation-#"))) break;
        T_ASSERT(TE_Find(TV_S("Zufallsskala-#")) && !TE_Grey(TV_S("Zufallsskala-#")) && TE_Grey(TV_Var(0)));
        uint32_t const first = TV_Place(300);
        bool varied = false, scaled = false;
        FOR_LOOP(i, TV_DRAWS) {
            dooDoodad_t const *d = TV_Rec(first + i);
            varied |= d->variation != TV_Rec(first)->variation, scaled |= d->scale[0] != TV_Rec(first)->scale[0];
            T_ASSERT(d->variation < TV_E->non && d->scale[0] >= TV_Row()->minScale && d->scale[0] <= TV_Row()->maxScale);
        }
        T_ASSERT(varied && scaled); /* both drawn, as before */
        if (TE_Click(TV_S("Zufallsvariation-#"))) te.stage++;
        break;
    }
    case 2:
        if (edv.random_var) break;
        T_ASSERT(!TE_Grey(TV_Var(0)));
        if (TE_Click(TV_Var(0))) te.stage++;
        break;
    case 3: /* the list holds XNon's variations and no more; its last is chosen */
        if (!TE_Find(TV_Var(TV_E->non - 1))) break;
        T_ASSERT(TE_Find(TV_Var(1)) && !TE_Find(TV_Var(TV_E->non)));
        if (TE_Click(TV_Var(TV_E->non - 1))) te.stage++;
        break;
    case 4: {
        if (edv.var != TV_E->non - 1) break;
        uint32_t const first = TV_Place(330);
        bool scaled = false;
        FOR_LOOP(i, TV_DRAWS) {
            T_EQ(TV_Rec(first + i)->variation, TV_E->non - 1);
            scaled |= TV_Rec(first + i)->scale[0] != TV_Rec(first)->scale[0];
        }
        T_ASSERT(scaled); /* the scale is still drawn */
        if (TE_Click(TV_S("Zufallsskala-#"))) te.stage++;
        break;
    }
    case 5: {
        if (edv.random_scl) break;
        uint32_t const first = TV_Place(360);
        FOR_LOOP(i, TV_DRAWS) {
            dooDoodad_t const *d = TV_Rec(first + i);
            T_ASSERT(d->variation == TV_E->non - 1 && d->scale[1] == d->scale[0] && d->scale[2] == d->scale[0]);
            T_EQ(d->scale[0], 0.6f); /* its default 1, kept inside 0.5 to 0.6 */
        }
        T_ASSERT(Ed_DoodadChoose(FS_SLKKey("XBar")));
        te.wait = 1, te.stage++;
        break;
    }
    case 6: {
        T_ASSERT(TV_Row()->numVar > TV_E->non); /* the destructable has more: the chosen one stays */
        uint32_t const first = TV_Place(390);
        FOR_LOOP(i, TV_DRAWS) T_ASSERT(TV_Rec(first + i)->variation == TV_E->non - 1 && TV_Rec(first + i)->scale[0] == TV_E->bar);
        T_ASSERT(Ed_DoodadChoose(FS_SLKKey("XTst")));
        te.wait = 1, te.stage++;
        break;
    }
    case 7: { /* Reign of Chaos's XTst has two variations: the chosen third is its last, and the list says so */
        struct nk_vec2 p;
        if (!TE_Find(TV_Var(1)) || !Ed_Project(-200, 420, 0, &p)) break;
        T_EQ(TV_Row()->numVar, TV_E->tst);
        TE_Move(p.x, p.y), te.stage++;
        break;
    }
    case 8: {
        dooDoodad_t ghost;
        T_ASSERT(Ed_Placing(&ghost) && ghost.variation == 1 && ghost.scale[0] == TV_Own(TV_Row()));
        uint32_t const first = TV_Place(420);
        FOR_LOOP(i, TV_DRAWS) T_ASSERT(TV_Rec(first + i)->variation == 1 && TV_Rec(first + i)->scale[0] == TV_Own(TV_Row()));
        dooDoodad_t const last = *TV_Rec(TV_Count() - 1);
        edd.object = -1;
        TE_RemoveSaved(tv_editions[tv.edition].saved);
        T_ASSERT(Ed_SaveAs(tv_editions[tv.edition].saved));
        TV_CheckSaved(&last);
        TE_Key(SDLK_q, KMOD_LCTRL), te.stage++; /* saved: it quits without a question */
        break;
    }
    }
}

TEST(editor, the_doodad_palette_places_a_chosen_variation_and_the_default_scale) {
    FOR_LOOP(e, sizeof(tv_editions) / sizeof(*tv_editions)) {
        tv.edition = e;
        TE_Begin(TV_Step);
        Cvar_Set("fs_expansion", tv_editions[e].expansion);
        TE_Run(tv_editions[e].map);
        T_EQ(te.stage, (uint32_t)TV_STAGES);
    }
    Cvar_Set("fs_expansion", "0");
}
