#ifdef BZ_TESTS

#include "t_utils.h"
#include "../g_save.h"

static char const learned_remove_abilities[] =
    "ID;PWXL;N;E\nB;X13;Y4;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"BuffID1\"\n"
    "C;X5;K\"DataA1\"\nC;X6;K\"DataA2\"\nC;X7;K\"DataA3\"\n"
    "C;X8;K\"DataC1\"\nC;X9;K\"DataC2\"\nC;X10;K\"DataC3\"\nC;X11;K\"DataB1\"\n"
    "C;X12;K\"BuffID2\"\nC;X13;K\"BuffID3\"\n"
    "C;X1;Y2;K\"AUts\"\nC;X2;K\"AUts\"\nC;X3;K3\nC;X4;K\"BUts\"\n"
    "C;X5;K0.15\nC;X6;K0.25\nC;X7;K0.35\nC;X8;K3\nC;X9;K5\nC;X10;K7\nC;X12;K\"BUts\"\nC;X13;K\"BUts\"\n"
    "C;X1;Y3;K\"AUim\"\nC;X2;K\"AUim\"\nC;X3;K3\n"
    "C;X1;Y4;K\"Ainf\"\nC;X2;K\"Ainf\"\nC;X3;K1\nC;X11;K4\nE\n";

static char const learned_remove_units[] =
    "ID;PWXL;N;E\nB;X3;Y3;D0\n"
    "C;X1;Y1;K\"unitAbilID\"\nC;X2;K\"abilList\"\nC;X3;K\"heroAbilList\"\n"
    "C;X1;Y2;K\"Hpal\"\nC;X2;K\"\"\nC;X3;K\"AUts,AUim\"\n"
    "C;X1;Y3;K\"hfoo\"\nC;X2;K\"\"\nC;X3;K\"\"\nE\n";

static char const learned_remove_jass[] =
    "globals\n"
    "  unit array lords\n"
    "  unit installed = null\n"
    "endglobals\n"
    "function main takes nothing returns nothing\n"
    "  local integer i = 1\n"
    "  local integer n\n"
    "  loop\n"
    "    exitwhen i > 3\n"
    "    set lords[i] = CreateUnit(Player(0), 'Hpal', I2R(i)*128.0, 0.0, 0.0)\n"
    "    call SetHeroLevel(lords[i], 5, false)\n"
    "    call SelectHeroSkill(lords[i], 'AUim')\n"
    "    set n = 0\n"
    "    loop\n"
    "      exitwhen n == i\n"
    "      call SelectHeroSkill(lords[i], 'AUts')\n"
    "      set n = n + 1\n"
    "    endloop\n"
    "    call BJassAssert(GetUnitAbilityLevel(lords[i], 'AUts') == i, \"learned rank\")\n"
    "    call BJassAssert(GetUnitAbilityLevel(lords[i], 'BUts') == 1, \"carapace buff present\")\n"
    "    set i = i + 1\n"
    "  endloop\n"
    "  set installed = CreateUnit(Player(0), 'hfoo', 0.0, 128.0, 0.0)\n"
    "  call BJassAssert(UnitAddAbility(installed, 'AUim'), \"install ordinary ability\")\n"
    "  call BJassAssert(SetUnitAbilityLevel(installed, 'AUim', 2) == 2, \"rank script-added ability\")\n"
    "endfunction\n"
    "function remove_ranks takes nothing returns nothing\n"
    "  local integer i = 1\n"
    "  loop\n"
    "    exitwhen i > 3\n"
    "    call BlzSetUnitArmor(lords[i], 10.0)\n"
    "    call BJassAssert(BlzGetUnitArmor(lords[i]) == 10.0, \"set includes passive and buff armor\")\n"
    "    call BJassAssert(UnitRemoveAbility(lords[i], 'AUts'), \"remove learned Carapace\")\n"
    "    call BJassAssert(BlzGetUnitArmor(lords[i]) == 9.0 - 2.0*I2R(i), \"lose only Carapace armor\")\n"
    "    call BJassAssert(GetUnitAbilityLevel(lords[i], 'BUts') == 0, \"Carapace buff disappears\")\n"
    "    call BJassAssert(not UnitRemoveAbility(lords[i], 'AUts'), \"Carapace duplicate removal\")\n"
    "    call BJassAssert(GetHeroSkillPoints(lords[i]) == 4-i, \"no refund\")\n"
    "    call BJassAssert(GetUnitAbilityLevel(lords[i], 'AUim') == 1, \"other learned skill survives\")\n"
    "    set i = i + 1\n"
    "  endloop\n"
    "  call BJassAssert(UnitRemoveAbility(lords[1], 'AUim'), \"remove learned ordinary spell\")\n"
    "  call BJassAssert(not UnitRemoveAbility(lords[1], 'AUim'), \"ordinary duplicate removal\")\n"
    "  call BJassAssert(UnitRemoveAbility(installed, 'AUim'), \"remove ranked installed ability\")\n"
    "  call BJassAssert(not UnitRemoveAbility(installed, 'AUim'), \"installed duplicate removal\")\n"
    "  call BJassAssert(not UnitRemoveAbility(null, 'AUts'), \"null unit removal\")\n"
    "  call BJassAssert(not UnitRemoveAbility(installed, 'AUts'), \"absent ability removal\")\n"
    "endfunction\n"
    "function verify takes nothing returns nothing\n"
    "  call BJassAssert(GetUnitAbilityLevel(lords[1], 'AUim') == 0, \"learned ordinary rank gone\")\n"
    "  call BJassAssert(GetUnitAbilityLevel(installed, 'AUim') == 0, \"installed rank gone\")\n"
    "  call BJassAssert(GetUnitAbilityLevel(lords[3], 'AUts') == 0, \"Carapace rank gone\")\n"
    "  call BJassAssert(GetHeroSkillPoints(lords[3]) == 1, \"same remaining points\")\n"
    "  call BJassAssert(BlzGetUnitArmor(lords[3]) == 3.0, \"Carapace armor gone\")\n"
    "  call BJassAssert(UnitRemoveAbility(lords[3], 'Binf'), \"unrelated buff fallback remains available\")\n"
    "  call BJassAssert(BlzGetUnitArmor(lords[3]) == -1.0, \"separate contribution removed on demand\")\n"
    "  call SelectHeroSkill(lords[3], 'AUts')\n"
    "  call BJassAssert(GetUnitAbilityLevel(lords[3], 'AUts') == 1, \"relearn first rank\")\n"
    "  call BJassAssert(GetHeroSkillPoints(lords[3]) == 0, \"relearn costs one point\")\n"
    "  call BJassAssert(BlzGetUnitArmor(lords[3]) == 2.0, \"rank 1 armor restored\")\n"
    "endfunction\n";

