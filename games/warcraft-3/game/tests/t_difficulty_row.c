#ifdef BZ_TESTS
#include "test.h"
#include "../g_local.h"
#include "../hud/hud_local.h"
void setup_test_world(void);
bool opt_gameplay_load(EscMenuOptionsPanel_t *o); /* t_options_gameplay.c */

/* Esc, Options, Gameplay's Difficulty row (issue #706). 1.29.2 shows none in a melee game (a -loadfile Booty Bay,
 * docs/gameplay-and-sound-options.md#in-game-options); a mission started from the Campaign screen shows the difficulty
 * it plays at (measured 2026-12-13: Rise of the Naga at Hard, `Difficulty: Hard`). Nothing hangs below it: the client's
 * popup rows are the Interface page's (issue #1214). */

#define DR_HARD "Fixture Hard" /* the test's own HARD, deliberately not retail's "Hard" */

static void dr_string(cstring_t value) {
    char fdf[128];
    snprintf(fdf, sizeof(fdf), "StringList {\n    HARD \"%s\",\n}\n", value);
    T_ASSERT(UI_ParseFDF_Buffer("t_difficulty_row.fdf", fdf));
}

TEST(wc3_difficulty_row, shows_only_in_a_campaign_mission) {
    EscMenuOptionsPanel_t old_options = hud.options, *o = &hud.options;
    uint32_t old_difficulty = level.setup.difficulty;
    bool old_session = level.setup.campaign_session;
    PATHSTR old_map;
    char old_hard[64];

    setup_test_world();
    strlcpy(old_map, level.map_path, sizeof(old_map));
    strlcpy(old_hard, UI_GetString("HARD"), sizeof(old_hard));
    T_ASSERT(opt_gameplay_load(o));
    dr_string(DR_HARD);
    UI_ConfigureGameMenuGameplay(o);
    T_ASSERT(!UI_FindChildFrame(o->GameplayPanel, "EscOptionsGameplayRow0Label"));

    strlcpy(level.map_path, "Maps\\FrozenThrone\\(4)FixtureMelee.w3x", sizeof(level.map_path));
    level.setup.campaign_session = false;
    UI_ShowGameMenuDifficulty(o);
    T_ASSERT(o->DifficultyLabel->hidden && o->DifficultyValue->hidden);

    strlcpy(level.map_path, "Maps\\Campaign\\Human02.w3m", sizeof(level.map_path));
    level.setup.campaign_session = true;
    level.setup.difficulty = WC3_CAMPAIGN_DIFFICULTY_HARD;
    UI_ShowGameMenuDifficulty(o);
    T_ASSERT(!o->DifficultyLabel->hidden && !o->DifficultyValue->hidden);
    T_STREQ(o->DifficultyValue->Text, DR_HARD);

    strlcpy(level.map_path, "Maps\\FrozenThrone\\(4)FixtureMelee.w3x", sizeof(level.map_path));
    level.setup.campaign_session = false;
    UI_ShowGameMenuDifficulty(o); /* the next map's menu hides it again */
    T_ASSERT(o->DifficultyLabel->hidden);

    dr_string(old_hard);
    strlcpy(level.map_path, old_map, sizeof(level.map_path));
    level.setup.difficulty = old_difficulty;
    level.setup.campaign_session = old_session;
    UI_ClearTemplates();
    hud.options = old_options;
}
#endif
