#ifdef BZ_TESTS
/* A map that changes the damage table (war3mapMisc.txt DamageBonus*) and writes its own DAMAGETIP_* / ARMORTIP_*
 * texts in war3mapSkin.txt [FrameDef] shows those texts on the attack and armor icons, as 1.29.2 does. Pokemon
 * Defense FINAL renames every type ("200% to Fighter Type|n50% to Grass Type|n100% to rest."); the HUD replaced
 * them with its own multiplier table, which it keeps only for maps that change the table but leave the stock text. */
#include "test.h"
#include "../g_local.h"

void UI_TestFormatDamageTooltip(char *tip, size_t tip_size, char *body, size_t body_size,
                                attackType_t type, int32_t min_damage, int32_t max_damage,
                                float range, float cooldown, cstring_t upgrade_name,
                                uint32_t upgrade_level);
void UI_TestFormatArmorTooltip(char *tip, size_t tip_size, char *body, size_t body_size,
                               uint32_t type, float armor, float move_speed,
                               cstring_t upgrade_name, uint32_t upgrade_level);

TEST(wc3_infopanel_map_damage_tips, map_authored_tips_replace_the_multiplier_table) {
    char tip[256], body[1536];
    stbIniCache_t old_skin = game.config.map_skin, fake_skin = { 0 };
    bool const loaded = game.constants.combatConstantsLoaded;
    float old[8][8];
    static char const skin_text[] =
        "[FrameDef]\n"
        "DAMAGETIP_PIERCE=200% to Water Type|n50% to Normal Type\n"
        "ARMORTIP_NORMAL=200% to Fighter Type\n";

    memcpy(old, game.constants.damageBonus, sizeof(old));
    for (uint32_t attack = 0; attack < 8; ++attack)
        for (uint32_t defense = 0; defense < 8; ++defense) {
            game.constants.combatConstantsLoaded = false;
            game.constants.damageBonus[attack][defense] = G_AttackTypeDamageMultiplier(attack, defense);
        }
    game.constants.combatConstantsLoaded = true;
    game.constants.damageBonus[ATK_PIERCE][4] = 1.75f;
    game.constants.damageBonus[ATK_HERO][4] = 1.5f;
    T_ASSERT(Stb_IniCacheLoadBuffer(&fake_skin, skin_text));
    game.config.map_skin = fake_skin;

    UI_TestFormatDamageTooltip(tip, sizeof(tip), body, sizeof(body), ATK_PIERCE, 21, 36, 600.0f, 1.5f, NULL, 0);
    T_ASSERT(strstr(body, "200% to Water Type") != NULL);
    T_ASSERT(strstr(body, "Damage multipliers vs armor:") == NULL);
    UI_TestFormatArmorTooltip(tip, sizeof(tip), body, sizeof(body), 4, 6.0f, 270.0f, NULL, 0);
    T_ASSERT(strstr(body, "200% to Fighter Type") != NULL);
    T_ASSERT(strstr(body, "Incoming attack multipliers:") == NULL);
    /* A changed row whose text the map left alone keeps the computed table. */
    UI_TestFormatDamageTooltip(tip, sizeof(tip), body, sizeof(body), ATK_HERO, 21, 36, 600.0f, 1.5f, NULL, 0);
    T_ASSERT(strstr(body, "Damage multipliers vs armor:") != NULL);

    game.config.map_skin = old_skin;
    Stb_IniCacheFree(&fake_skin);
    game.constants.combatConstantsLoaded = loaded;
    memcpy(game.constants.damageBonus, old, sizeof(old));
}
#endif
