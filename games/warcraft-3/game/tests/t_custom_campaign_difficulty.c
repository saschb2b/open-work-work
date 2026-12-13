#ifdef BZ_TESTS
#include "test.h"
#include "../g_local.h"

/* The difficulty a map starts at when no level transition carries one (G_SpawnEntities): a custom campaign's mission
 * (Campaigns\X.w3n\Map.w3x) at what the Custom Campaign screen set when it opened the campaign, which 1.29.2 keeps
 * apart from the Campaign screen's (measured, #859); a retail campaign's at the Campaign screen's; any other at
 * Normal. docs/games/warcraft-3/file-docs/w3n.md. */

static cstring_t ccd_campaign, ccd_custom;
static cstring_t ccd_cvar(cstring_t name, cstring_t fallback) {
    return !strcmp(name, WC3_CAMPAIGN_DIFFICULTY_CVAR) ? ccd_campaign
         : !strcmp(name, WC3_CUSTOM_CAMPAIGN_DIFFICULTY_CVAR) ? ccd_custom : fallback;
}

TEST(wc3_custom_campaign_difficulty, a_custom_campaign_starts_at_the_custom_campaign_screens_difficulty) {
    __typeof__(gi.CvarString) cvar = gi.CvarString;

    gi.CvarString = ccd_cvar;
    ccd_campaign = "0", ccd_custom = "2";
    T_EQ(G_StartDifficulty("Campaigns\\Duo.w3n\\One.w3m"), 2u);
    T_EQ(G_StartDifficulty("Maps\\FrozenThrone\\Campaign\\OrcX01.w3x"), 0u); /* the Campaign screen's, not the pick */
    T_EQ(G_StartDifficulty("Maps\\Melee\\Test.w3m"), 1u);
    ccd_campaign = "2", ccd_custom = "1"; /* a fixed campaign, the Campaign screen on Hard */
    T_EQ(G_StartDifficulty("Campaigns\\Duo.w3n\\Two.w3m"), 1u);
    T_EQ(G_StartDifficulty("Maps\\Campaign\\Human02.w3m"), 2u);
    ccd_custom = "2junk"; /* no difficulty: Normal, as for the Campaign screen's */
    T_EQ(G_StartDifficulty("Campaigns\\Duo.w3n\\One.w3m"), 1u);
    gi.CvarString = cvar;
}
#endif
