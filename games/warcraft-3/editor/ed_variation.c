/*
 * ed_variation.c - the Doodad palette's placing options (docs/editor/palette-variation.md). World Editor's Doodad
 * palette has Place Random Variation with the variations to pick from, and Random Scale; their texts are
 * WESTRING_PLACERANDOMVARIATION, WESTRING_DEVAL_VAR ("Variation %d") and WESTRING_RANDOMSCALESYM. With an option on
 * a click draws as before (w3_placing.c); off, it places the chosen variation, or the object at its own scale.
 * TODO: World Editor 1.29.2 shows the variations as pictures and Random Scale as a toggle button with
 * [WorldEditArt]'s DP_RandomScaleSym; the palette is a dialog resource, not in its data, so the rows here are a
 * check box, a list and a check box. Random Rotation and the Z and XY scales of its palette are not built.
 */
#include "ed_variation.h"
#include "ed_escape.h"

#define ED_VAR_ROWS 3 // rows the options take in the palette: the variation's check box, its list, the scale's

/* The rows' texts, in the order of ed_var_keys. */
typedef enum { V_RANDOM, V_NAME, V_SCALE, V_COUNT } edVarText_t;

static cstring_t const ed_var_keys[V_COUNT] = {
    [V_RANDOM] = "WESTRING_PLACERANDOMVARIATION",
    [V_NAME] = "WESTRING_DEVAL_VAR",
    [V_SCALE] = "WESTRING_RANDOMSCALESYM",
};
static char ed_var_text[V_COUNT][ED_MAX_STRING];

edVariation_t edv;

void Ed_LoadVariation(stbIniCache_t const *ini) {
    FOR_LOOP(i, V_COUNT) Ed_Resolve(ini, ed_var_keys[i], ed_var_text[i]);
    edv = (edVariation_t){ .random_var = nk_true, .random_scl = nk_true };
}

/* A variation's name: WESTRING_DEVAL_VAR with its %d the variation's number; without a %d the number follows. A
 * name longer than out is cut, and logged. */
static void Ed_VariationName(uint32_t var, char *out, size_t size) {
    cstring_t const text = ed_var_text[V_NAME], at = strstr(text, "%d");
    int const n = at ? snprintf(out, size, "%.*s%u%s", (int)(at - text), text, var, at + 2) : snprintf(out, size, "%s %u", text, var);
    static bool said; /* the palette names them every frame: said once */
    if ((n < 0 || (size_t)n >= size) && !said) fprintf(stderr, "editor: %s is too long for a variation's name; cut\n", ed_var_keys[V_NAME]);
    said |= n < 0 || (size_t)n >= size;
}

float Ed_VariationHeight(void) {
    return ED_VAR_ROWS * ((float)ed.button + ed.nk->style.window.spacing.y);
}

void Ed_VariationRows(w3PlaceRow_t const *row) {
    struct nk_context *nk = ed.nk;
    uint32_t const count = row ? MAX(row->numVar, 1u) : 0;
    bool const pick = !edv.random_var && count > 1, scales = row && row->randScale;
    char name[ED_MAX_STRING] = "";
    float const b = (float)ed.button;
    edv.var = count ? MIN(edv.var, count - 1) : edv.var;
    nk_layout_row_dynamic(nk, b, 1);
    nk_checkbox_label(nk, ed_var_text[V_RANDOM], &edv.random_var);
    if (count) Ed_VariationName(edv.var, name, sizeof(name));
    if (!pick) Ed_Grey(true);
    if (nk_combo_begin_label(nk, name, nk_vec2(nk_widget_width(nk), MIN(count, 8u) * (b + nk->style.window.spacing.y) + 2 * nk->style.window.padding.y))) {
        Ed_EscapePopup();
        nk_layout_row_dynamic(nk, b, 1);
        FOR_LOOP(i, count) {
            Ed_VariationName(i, name, sizeof(name));
            if (nk_combo_item_label(nk, name, NK_TEXT_LEFT)) edv.var = i;
        }
        nk_combo_end(nk);
    }
    if (!pick) Ed_Grey(false);
    if (!scales) Ed_Grey(true); /* an object that never draws a scale has nothing to switch */
    nk_checkbox_label(nk, ed_var_text[V_SCALE], &edv.random_scl);
    if (!scales) Ed_Grey(false);
}

void Ed_VariationApply(w3PlaceRow_t const *row, dooDoodad_t *d) {
    if (!edv.random_var) d->variation = MIN(edv.var, MAX(row->numVar, 1u) - 1);
    if (edv.random_scl || !row->randScale) return;
    /* its default scale (1 for a destructable: DestructableData.slk has no such column), kept inside its bounds */
    float const own = row->defScale > 0 ? row->defScale : 1;
    float const s = row->maxScale >= row->minScale && row->minScale > 0 ? MIN(MAX(own, row->minScale), row->maxScale) : own;
    FOR_LOOP(i, 3) d->scale[i] = s;
}
