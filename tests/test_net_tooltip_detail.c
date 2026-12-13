/* test_net_tooltip_detail.c — a tooltip's detail, between UI_TOOLTIP_DETAIL_BEGIN and _END, shows only with Enhanced
 * Tooltips on (cl_enhanced_tooltips), as 1.29.2 shows a command's name and cost without its description and no
 * resource tooltip at all when the option is off (docs/gameplay-and-sound-options.md#enhanced-tooltips). */
#include "test.h"
#include "../client/client.h"
#include "../client/ui_layout.h"

#define TTD_B "\x0e" // UI_TOOLTIP_DETAIL_BEGIN as a string
#define TTD_E "\x0f" // UI_TOOLTIP_DETAIL_END

static struct {
    cstring_t text;
    cstring_t full, brief; /* what shows with the option on and off; NULL is no tooltip */
} const ttd_rows[] = {
    { "Footman|n<Icon,1> 135" TTD_B "|nA warrior." TTD_E, "Footman|n<Icon,1> 135|nA warrior.",
      "Footman|n<Icon,1> 135" },
    { TTD_B "Gold" TTD_B "|nMined from gold mines." TTD_E, "Gold|nMined from gold mines.", NULL },
    { "Strength:" TTD_B "\n - hit points" TTD_E "\nAgility:", "Strength:\n - hit points\nAgility:",
      "Strength:\nAgility:" },
    { "Plain", "Plain", "Plain" },
    { TTD_B "unclosed", "unclosed", NULL },
};

TEST(client_screen, tooltip_detail_shows_only_with_enhanced_tooltips) {
    FOR_LOOP(i, sizeof(ttd_rows) / sizeof(*ttd_rows)) {
        cstring_t full = CL_TooltipText(ttd_rows[i].text, true), brief;
        T_STREQ(full, ttd_rows[i].full);
        brief = CL_TooltipText(ttd_rows[i].text, false);
        if (ttd_rows[i].brief) T_STREQ(brief, ttd_rows[i].brief);
        else T_NULL(brief);
    }
}
