#ifdef BZ_TESTS
/* #534. The HUD's shared tooltip must opt into icon tags for the cost line. */
#include "test.h"
#include "../g_local.h"
#include "../hud/hud_local.h"

static bool icons;

/* Prefixed: the test library is one unity build, where other files' capture helpers share the scope. */
static void tti_capture(pfWriteType_t type, void const *data) {
    uiFrame_t const *f = data;
    if (type == PF_UIFRAME && f->flags.type == FT_TOOLTIPTEXT)
        icons = ((uiTooltip_t const *)f->buffer.data)->text.flags & UILABEL_ICONS;
}

TEST(wc3_tooltip_icons, cost_line_accepts_inline_icons) {
    void (*write)(pfWriteType_t, void const *) = gi.Write;
    icons = false;
    gi.Write = tti_capture;
    UI_WriteStart(LAYER_COMMANDBAR);
    UI_WriteTooltipFrame();
    UI_WriteEnd(NULL);
    gi.Write = write;
    T_ASSERT(icons);
}
#endif
