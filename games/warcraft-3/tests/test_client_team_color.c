/*
 * test_client_team_color.c — a text frame the game marks UIFLAG_TEAM_COLOR names a team colour index in color.r; the
 * client draws it in the RGB its renderer gives that index (re.TeamColor, the palette the player chose with
 * r_player_colors) and keeps the frame's alpha. Every other frame draws its own colour. Issue #490.
 */
#include "test.h"
#include "../../client/client.h"

void test_client_stubs_init(void);

static uint32_t team_color_asked;

static color32_t test_team_color(uint32_t team) {
    team_color_asked = team;
    return MAKE(color32_t, 10, 20, (uint8_t)(30 + team), 255);
}

TEST(client_layout, team_color_text_draws_the_renderers_colour_of_its_index) {
    uiLabel_t const label = { 0 };
    uiFrame_t frame = { .parent = UI_PARENT, .flags = { .type = FT_STRING }, .color = { 13, 0, 0, 200 } };
    drawText_t text;
    test_client_stubs_init();
    re.TeamColor = test_team_color;
    team_color_asked = 0;
    frame.flagsvalue |= UIFLAG_TEAM_COLOR;
    text = SCR_GetDrawText(&frame, 0.1f, "Navy", &label);
    T_EQ(team_color_asked, 13);
    T_EQ(text.color.r, 10);
    T_EQ(text.color.g, 20);
    T_EQ(text.color.b, 43);
    T_EQ(text.color.a, 200);

    /* Without the flag, color.r is red. */
    frame.flagsvalue &= ~UIFLAG_TEAM_COLOR;
    team_color_asked = 0;
    text = SCR_GetDrawText(&frame, 0.1f, "Red", &label);
    T_EQ(team_color_asked, 0);
    T_EQ(text.color.r, 13);
    T_EQ(text.color.b, 0);
    T_EQ(text.color.a, 200);
}
