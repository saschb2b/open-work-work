#ifdef BZ_TESTS
/* The info panel's food label is the string SimpleInfoPanel.fdf authors for it, COLON_FOOD (#1878): "Essen:" in the
 * German 1.29.2 beside a Town Hall's 12 (tools/parity/probes/input-hud.j stage 1). The panel wrote
 * COLON_FOOD_PROVIDED, "Essen prod.:". The texts come from a map's war3mapSkin.txt [FrameDef], which every StringList
 * lookup asks first, so the two keys differ whatever the fixture archive holds. */
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "../hud/hud_local.h"

void reset_entities(void);
void setup_test_world(void);

static void fdl_ignore_write(pfWriteType_t type, void const *value) { (void)type, (void)value; }
static void fdl_ignore_unicast(edict_t *ent) { (void)ent; }

TEST(wc3_food_label, food_line_uses_the_fdf_string) {
    frameDef_t **frames = (frameDef_t **)&hud.simple;
    SimpleInfoPanel_t simple = hud.simple;
    frameDef_t *attack2[5] = { hud.attack2_icon, hud.attack2_icon_backdrop, hud.attack2_icon_value,
                               hud.attack2_icon_level, hud.attack2_icon_label };
    stbIniCache_t old_skin = game.config.map_skin, skin = { 0 };
    __typeof__(gi.Write) old_write = gi.Write;
    __typeof__(gi.unicast) old_unicast = gi.unicast;
    edict_t *unit;

    reset_entities(); setup_test_world();
    game.clients[0].ps.number = 0, game.clients[0].connected = true;
    g_edicts[0].client = &game.clients[0];
    FOR_LOOP(i, sizeof(hud.simple) / sizeof(frameDef_t *)) frames[i] = UI_Spawn(FT_FRAME, NULL);
    hud.simple.InfoPanelIconLabel_4 = UI_Spawn(FT_TEXT, hud.simple.SimpleInfoPanelIconFood);
    hud.simple.InfoPanelIconBackdrop = UI_Spawn(FT_TEXTURE, hud.simple.SimpleInfoPanelIconDamage);
    hud.simple.InfoPanelIconValue = UI_Spawn(FT_TEXT, hud.simple.SimpleInfoPanelIconDamage);
    hud.simple.InfoPanelIconLevel = UI_Spawn(FT_TEXT, hud.simple.SimpleInfoPanelIconDamage);
    hud.simple.InfoPanelIconBackdrop_2 = UI_Spawn(FT_TEXTURE, hud.simple.SimpleInfoPanelIconArmor);
    hud.simple.InfoPanelIconValue_2 = UI_Spawn(FT_TEXT, hud.simple.SimpleInfoPanelIconArmor);
    hud.simple.InfoPanelIconLevel_2 = UI_Spawn(FT_TEXT, hud.simple.SimpleInfoPanelIconArmor);
    hud.attack2_icon = UI_Spawn(FT_FRAME, NULL);
    hud.attack2_icon_backdrop = UI_Spawn(FT_TEXTURE, hud.attack2_icon);
    hud.attack2_icon_value = UI_Spawn(FT_TEXT, hud.attack2_icon);
    hud.attack2_icon_level = UI_Spawn(FT_TEXT, hud.attack2_icon);
    hud.attack2_icon_label = UI_Spawn(FT_TEXT, hud.attack2_icon);
    T_ASSERT(Stb_IniCacheLoadBuffer(&skin, "[FrameDef]\nCOLON_FOOD=Essen:\nCOLON_FOOD_PROVIDED=Essen prod.:\n"));
    game.config.map_skin = skin;
    unit = unit_create(0, MAKEFOURCC('h','f','o','o'), &(vec2_t){ 0, 0 }, 0.0f);
    gi.Write = fdl_ignore_write, gi.unicast = fdl_ignore_unicast;
    UI_SendInfoPanel(&g_edicts[0], &unit, 1);
    gi.Write = old_write, gi.unicast = old_unicast;
    T_STREQ(hud.simple.InfoPanelIconLabel_4->Text, "Essen:");

    game.config.map_skin = old_skin;
    Stb_IniCacheFree(&skin);
    reset_entities();
    hud.simple = simple;
    hud.attack2_icon = attack2[0], hud.attack2_icon_backdrop = attack2[1], hud.attack2_icon_value = attack2[2];
    hud.attack2_icon_level = attack2[3], hud.attack2_icon_label = attack2[4];
    g_edicts[0].client = NULL;
    setup_test_world();
}

#endif
