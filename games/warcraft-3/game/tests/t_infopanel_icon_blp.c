#ifdef BZ_TESTS
/* An info panel attack/armor icon a map's war3mapSkin.txt names as .tga loads its .blp when only that is imported,
 * as every other texture does (renderer/r_texture.c). Pokemon Defense FINAL names BTNpower-punch.tga and imports
 * BTNpower-punch.blp; the info panel's own existence check read only the exact name, so Damage and Armor had no
 * icons where 1.29.2 shows the map's art. */
#include "test.h"
#include "../g_local.h"
#include "../hud/hud_local.h"

static bool infopanel_blp_access(cstring_t path, gameAssetMode_t mode, gameAssetIO_t *io) {
    (void)io;
    return mode == GAME_ASSET_PROBE && path && !strcasecmp(path, "UI\\Custom\\Punch.blp");
}

TEST(wc3_infopanel_icon_blp, map_skin_tga_icon_loads_its_blp) {
    stbIniCache_t old_skin = game.config.map_skin, old_theme = game.config.theme;
    stbIniCache_t fake_skin = { 0 }, fake_theme = { 0 };
    __typeof__(gi.AccessAsset) old_access = gi.AccessAsset;
    static char const skin_text[] =
        "[CustomSkin]\n"
        "InfoPanelIconDamageNormal=UI\\Custom\\Punch.tga\n"
        "InfoPanelIconDamageNormalNeutral=UI\\Custom\\Punch.tga\n"
        "InfoPanelIconArmorDivine=UI\\Custom\\Absent.tga\n"
        "InfoPanelIconArmorDivineNeutral=UI\\Custom\\Absent.tga\n";

    T_ASSERT(Stb_IniCacheLoadBuffer(&fake_skin, skin_text));
    T_ASSERT(Stb_IniCacheLoadBuffer(&fake_theme, "[Default]\n"));
    game.config.map_skin = fake_skin;
    game.config.theme = fake_theme;
    gi.AccessAsset = infopanel_blp_access;
    UI_TestResetInfoPanelIconCache();

    T_STREQ(UI_TestResolveTypedInfoPanelIcon("Damage", "Normal", false), "UI\\Custom\\Punch.tga");
    T_NULL(UI_TestResolveTypedInfoPanelIcon("Armor", "Divine", false));

    UI_TestResetInfoPanelIconCache();
    gi.AccessAsset = old_access;
    game.config.map_skin = old_skin;
    game.config.theme = old_theme;
    Stb_IniCacheFree(&fake_skin);
    Stb_IniCacheFree(&fake_theme);
}
#endif
