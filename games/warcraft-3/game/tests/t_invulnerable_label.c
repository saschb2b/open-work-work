#ifdef BZ_TESTS
/* An invulnerable unit's armor line is UI\FrameDef\InfoPanelStrings.fdf's INVULNERABLE (#1880): the German 1.29.2
 * reads "|Cffff0000Unbesiegbar|R" there (War3xLocal.mpq) and drew "Unbesiegbar" in red under a Goblin Merchant
 * (tools/parity/probes/input-hud.j stage 18). The panel wrote an English "Invulnerable" of its own. The text here comes
 * from a map's war3mapSkin.txt [FrameDef], which every StringList lookup asks first, so a constant cannot pass. */
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "../hud/hud_local.h"

void reset_entities(void);
void setup_test_world(void);

static void inl_ignore_write(pfWriteType_t type, void const *value) { (void)type, (void)value; }
static void inl_ignore_unicast(edict_t *ent) { (void)ent; }

TEST(wc3_invulnerable_label, armor_line_reads_the_string_table) {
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
    T_ASSERT(Stb_IniCacheLoadBuffer(&skin, "[FrameDef]\nINVULNERABLE=|Cffff0000Unbesiegbar|R\n"));
    game.config.map_skin = skin;
    unit = unit_create(0, MAKEFOURCC('h','f','o','o'), &(vec2_t){ 0, 0 }, 0.0f);
    G_SetUnitFlag(unit, UNIT_FLAG_INVULNERABLE, true);
    gi.Write = inl_ignore_write, gi.unicast = inl_ignore_unicast;
    UI_SendInfoPanel(&g_edicts[0], &unit, 1);
    gi.Write = old_write, gi.unicast = old_unicast;
    T_STREQ(hud.simple.InfoPanelIconValue_2->Text, "|Cffff0000Unbesiegbar|R");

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
