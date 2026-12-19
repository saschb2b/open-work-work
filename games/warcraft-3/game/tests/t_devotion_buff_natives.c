#ifdef BZ_TESTS
#include "t_utils.h"

#define DBN_DEVOTION MAKEFOURCC('A', 'H', 'a', 'd')
#define DBN_INNER_FIRE MAKEFOURCC('B', 'i', 'n', 'f')

static char const dbn_rows[] =
    "ID;PWXL;N;EBB;Y2;X7\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\nC;Y1;X4;K\"Area1\"\n"
    "C;Y1;X5;K\"DataA1\"\nC;Y1;X6;K\"BuffID1\"\nC;Y1;X7;K\"targs1\"\n"
    "C;Y2;X1;K\"AHad\"\nC;Y2;X2;K\"AHad\"\nC;Y2;X3;K1\nC;Y2;X4;K900\n"
    "C;Y2;X5;K1.5\nC;Y2;X6;K\"BHad\"\nC;Y2;X7;K\"ground,friend,self\"\nE\n";

static void dbn_time(uint32_t time) {
    level.framenum++;
    level.time = time;
}

static edict_t *dbn_find_footman(float x) {
    FILTER_EDICTS(unit, unit->inuse && unit->class_id == MAKEFOURCC('h', 'f', 'o', 'o') &&
                  unit->s.origin2.x == x) return unit;
    return NULL;
}

static void dbn_call(cstring_t function) {
    jass_callbyname(level.vm, function, true);
    jass_runevents(level.vm);
    T_ASSERT(!jass_rterror_pending(level.vm));
}

