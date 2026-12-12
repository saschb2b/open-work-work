/*
 * ed_object_mark.c - what marks a changed value in the Object Editor (ed_object_mark.h, docs/editor/object-filter.md).
 * The list drew a changed value in purple and nothing else: a changed row did not stand out in a list of 270, and a
 * field went back to its default only through the Edit menu. UE5's Details panel marks a changed property with a
 * reset arrow at its row's end; Unity's Inspector with a bar at its left. Both are here, the bar in the changed
 * colour the value already has, the button with World Editor's own Undo icon.
 */
#include "ed_object_mark.h"
#include "ed_chrome.h"
#include "ed_fit.h"
#include "ed_tools.h"

#define ED_OBJ_MARK_W 3.0f // pixels; the bar's width: a stroke the eye finds down a list, narrower than a letter
#define ED_OBJ_MARK_ART "ToolBarIcon_Undo" /* the [WorldEditArt] key of the reset button's icon */

static uint32_t ed_obj_reset_gl; /* the reset button's icon, a GL texture name; 0: none, the triangle instead */

void Ed_ObjMarkInit(stbIniCache_t const *data) {
    cstring_t const icon = data ? Stb_IniCacheFind(data, "WorldEditArt", ED_OBJ_MARK_ART) : NULL;
    if (data && !icon) fprintf(stderr, "editor: UI\\WorldEditData.txt has no %s in [WorldEditArt]\n", ED_OBJ_MARK_ART);
    ed_obj_reset_gl = icon ? Ed_ArtIcon(icon) : 0;
}

void Ed_ObjMarkBar(struct nk_rect row) {
    struct nk_color const c = nk_rgb(ED_OBJ_CHANGED_R, 0, ED_OBJ_CHANGED_B);
    nk_fill_rect(nk_window_get_canvas(ed.nk), nk_rect(row.x, row.y, ED_OBJ_MARK_W, row.h), 0, c);
}

bool Ed_ObjMarkReset(void) {
    if (ed_obj_reset_gl) return Ed_ToolButton(ed_obj_reset_gl, edoe.shared[OT_RESET], true);
    if (nk_widget_is_hovered(ed.nk)) Ed_Tooltip(edoe.shared[OT_RESET]);
    return nk_button_symbol(ed.nk, NK_SYMBOL_TRIANGLE_LEFT);
}
