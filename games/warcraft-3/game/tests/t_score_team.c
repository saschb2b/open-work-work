#ifdef BZ_TESTS
#include "test.h"
#include "../g_local.h"
#include "../hud/hud_local.h"

void setup_test_world(void);
bool G_TestScoreRow(uint32_t slot, wc3ScorePlayerSnapshot_t const *player);

/* Five Monolith players, numbers 0,4,5,6,7. Sorting by Unit Score moves Seven to the top with the same 3. */
TEST(wc3_score_team, badge_follows_the_player_and_rows_start_at_the_canvas_edge) {
    wc3ScorePlayerSnapshot_t six = { .number = 6, .team = 0, .race = 4, .name = "Six" };
    wc3ScorePlayerSnapshot_t seven = { .number = 7, .team = 2, .race = 4, .name = "Seven" };
    setup_test_world();
    UI_ClearTemplates();
    memset(&hud, 0, sizeof(hud));
    hud.score.ScoreScreenFrame = UI_Spawn(FT_FRAME, NULL);
    hud.score.ScoreScreen4ColumnHeader[0] = UI_Spawn(FT_TEXT, hud.score.ScoreScreenFrame);
    T_ASSERT(G_TestScoreRow(0, &six));
    T_ASSERT(G_TestScoreRow(2, &seven));
    frameDef_t *first = hud.score_rows[0].root;
    frameDef_t *third = hud.score_rows[2].root;
    T_FEQ(first->SetPoint.x, 0.0f, 0.0001f);
    T_FEQ(first->SetPoint.y, -0.116f, 0.0001f);
    T_FEQ(first->SetPoint.y - third->SetPoint.y, 0.063f, 0.0001f);
    T_FEQ(first->Width, 0.733f, 0.0001f);
    frameDef_t *badge = hud.score_rows[0].team;
    T_STREQ(badge->Text, "1");
    T_STREQ(hud.score_rows[2].team->Text, "3");
    T_ASSERT(G_TestScoreRow(0, &seven));
    T_STREQ(badge->Text, "3");
    T_STREQ(hud.score_rows[0].name->Text, "Seven");
    seven.team = 23;
    T_ASSERT(G_TestScoreRow(0, &seven));
    T_STREQ(badge->Text, "24");
    UI_ClearTemplates();
    memset(&hud, 0, sizeof(hud));
}
#endif
