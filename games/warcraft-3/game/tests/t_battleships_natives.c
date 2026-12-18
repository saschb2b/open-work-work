#ifdef BZ_TESTS
/* Natives exercised by Battleships Crossfire and similar Reforged/classic maps:
 * BlzCreate[Dead]Destructable[Z]WithSkin, GetAbilityEffect[ById], SetTextTagAge,
 * BlzGetAbilityIcon, and BlzUnitHideAbility. */
#include "test.h"
#include "t_utils.h"
#include "../skills/s_skills.h"

bool run_test_jass_reforged(cstring_t src);
void reset_entities(void);
void setup_test_world(void);

TEST(wc3_battleships_natives, destructable_with_skin_creates_live_and_dead_destructables) {
    static cstring_t const slk =
        "ID;PWXL;N;E\n"
        "C;Y1;X1;K\"DestructableID\"\n"
        "C;Y1;X2;K\"file\"\n"
        "C;Y1;X3;K\"category\"\n"
        "C;Y1;X4;K\"HP\"\n"
        "C;Y1;X5;K\"radius\"\n"
        "C;Y2;X1;K\"B004\"\n"
        "C;Y2;X2;K\"Doodads\\Test\\Test\"\n"
        "C;Y2;X3;K\"debris\"\n"
        "C;Y2;X4;K100\n"
        "C;Y2;X5;K16\n"
        "E\n";
    slkTestData_t *rows = parse_slk_string(slk);
    slkTestData_t *saved;
    uint32_t alive = 0, dead = 0;
    reset_entities();
    setup_test_world();
    saved = G_SetSLKRows("DestructableData", rows);
    T_ASSERT(run_test_jass_reforged(
        "function main takes nothing returns nothing\n"
        "  local destructable a = BlzCreateDestructableWithSkin('B004', 120.0, 240.0, 90.0, 1.0, 0, 'B004')\n"
        "  local destructable b = BlzCreateDestructableZWithSkin('B004', 220.0, 240.0, 50.0, 45.0, 1.0, 0, 'B004')\n"
        "  local destructable c = BlzCreateDeadDestructableWithSkin('B004', 320.0, 240.0, 0.0, 1.0, 0, 'B004')\n"
        "  local destructable d = BlzCreateDeadDestructableZWithSkin('B004', 420.0, 240.0, 30.0, 0.0, 1.0, 0, 'B004')\n"
        "  call BJassAssert(a != null and GetDestructableLife(a) > 0.0, \"a alive\")\n"
        "  call BJassAssert(b != null and GetDestructableLife(b) > 0.0, \"b alive\")\n"
        "  call BJassAssert(c != null and GetDestructableLife(c) <= 0.0, \"c dead\")\n"
        "  call BJassAssert(d != null and GetDestructableLife(d) <= 0.0, \"d dead\")\n"
        "endfunction\n"));
    FOR_LOOP(i, globals.num_edicts) {
        edict_t *e = globals.edicts + i;
        if (!e->inuse || e->class_id != MAKEFOURCC('B','0','0','4')) continue;
        if (M_IsDead(e)) dead++;
        else alive++;
    }
    T_EQ(alive, 2u);
    T_EQ(dead, 2u);
    G_SetSLKRows("DestructableData", saved);
    free_slk_rows(rows);
}

TEST(wc3_battleships_natives, get_ability_effect_reads_indexed_art_and_lightning) {
    static cstring_t const cfg =
        "[A0ef]\n"
        "Specialart=Abilities\\Spells\\First.mdl,Abilities\\Spells\\Second.mdl\n"
        "Missileart=Abilities\\Weapons\\Bolt.mdl\n"
        "LightningEffect=CLPB,DRAM\n";
    reset_entities();
    setup_test_world();
    T_ASSERT(G_TestPushAbilityConfig(cfg));
    T_ASSERT(run_test_jass_reforged(
        "function main takes nothing returns nothing\n"
        "  call BJassAssert(GetAbilityEffectById('A0ef', EFFECT_TYPE_SPECIAL, 0) == \"Abilities\\\\Spells\\\\First.mdl\", \"special 0\")\n"
        "  call BJassAssert(GetAbilityEffectById('A0ef', EFFECT_TYPE_SPECIAL, 1) == \"Abilities\\\\Spells\\\\Second.mdl\", \"special 1\")\n"
        "  call BJassAssert(GetAbilityEffectById('A0ef', EFFECT_TYPE_SPECIAL, 2) == \"Abilities\\\\Spells\\\\Second.mdl\", \"special 2\")\n"
        "  call BJassAssert(GetAbilityEffectById('A0ef', EFFECT_TYPE_SPECIAL, -1) == \"Abilities\\\\Spells\\\\Second.mdl\", \"special -1\")\n"
        "  call BJassAssert(GetAbilityEffectById('A0ef', EFFECT_TYPE_MISSILE, 0) == \"Abilities\\\\Weapons\\\\Bolt.mdl\", \"missile 0\")\n"
        "  call BJassAssert(GetAbilityEffectById('A0ef', EFFECT_TYPE_LIGHTNING, 0) == \"CLPB\", \"lightning 0\")\n"
        "  call BJassAssert(GetAbilityEffectById('A0ef', EFFECT_TYPE_LIGHTNING, 1) == \"DRAM\", \"lightning 1\")\n"
        "  call BJassAssert(GetAbilityEffectById('A0ef', EFFECT_TYPE_LIGHTNING, 2) == \"DRAM\", \"lightning 2\")\n"
        "endfunction\n"));
    G_TestPopAbilityConfig();
}

TEST(wc3_battleships_natives, set_text_tag_age_blz_ability_icon_and_hide_ability) {
    static cstring_t const cfg =
        "[A0ic]\n"
        "Art=ReplaceableTextures\\CommandButtons\\BTNCustomIcon.blp\n";
    reset_entities();
    setup_test_world();
    T_ASSERT(G_TestPushAbilityConfig(cfg));
    T_ASSERT(run_test_jass_reforged(
        "function main takes nothing returns nothing\n"
        "  local texttag tt = CreateTextTag()\n"
        "  local unit u = CreateUnit(Player(0), 'ewsp', 0.0, 0.0, 0.0)\n"
        "  call SetTextTagText(tt, \"+50\", 0.024)\n"
        "  call SetTextTagPos(tt, 0.0, 0.0, 10.0)\n"
        "  call SetTextTagPermanent(tt, false)\n"
        "  call SetTextTagAge(tt, 1.25)\n"
        "  call SetTextTagFadepoint(tt, 2.0)\n"
        "  call SetTextTagLifespan(tt, 3.0)\n"
        "  call BJassAssert(BlzGetAbilityIcon('A0ic') == \"ReplaceableTextures\\\\CommandButtons\\\\BTNCustomIcon.blp\", \"ability icon\")\n"
        "  call BJassAssert(BlzGetAbilityIcon(GetUnitTypeId(u)) == \"TestUI\\\\Textures\\\\solid_white.blp\", \"unit icon\")\n"
        "  call BJassAssert(BlzGetAbilityIcon('ZZZZ') == \"ReplaceableTextures\\\\CommandButtons\\\\BTNTemp.blp\", \"unknown icon\")\n"
        "  call BlzUnitHideAbility(u, 'A0ic', true)\n"
        "endfunction\n"));
    T_ASSERT(level.texttags[0].inuse);
    T_ASSERT(fabsf(level.texttags[0].age - 1.25f) < 0.001f);
    G_TestPopAbilityConfig();
}
#endif
