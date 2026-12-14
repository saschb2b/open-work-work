#ifdef BZ_TESTS
/* A structure's info panel has no "Status:" line (#1879). 1.29.2 (tools/parity/probes/input-hud.j stages 1 and 18)
 * ends a Town Hall's and a Goblin Merchant's panel after their stat lines, while a Footman, a Peasant and a Paladin
 * show "Status:" with or without a buff. The engine wrote the line under structures too. */
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "../hud/hud_local.h"

void reset_entities(void);
void setup_test_world(void);

static void ssl_ignore_write(pfWriteType_t type, void const *value) { (void)type, (void)value; }
static void ssl_ignore_unicast(edict_t *ent) { (void)ent; }

/* Player 0 selects `unit`; whether the panel's Status: label is written without text, as the client draws it. */
static bool ssl_status_hidden(edict_t *unit) {
    __typeof__(gi.Write) old_write = gi.Write;
    __typeof__(gi.unicast) old_unicast = gi.unicast;
    gi.Write = ssl_ignore_write, gi.unicast = ssl_ignore_unicast;
    UI_SendInfoPanel(&g_edicts[0], &unit, 1);
    gi.Write = old_write, gi.unicast = old_unicast;
    return !hud.buff_label.Text || !*hud.buff_label.Text;
}

TEST(wc3_structure_status_line, structures_have_no_status_line) {
    frameDef_t **frames = (frameDef_t **)&hud.simple;
    SimpleInfoPanel_t simple = hud.simple;
    frameDef_t *attack2[5] = { hud.attack2_icon, hud.attack2_icon_backdrop, hud.attack2_icon_value,
                               hud.attack2_icon_level, hud.attack2_icon_label };
    edict_t *hall, *foot;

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
    foot = unit_create(0, MAKEFOURCC('h','f','o','o'), &(vec2_t){ 0, 0 }, 0.0f);
    hall = unit_create(0, MAKEFOURCC('h','f','o','o'), &(vec2_t){ 500, 0 }, 0.0f);
    hall->s.flags |= EF_BUILDING;
    T_ASSERT(G_UnitIsStructure(hall));
    T_ASSERT(ssl_status_hidden(hall));
    T_ASSERT(!ssl_status_hidden(foot));
    T_ASSERT(ssl_status_hidden(hall));

    reset_entities();
    hud.simple = simple;
    hud.attack2_icon = attack2[0], hud.attack2_icon_backdrop = attack2[1], hud.attack2_icon_value = attack2[2];
    hud.attack2_icon_level = attack2[3], hud.attack2_icon_label = attack2[4];
    g_edicts[0].client = NULL;
    setup_test_world();
}

#endif