TEST(wc3_jass_remove_learned_ability, removal_clears_ranks_and_passives_and_survives_reload) {
    setup_test_world();
    slkTestData_t *abilities = parse_slk_string(learned_remove_abilities);
    slkTestData_t *units = parse_slk_string(learned_remove_units);
    slkTestData_t *old_abilities = G_SetSLKRows("AbilityData", abilities);
    slkTestData_t *old_units = G_SetSLKRows("UnitAbilities", units);
    edict_t *rank_three = NULL;
    bool const ready = run_test_jass_reforged(learned_remove_jass);
    T_ASSERT(ready);
    if (ready) {
        FILTER_EDICTS(ent, ent->inuse && G_UnitAbilityLevel(ent, MAKEFOURCC('A', 'U', 't', 's')) == 3) {
            rank_three = ent;
            break;
        }
        T_NOT_NULL(rank_three);
        if (rank_three) {
            T_FEQ(S_SpikedCarapaceDamageReturn(rank_three, 100.0f), 35.0f, 0.001f);
            T_NOT_NULL(S_SpellApplyTimedStatusFromAbility(rank_three, MAKEFOURCC('A', 'i', 'n', 'f'), 1, "Binf", 60.0f));
            jass_callbyname(level.vm, "remove_ranks", false);
            T_ASSERT(!jass_rterror_pending(level.vm));
            T_FEQ(S_SpikedCarapaceDamageReturn(rank_three, 100.0f), 0.0f, 0.001f);
            cstring_t const path = Test_TempPath("wc3-remove-learned-ability.sav");
            T_ASSERT(WriteGame(path));
            jass_callbyname(level.vm, "verify", false);
            T_ASSERT(!jass_rterror_pending(level.vm));
            T_ASSERT(ReadGame(path));
            jass_callbyname(level.vm, "verify", false);
            T_ASSERT(!jass_rterror_pending(level.vm));
            remove(path);
        }
    }
    jass_rterror_clear(level.vm);
    G_SetSLKRows("UnitAbilities", old_units);
    G_SetSLKRows("AbilityData", old_abilities);
    free_slk_rows(units);
    free_slk_rows(abilities);
}

#endif
