/* test_client_text_option.c — a text the game marks with one of the viewer's options (UI_TEXT_OPTION, common/shared.h)
 * shows only while that client cvar is on: the Deny Indicator's "Denied" with cl_deny_indicator off shows nothing
 * (issue #566). An unmarked text is itself. */
#include "test.h"
#include "../../client/client.h"

#define TXO_DENY "\x10" "cl_deny_indicator" "\x10" "Denied" // the deny marker as the game writes it

TEST(client_screen, option_text_shows_only_with_its_option_on) {
    char old[16];
    snprintf(old, sizeof(old), "%s", Cvar_String("cl_deny_indicator", "1"));
    Cvar_Set("cl_deny_indicator", "0");
    T_NULL(CL_OptionText(TXO_DENY));
    Cvar_Set("cl_deny_indicator", "1");
    T_STREQ(CL_OptionText(TXO_DENY), "Denied");
    T_STREQ(CL_OptionText("+25"), "+25");
    T_NULL(CL_OptionText("\x10" "unclosed"));
    Cvar_Set("cl_deny_indicator", old);
}
