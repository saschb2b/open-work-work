/*
 * test_editor_brushkeys.c - World Editor's Set Brush Size commands on 1 to 8 (docs/editor/symmetry.md#brush-size,
 * games/warcraft-3/editor/ed_brushsize.c). On the pathing maps of both editions, whose fixture [BrushSizes00] has
 * four circle rows in Reign of Chaos (the fourth's 20 cut to 16) and five in The Frozen Throne, and [BrushSizes01]
 * three and two square ones: 2 picks the second row, the key of the last row picks it, the next key leaves the size;
 * the same for the square. The Command Palette names each command with the edition's WESTRING_WECOMMAND_BRUSHSIZEn, and the
 * eighth, which the fixture strings lack, with its key.
 */
#include "test_editor.h"
#include "editor/edp_cmd.h"
#include "games/warcraft-3/editor/ed_brushsize.h"

static struct { char tag; uint32_t circle, square; } tb; /* the edition's letter and its shapes' rows */

static void TB_Key(uint32_t n) { TE_Key(SDLK_0 + (SDL_Keycode)n, 0); }

static void TB_Step(void) {
    char want[64];
    if (!ed.doc.open) return;
    switch (te.stage) {
    case 0:
        T_EQ(ed.pal[PAL_SIZE_CIRCLE].count, tb.circle);
        T_EQ(ed.pal[PAL_SIZE_CIRCLE + 1].count, tb.square);
        snprintf(want, sizeof(want), "Werkzeuge - Pinselgröße setzen - 2-%c", tb.tag);
        T_ASSERT(Edp_CmdFind("brush.size2") && !strcmp(Edp_CmdFind("brush.size2")->label, want));
        T_ASSERT(Edp_CmdFind("brush.size8") && !strcmp(Edp_CmdFind("brush.size8")->label, "WESTRING_WECOMMAND_BRUSHSIZE8"));
        ed.brush.shape = 0, ed.brush.size = 0;
        TB_Key(2), te.stage++;
        break;
    case 1:
        T_EQ(ed.brush.size, 1u);
        TB_Key(tb.circle), te.stage++;
        break;
    case 2:
        T_EQ(ed.brush.size, tb.circle - 1);
        TB_Key(tb.circle + 1), te.stage++;
        break;
    case 3: /* past the circle's rows: the size stays */
        T_EQ(ed.brush.size, tb.circle - 1);
        ed.brush.shape = 1, ed.brush.size = 0;
        TB_Key(tb.square + 1), te.stage++;
        break;
    case 4: /* past the square's */
        T_EQ(ed.brush.size, 0u);
        TB_Key(tb.square), te.stage++;
        break;
    case 5:
        T_EQ(ed.brush.size, tb.square - 1);
        ed.brush.shape = 0, ed.brush.size = 0;
        TE_Close(), te.stage++;
        break;
    }
}

TEST(editor_brushkeys, one_to_eight_set_the_brush_size_as_world_editor_names_them) {
    static struct { cstring_t expansion, map; char tag; uint32_t circle, square; } const editions[] = {
        { "0", TE_PATHING, 'R', 4, 3 },
        { "1", TE_PATHING_TFT, 'X', 5, 2 },
    };
    FOR_LOOP(e, sizeof(editions) / sizeof(*editions)) {
        tb.tag = editions[e].tag, tb.circle = editions[e].circle, tb.square = editions[e].square;
        TE_Begin(TB_Step);
        Cvar_Set("fs_expansion", editions[e].expansion);
        TE_Run(editions[e].map);
        T_EQ(te.stage, 6u);
    }
    Cvar_Set("fs_expansion", "0");
}