TEST(wc3_devotion_buff_natives, counts_removes_and_reapplies_the_virtual_buff) {
    reset_entities();
    setup_test_world();
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = {-4096, -4096}, .max = {4096, 4096})); /* room for the far unit */
    slkTestData_t *rows = parse_slk_string(dbn_rows);
    slkTestData_t *old = G_SetSLKRows("AbilityData", rows);
    T_ASSERT(run_test_jass(
        "globals\n"
        "  unit target = null\n"
        "  unit other = null\n"
        "  unit control = null\n"
        "endglobals\n"
        "function main takes nothing returns nothing\n"
        "  set target = CreateUnit(Player(0), 'hfoo', 200.0, 0.0, 0.0)\n"
        "  set other = CreateUnit(Player(0), 'hfoo', 400.0, 0.0, 0.0)\n"
        "  set control = CreateUnit(Player(0), 'hfoo', 3000.0, 0.0, 0.0)\n"
        "endfunction\n"
        "function dbn_counts takes nothing returns nothing\n"
        "  call BJassAssert(UnitCountBuffsEx(target, true, false, false, false, false, true, false) == 1, \"positive aura count\")\n"
        "  call BJassAssert(UnitCountBuffsEx(target, false, true, false, false, false, true, false) == 0, \"negative aura count\")\n"
        "  call BJassAssert(UnitCountBuffsEx(target, true, false, true, false, false, true, false) == 0, \"magic and aura count\")\n"
        "  call BJassAssert(UnitCountBuffsEx(target, true, false, false, false, true, true, false) == 1, \"lifetime and aura count\")\n"
        "  call BJassAssert(UnitCountBuffsEx(target, true, false, false, false, false, true, true) == 0, \"auto-dispel and aura count\")\n"
        "  call BJassAssert(UnitCountBuffsEx(control, true, false, false, false, false, true, false) == 0, \"out of range\")\n"
        "endfunction\n"
        "function dbn_has takes nothing returns nothing\n"
        "  call BJassAssert(UnitHasBuffsEx(target, true, false, false, false, false, true, false), \"seen on recipient\")\n"
        "  call BJassAssert(not UnitHasBuffsEx(control, true, false, false, false, false, true, false), \"absent out of range\")\n"
        "endfunction\n"
        "function dbn_mixed takes nothing returns nothing\n"
        "  call BJassAssert(UnitCountBuffsEx(target, true, false, false, false, false, true, false) == 2, \"Devotion plus Inner Fire\")\n"
        "  call BJassAssert(UnitCountBuffsEx(target, true, false, true, false, false, true, false) == 1, \"Inner Fire only\")\n"
        "endfunction\n"
        "function dbn_remove takes nothing returns nothing\n"
        "  call UnitRemoveBuffs(target, true, false)\n"
        "  call UnitRemoveBuffsEx(other, true, false, false, false, false, true, false)\n"
        "  call BJassAssert(GetUnitAbilityLevel(target, 'BHad') == 0, \"direct removal\")\n"
        "  call BJassAssert(GetUnitAbilityLevel(other, 'BHad') == 0, \"filtered removal\")\n"
        "endfunction\n"
        "function dbn_remove_mixed takes nothing returns nothing\n"
        "  call UnitRemoveBuffsEx(target, true, false, false, false, false, true, false)\n"
        "  call BJassAssert(GetUnitAbilityLevel(target, 'Binf') == 0, \"untyped filter also clears Inner Fire\")\n"
        "  call BJassAssert(GetUnitAbilityLevel(target, 'BHad') == 0, \"untyped filter clears Devotion\")\n"
        "endfunction\n"));

    edict_t *source = alloc_test_unit(MAKEFOURCC('H', 'p', 'a', 'l'), 0.0f, 0.0f);
    edict_t *target = dbn_find_footman(200.0f);
    edict_t *other = dbn_find_footman(400.0f);
    edict_t *control = dbn_find_footman(3000.0f);
    T_NOT_NULL(target);
    T_NOT_NULL(other);
    T_NOT_NULL(control);
    if (target && other && control) {
        source->targtype = target->targtype = other->targtype = control->targtype = TARG_GROUND;
        source->svflags |= SVF_MONSTER;
        dbn_time(1000);
        source->unit_state->ranks[0] = MAKE(heroability_t, .code = DBN_DEVOTION, .level = 1);
        S_AuraProviderOwnershipChanged(source);
        dbn_time(1600);
        T_FEQ(S_DevotionArmorBonus(target), 1.5f, 0.001f);
        T_FEQ(S_DevotionArmorBonus(other), 1.5f, 0.001f);
        dbn_call("dbn_counts");

        dbn_time(2000);
        dbn_call("dbn_remove");
        T_FEQ(S_DevotionArmorBonus(target), 0.0f, 0.001f);
        T_FEQ(S_DevotionArmorBonus(other), 0.0f, 0.001f);
        dbn_time(3000);
        T_FEQ(S_DevotionArmorBonus(target), 0.0f, 0.001f);
        dbn_time(3100);
        T_FEQ(S_DevotionArmorBonus(target), 1.5f, 0.001f);
        T_FEQ(S_DevotionArmorBonus(other), 1.5f, 0.001f);

        T_ASSERT(unit_addtimedstatus(target, "Binf", 1, 10.0f));
        heroabilitystatus_t *inner_fire = unit_findstatus(target, DBN_INNER_FIRE);
        T_NOT_NULL(inner_fire);
        if (inner_fire) inner_fire->buff_flags |= WC3_STATUS_BUFF_POSITIVE | WC3_STATUS_BUFF_MAGICAL;
        dbn_call("dbn_mixed");
        T_EQ(S_DispelUnitMagic(target), 1);
        T_NULL(unit_findstatus(target, DBN_INNER_FIRE));
        T_FEQ(S_DevotionArmorBonus(target), 1.5f, 0.001f);
        dbn_call("dbn_has");
        T_ASSERT(unit_addtimedstatus(target, "Binf", 1, 10.0f));
        inner_fire = unit_findstatus(target, DBN_INNER_FIRE);
        if (inner_fire) inner_fire->buff_flags |= WC3_STATUS_BUFF_POSITIVE | WC3_STATUS_BUFF_MAGICAL;
        dbn_call("dbn_remove_mixed");
    }
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}
#endif
