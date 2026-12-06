/*
 * ed_select.c - the selection as the viewport shows it (docs/editor/selection.md). A selected doodad or unit drawn as
 * its model has the game's selection circle on the ground (ed_models.c's RF_SELECTED), which a tree's crown or a
 * building hides; the box here is an overlay, drawn after the map, so nothing hides it. A placement without a model
 * keeps its larger white marker (ed_view.c).
 */
#include "ed_select.h"
#include "ed_models.h"
#include <math.h>

static struct nk_color const ed_sel_color = { 255, 255, 255, 255 }; /* the selected marker's and region's white */

/* The box of a placement drawn as its model: a square as wide as its selection circle on the screen (at least
 * ED_SEL_MIN each way), standing on the point the object stands on. False without a model or behind the camera.
 * TODO: World Editor 1.29.2's own mark of a selected doodad is its code's and not measured; the renderer hands the
 * editor no model bounds, so the box takes the selection circle's size, not the model's. */
static bool Ed_SelBox(edLayer_t layer, uint32_t index, struct nk_rect *box) {
    static float const axes[3][3] = { { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 } };
    edModel_t const *m = Ed_RecordModel(layer, index);
    float const *pos = Ed_Pos(layer, index);
    struct nk_vec2 base, top, p;
    float half = ED_SEL_MIN;
    if (!m || !m->model || !Ed_Project(pos[0], pos[1], pos[2], &base)) return false;
    /* the radius as the screen shows it: the longest of its three axes' projections, whatever the view's angles */
    FOR_LOOP(i, 3) {
        if (!Ed_Project(pos[0] + axes[i][0] * m->radius, pos[1] + axes[i][1] * m->radius, pos[2] + axes[i][2] * m->radius, &p)) continue;
        half = MAX(half, sqrtf((p.x - base.x) * (p.x - base.x) + (p.y - base.y) * (p.y - base.y)));
    }
    if (!Ed_Project(pos[0], pos[1], pos[2] + m->radius, &top)) top = base;
    *box = nk_rect(base.x - half, MIN(top.y, base.y) - half, 2 * half, 2 * half);
    return true;
}

/* The selected doodad's or unit's box. */
void Ed_DrawSelection(struct nk_command_buffer *out) {
    struct nk_rect box;
    if (ed.sel.index < 0 || ed.sel.layer > LAYER_UNITS || !ed.layers[ed.sel.layer]) return;
    if (Ed_SelBox(ed.sel.layer, (uint32_t)ed.sel.index, &box)) nk_stroke_rect(out, box, 0, ED_SEL_LINE, ed_sel_color);
}
