/*
 * ed_brushsize.c - [ and ] step the terrain brush's size (docs/editor/symmetry.md#brush-size): one row of the chosen
 * shape's [BrushSizes] down or up, stopping at its first and last, as the palette's size buttons choose them. Command
 * Palette entries ("brush.smaller", "brush.larger") with the keys, so they can be found and bound again.
 * TODO: World Editor 1.29.2 binds "Tools - Set Brush Size - 1" to "- 5" (WESTRING_WECOMMAND_BRUSHSIZE1 to 5) to keys
 * of its own accelerator table, not in its data; [ and ] are Photoshop's and Unreal's, not World Editor's.
 */
#include "ed_brushsize.h"
#include "ed_object.h"
#include "editor/edp_cmd.h"

/* One row down (user -1) or up (+1), within the shape's sizes. */
static void Ed_BrushSizeStep(void *user) {
    edPalette_t const *sizes = &ed.pal[PAL_SIZE_CIRCLE + ed.brush.shape];
    int32_t const to = (int32_t)ed.brush.size + (int32_t)(intptr_t)user;
    if (sizes->count) ed.brush.size = (uint32_t)MAX(0, MIN(to, (int32_t)sizes->count - 1));
}

/* The map has the keys: not under the Trigger Editor's or the Object Editor's window, whose text takes them. */
static bool Ed_BrushSizeCan(void *user) { return (void)user, ed.doc.open && !Ed_ScriptShown() && !edoe.open; }

/* The entries, named after World Editor's WESTRING_BRUSHSIZE, which has loaded (ed_control.c's init runs after it). */
void Ed_BrushSizeInit(void) {
    static struct { cstring_t id, sign; SDL_Keycode key; intptr_t step; } const rows[] = {
        { "brush.smaller", "-", SDLK_LEFTBRACKET, -1 },
        { "brush.larger", "+", SDLK_RIGHTBRACKET, 1 },
    };
    FOR_LOOP(i, sizeof(rows) / sizeof(*rows)) {
        edpCmd_t cmd = { .key = rows[i].key, .plain_text_blocked = true, .run = Ed_BrushSizeStep, .can = Ed_BrushSizeCan,
                         .user = (void *)rows[i].step };
        snprintf(cmd.id, sizeof(cmd.id), "%s", rows[i].id);
        snprintf(cmd.category, sizeof(cmd.category), "Terrain");
        snprintf(cmd.label, sizeof(cmd.label), "%.120s %s", Ed_Text(S_BRUSHSIZE), rows[i].sign);
        Edp_CmdRegister(&cmd);
    }
}
