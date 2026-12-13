#ifdef BZ_TESTS
#include "test.h"
#include "../g_local.h"
#include "../hud/hud_local.h"

void setup_test_world(void);
void G_TestResetScoreTransition(void);
bool opt_gameplay_load(EscMenuOptionsPanel_t *o);

static bool campaign_launch;
static cstring_t session_cvar(cstring_t name, cstring_t fallback) {
    if (!strcmp(name, WC3_CAMPAIGN_LAUNCH_CVAR)) return campaign_launch ? "1" : "0";
    if (!strcmp(name, WC3_CAMPAIGN_DIFFICULTY_CVAR)) return "2";
    return fallback;
}

static void session_request(sessionAction_t action, cstring_t arg) {
    T_EQ(action, SESSION_LEVEL);
    T_STREQ(arg, "Maps\\Campaign\\Human03.w3m");
}

static void session_spawn(cstring_t map, bool launch) {
    strlcpy(level.map_path, map, sizeof(level.map_path));
    level.setup.campaign_session = false;
    campaign_launch = launch;
    G_InitMapDifficulty(map);
    campaign_launch = false;
    UI_ShowGameMenuDifficulty(&hud.options);
}

/* Human02 loaded directly has no Difficulty row in 1.29.2, even with Hard selected in the campaign menu. */
TEST(wc3_campaign_session, direct_map_hides_difficulty) {
    EscMenuOptionsPanel_t saved = hud.options, *o = &hud.options;
    __typeof__(gi) imports = gi;
    __typeof__(level.setup) setup = level.setup;
    PATHSTR old_map;
    uint32_t rows = hud.options_gameplay_rows;

    setup_test_world();
    G_TestResetScoreTransition();
    gi.CvarString = session_cvar;
    strlcpy(old_map, level.map_path, sizeof(old_map));
    T_ASSERT(opt_gameplay_load(o));
    UI_ConfigureGameMenuGameplay(o);
    session_spawn("Maps\\Campaign\\Human02.w3m", false);
    T_ASSERT(o->DifficultyLabel->hidden && o->DifficultyValue->hidden);
    T_EQ(level.setup.difficulty, WC3_CAMPAIGN_DIFFICULTY_HARD);
    strlcpy(level.map_path, old_map, sizeof(level.map_path));
    gi = imports;
    level.setup = setup;
    UI_ClearTemplates();
    hud.options = saved, hud.options_gameplay_rows = rows;
}

TEST(wc3_campaign_session, campaign_screen_and_scripted_next_mission_show_difficulty) {
    EscMenuOptionsPanel_t saved = hud.options, *o = &hud.options;
    __typeof__(gi) imports = gi;
    __typeof__(level.setup) setup = level.setup;
    PATHSTR old_map;
    uint32_t rows = hud.options_gameplay_rows;

    setup_test_world();
    G_TestResetScoreTransition();
    G_ResetScriptSave();
    gi.CvarString = session_cvar;
    gi.ResolveMap = NULL;
    gi.RequestSession = session_request;
    strlcpy(old_map, level.map_path, sizeof(old_map));
    T_ASSERT(opt_gameplay_load(o));
    UI_ConfigureGameMenuGameplay(o);
    session_spawn("Maps\\Campaign\\Human02.w3m", true);
    T_ASSERT(!o->DifficultyLabel->hidden && !o->DifficultyValue->hidden);
    G_RequestChangeLevel("Maps\\Campaign\\Human03.w3m", false);
    T_ASSERT(G_HasPendingDifficultyTransition());
    session_spawn("Maps/Campaign/Human03.w3m", false);
    T_ASSERT(!o->DifficultyLabel->hidden && !o->DifficultyValue->hidden);
    T_EQ(level.setup.difficulty, WC3_CAMPAIGN_DIFFICULTY_HARD);
    session_spawn("Maps/Campaign/Human03.w3m", false);
    T_ASSERT(o->DifficultyLabel->hidden && o->DifficultyValue->hidden);
    session_spawn("Campaigns\\Duo.w3n\\One.w3m", false);
    T_ASSERT(!o->DifficultyLabel->hidden && !o->DifficultyValue->hidden);
    strlcpy(level.map_path, old_map, sizeof(level.map_path));
    gi = imports;
    level.setup = setup;
    UI_ClearTemplates();
    hud.options = saved, hud.options_gameplay_rows = rows;
}
#endif
