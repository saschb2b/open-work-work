#ifdef BZ_TESTS
/* Custom and Reforged maps frequently point war3mapSkin.txt [CustomSkin] HUD
 * image keys at Reforged-only or absent textures (e.g. UI\HUD_Override\UITile01).
 * Falling back to the stock race skin avoids magenta missing-texture tiles while
 * preserving map overrides whose assets exist in the mounted archives. */
#include "test.h"
#include "../g_local.h"
#include "../hud/hud_local.h"

static bool map_skin_probe_access(cstring_t path, gameAssetMode_t mode, gameAssetIO_t *io) {
    (void)io;
    if (mode != GAME_ASSET_PROBE || !path) return false;
    return !strcasecmp(path, "UI\\Custom\\PresentTile.blp") ||
           !strcasecmp(path, "UI\\Custom\\Exact.dds");
}

TEST(wc3_map_skin_fallback, missing_map_skin_image_falls_back_to_stock_race_skin) {
    stbIniCache_t old_skin = game.config.map_skin, old_theme = game.config.theme;
    stbIniCache_t fake_skin = { 0 }, fake_theme = { 0 };
    __typeof__(gi.AccessAsset) old_access = gi.AccessAsset;
    gameClient_t *old_client = ui_current_client;
    gameClient_t client = { .ps = { .race = kPlayerRaceHuman } };
    static char const skin_text[] =
        "[CustomSkin]\n"
        "ConsoleTexture01=UI\\HUD_Override\\UITile01\n"
        "ConsoleTexture02=UI\\Custom\\PresentTile\n"
        "ConsoleTexture03=UI\\Custom\\Exact.dds\n"
        "UpperMenuButtonTexture=UI\\HUD_Override\\missing-btn.blp\n"
        "IdlePeon=Custom Peon\n";
    static char const theme_text[] =
        "[Human]\n"
        "ConsoleTexture01=UI\\Console\\Human\\HumanUITile01\n"
        "ConsoleTexture02=UI\\Console\\Human\\HumanUITile02\n"
        "ConsoleTexture03=UI\\Console\\Human\\HumanUITile03\n"
        "UpperMenuButtonTexture=UI\\Widgets\\Console\\Human\\human-console-buttonstates2.blp\n";

    T_ASSERT(Stb_IniCacheLoadBuffer(&fake_skin, skin_text));
    T_ASSERT(Stb_IniCacheLoadBuffer(&fake_theme, theme_text));
    game.config.map_skin = fake_skin;
    game.config.theme = fake_theme;
    gi.AccessAsset = map_skin_probe_access;
    UI_SetCurrentClient(&client);

    T_STREQ(UI_ThemeImagePath("ConsoleTexture01"), "UI\\Console\\Human\\HumanUITile01");
    T_STREQ(UI_ThemeImagePath("UpperMenuButtonTexture"),
            "UI\\Widgets\\Console\\Human\\human-console-buttonstates2.blp");
    T_STREQ(UI_ThemeImagePath("ConsoleTexture02"), "UI\\Custom\\PresentTile");
    T_STREQ(UI_ThemeImagePath("ConsoleTexture03"), "UI\\Custom\\Exact.dds");
    T_STREQ(Theme_PlayerString(&client, "IdlePeon", ""), "Custom Peon");

    UI_SetCurrentClient(old_client);
    gi.AccessAsset = old_access;
    game.config.map_skin = old_skin;
    game.config.theme = old_theme;
    Stb_IniCacheFree(&fake_skin);
    Stb_IniCacheFree(&fake_theme);
}
#endif
