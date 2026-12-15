#ifdef BZ_TESTS
#include "t_utils.h"

bool check_jass(cstring_t func);

static char const ide_rows[] =
    "ID;PWXL;N;EBB;Y2;X7\n"
    "C;Y1;X1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"Dur1\"\nC;X4;K\"DataA1\"\n"
    "C;X5;K\"DataB1\"\nC;X6;K\"DataC1\"\nC;X7;K\"BuffID1\"\n"
    "C;Y2;X1;K\"AOmi\"\nC;X2;K\"AOmi\"\nC;X3;K60\nC;X4;K1\nC;X5;K0\nC;X6;K2\nC;X7;K\"BOmi\"\nE\n";

static char const ide_script[] =
    "globals\n integer hits = 0\n boolean valid = true\nendglobals\n"
    "function RecordImage takes nothing returns nothing\n"
    "  set hits = hits + 1\n"
    "  set valid = valid and GetEventDamage() == 0.0 and IsUnitIllusion(GetEventDamageSource())\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    "  local trigger t = CreateTrigger()\n"
    "  local unit u = CreateUnit(Player(1), 'hfoo', 300, 0, 0)\n"
    "  call SetUnitUserData(u, 78)\n"
    "  call TriggerRegisterUnitEvent(t, u, EVENT_UNIT_DAMAGED)\n"
    "  call TriggerAddAction(t, function RecordImage)\n"
    "endfunction\n"
    "function CheckImage takes nothing returns nothing\n"
    "  call BJassAssert(hits == 2 and valid, \"one zero per image hit from the image\")\n"
    "endfunction\n";

/* hero-effects-orc.j (#1788) saw a damage event on every Mirror Image hit. */
TEST(wc3_image_events, zero_factor_still_notifies_the_attacked_unit) {
    reset_entities();
    setup_test_world();
    slkTestData_t *rows = parse_slk_string(ide_rows);
    slkTestData_t *old = G_SetSLKRows("AbilityData", rows);
    edict_t *victim = NULL, *image = NULL;
    T_ASSERT(run_test_jass(ide_script));
    FILTER_EDICTS(u, u->inuse && u->user_data == 78) victim = u;
    edict_t *caster = alloc_test_unit(FS_SLKKey("hfoo"), 0, 0);
    caster->health.value = caster->health.max_value = 300;
    caster->svflags |= SVF_MONSTER;
    abilityitem_t item = S_AbilityItem(FS_SLKKey("AOmi"));
    spellTarget_t target = { .type = SPELL_TARGET_NONE };
    abilityCall_t call = { .item = &item, .target = &target };
    T_ASSERT(S_AbilityMessage(caster, A_EXECUTE, &call));
    FILTER_EDICTS(u, u->inuse && u->owner == caster && (u->aiflags & AI_ILLUSION)) image = u;
    T_NOT_NULL(image);
    T_NOT_NULL(victim);
    if (image && victim) {
        victim->health.value = victim->health.max_value = 300;
        S_ResolveAttackHit(image, victim, 20);
        S_ResolveAttackHit(image, victim, 30);
        G_RunEventsNow();
        T_FEQ(victim->health.value, 300, 0.001f);
        T_ASSERT(check_jass("CheckImage"));
    }
    reset_entities();
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}
#endif
