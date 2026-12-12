#ifdef BZ_TESTS
/* A map's war3mapSkin.txt holds World Editor's Game Interface texts: [FrameDef] replaces a GlobalStrings.fdf
 * StringList entry, [Errors] a Units\CommandStrings.txt error. Castle Fight v1.14b sets UPKEEP_NONE to its web site
 * and Nofood to "Not enough food" for every race; retail 1.29.2 shows those, not the stock texts. */
#include "test.h"
#include "../g_local.h"

TEST(wc3_map_skin_texts, framedef_and_errors_sections_replace_the_stock_texts) {
    stbIniCache_t old_skin = game.config.map_skin, fake_skin = { 0 };
    gameClient_t client = { .ps = { .race = kPlayerRaceHuman } };
    static char const skin_text[] =
        "[FrameDef]\n"
        "UPKEEP_NONE=|Cff80FF00www.eeve.org\n"
        "QUESTS=Manual\n"
        "[Errors]\n"
        "Nofood=Not enough food,Not enough food,Not enough food,Not enough food\n";
    static char fdf[] = "StringList {\n UPKEEP_NONE \"No Upkeep\",\n KEEP_ME \"Stock\",\n}\n";

    T_ASSERT(UI_ParseFDF_Buffer("MapSkinTexts.fdf", fdf));
    T_STREQ(UI_GetString("UPKEEP_NONE"), "No Upkeep");
    T_ASSERT(Stb_IniCacheLoadBuffer(&fake_skin, skin_text));
    game.config.map_skin = fake_skin;

    T_STREQ(UI_GetString("UPKEEP_NONE"), "|Cff80FF00www.eeve.org");
    T_STREQ(UI_GetString("QUESTS"), "Manual");
    T_STREQ(UI_GetString("KEEP_ME"), "Stock");
    T_STREQ(G_ResolveCommandErrorText(&client, "Nofood"), "Not enough food");

    game.config.map_skin = old_skin;
    Stb_IniCacheFree(&fake_skin);
    T_STREQ(UI_GetString("UPKEEP_NONE"), "No Upkeep");
}
#endif
