#ifdef BZ_TESTS
/* The Upgrade line of the selected unit's damage and armor tooltips. An upgrade's Name holds one name per level
 * (retail HumanUpgradeStrings.txt [Rhar]: Name=Iron Plating,Steel Plating,Mithril Plating), and the line printed the
 * whole list: "Upgrade: Iron Plating,Steel Plating,Mithril Plating - Level 0". It now names the upgrade by its first
 * name at every level, as the one example the data gives shows (InfoPanelStrings.fdf, UPGRADE_TOOLTIP "%s - Level %d",
 * commented "Iron Weapons - Level 2"). The upgrades and their names are the test's own. */
#include "test.h"
#include "../g_local.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void UI_TestSetDamageTooltip(frameDef_t *icon, edict_t *ent, attackType_t type, int32_t min_damage,
                             int32_t max_damage, float range, float cooldown, uint32_t upgrade,
                             float temporary_damage_bonus, float damage_base);
void UI_TestSetArmorTooltip(frameDef_t *icon, edict_t *ent, uint32_t type, float armor, float move_speed,
                            uint32_t upgrade);

#define ID_PLATE MAKEFOURCC('R','Q','p','l')
#define ID_SWORD MAKEFOURCC('R','Q','s','w')

static cstring_t const upgrade_names =
    "[RQpl]\nName=Iron Plating,Steel Plating,Mithril Plating\n"
    "[RQsw]\nName=\"Forged, Iron\",Steel Forged Swords,Mithril Forged Swords\n";

static bool tip_says(frameDef_t const *icon, cstring_t text) { return icon->Ubertip && strstr(icon->Ubertip, text); }

/* Armor: "Iron Plating - Level 0" before research and "Iron Plating - Level 2" after two levels; the other levels'
 * names never show. */
TEST(wc3_upgrade_tooltip_name, armor_upgrade_line_names_the_upgrade_once) {
    frameDef_t icon = { 0 };
    edict_t *foot;

    reset_entities(); setup_test_world();
    T_ASSERT(G_TestPushAbilityConfig(upgrade_names));
    memset(game.clients[0].tech, 0, sizeof(game.clients[0].tech));
    foot = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 0, 0);
    foot->s.player = game.clients[0].ps.number;
    UI_TestSetArmorTooltip(&icon, foot, 2, 2.0f, 270.0f, ID_PLATE);
    T_ASSERT(tip_says(&icon, "Upgrade: Iron Plating - Level 0"));
    T_ASSERT(!tip_says(&icon, "Steel Plating"));
    G_SetPlayerTechResearched(&game.clients[0], ID_PLATE, 2);
    UI_TestSetArmorTooltip(&icon, foot, 2, 4.0f, 270.0f, ID_PLATE);
    T_ASSERT(tip_says(&icon, "Upgrade: Iron Plating - Level 2"));
    T_ASSERT(!tip_says(&icon, "Steel Plating"));
    T_ASSERT(!tip_says(&icon, "Mithril Plating"));
    memset(game.clients[0].tech, 0, sizeof(game.clients[0].tech));
    G_TestPopAbilityConfig();
    reset_entities(); setup_test_world();
}

/* Damage: the same line; a first name in quotes keeps its comma. */
TEST(wc3_upgrade_tooltip_name, damage_upgrade_line_names_the_upgrade_once) {
    frameDef_t icon = { 0 };
    edict_t *foot;

    reset_entities(); setup_test_world();
    T_ASSERT(G_TestPushAbilityConfig(upgrade_names));
    memset(game.clients[0].tech, 0, sizeof(game.clients[0].tech));
    foot = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 0, 0);
    foot->s.player = game.clients[0].ps.number;
    G_SetPlayerTechResearched(&game.clients[0], ID_SWORD, 1);
    UI_TestSetDamageTooltip(&icon, foot, ATK_NORMAL, 12, 13, 90.0f, 1.35f, ID_SWORD, 0.0f, 0.0f);
    T_ASSERT(tip_says(&icon, "Upgrade: Forged, Iron - Level 1"));
    T_ASSERT(!tip_says(&icon, "Steel Forged Swords"));
    memset(game.clients[0].tech, 0, sizeof(game.clients[0].tech));
    G_TestPopAbilityConfig();
    reset_entities(); setup_test_world();
}
#endif
