#ifdef BZ_TESTS
#include "t_utils.h"

bool check_jass(cstring_t func);

static char const cde_data[] =
    "ID;PWXL;N;EBB;Y2;X7\n"
    "C;Y1;X1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\n"
    "C;X4;K\"Cost1\"\nC;X5;K\"Cool1\"\nC;X6;K\"Rng1\"\nC;X7;K\"DataA1\"\n"
    "C;Y2;X1;K\"AUdc\"\nC;X2;K\"AUdc\"\nC;X3;K\"air,ground,organic,notself,invu,vuln,nonancient\"\n"
    "C;X4;K0\nC;X5;K0\nC;X6;K800\nC;X7;K200\nE\n";

static char const cde_script[] =
    "globals\n unit caster\n unit victim\n integer hits = 0\n real array amount\n boolean sources = true\nendglobals\n"
    "function RecordCoil takes nothing returns nothing\n"
    "  set sources = sources and GetEventDamageSource() == caster and GetTriggerUnit() == victim\n"
    "  set amount[hits] = GetEventDamage()\n"
    "  set hits = hits + 1\n"
    "  if hits == 3 and GetEventDamage() == 0.0 then\n"
    "    call RemoveUnit(victim)\n"
    "  endif\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    "  local trigger t = CreateTrigger()\n"
    "  set caster = CreateUnit(Player(0), 'hfoo', 0, 0, 0)\n"
    "  set victim = CreateUnit(Player(1), 'hfoo', 100, 0, 0)\n"
    "  call SetUnitUserData(caster, 11)\n"
    "  call SetUnitUserData(victim, 12)\n"
    "  call TriggerRegisterUnitEvent(t, victim, EVENT_UNIT_DAMAGED)\n"
    "  call TriggerAddAction(t, function RecordCoil)\n"
    "endfunction\n"
    "function CheckCoil takes nothing returns nothing\n"
    "  call BJassAssert(hits == 2 and amount[0] == 0.0 and amount[1] == 100.0 and sources, \"zero then damage from caster\")\n"
    "endfunction\n"
    "function CheckRemoval takes nothing returns nothing\n"
    "  call BJassAssert(hits == 3 and GetUnitTypeId(victim) == 0 and sources, \"removal at zero cancels damage\")\n"
    "endfunction\n";

static void cde_impact(edict_t *caster, edict_t *target, bool protected) {
    T_ASSERT(S_CastUnitTargetSpell(caster, FS_SLKKey("AUdc"), target));
    FILTER_EDICTS(ent, ent->inuse && ent->owner == caster && ent->movetype == MOVETYPE_FLYMISSILE) {
        if (protected) G_SetUnitFlag(target, UNIT_FLAG_INVULNERABLE, true);
        ent->currentmove->endfunc(ent);
        if (protected) G_SetUnitFlag(target, UNIT_FLAG_INVULNERABLE, false);
        return;
    }
    T_ASSERT(false);
}

/* combat-items-spells.j (#1788) reports zero and 100 at the same impact on a Footman. */
TEST(wc3_coil_events, zero_before_damage_and_removal_during_callback) {
    UnitAbilities_t abilities = { .abilList = "AUdc" };
    edict_t *caster = NULL, *target = NULL;
    reset_entities();
    setup_test_world();
    memset(level.alliances, 0, sizeof(level.alliances));
    FOR_LOOP(i, 2) ((mapInfo_t *)level.mapinfo)->players[i].playerType = kPlayerTypeHuman;
    slkTestData_t *rows = parse_slk_string(cde_data);
    slkTestData_t *old = G_SetSLKRows("AbilityData", rows);
    T_ASSERT(run_test_jass(cde_script));
    FILTER_EDICTS(unit, unit->inuse && unit->user_data == 11) caster = unit;
    FILTER_EDICTS(unit, unit->inuse && unit->user_data == 12) target = unit;
    T_NOT_NULL(caster);
    T_NOT_NULL(target);
    if (caster && target) {
        caster->data.UnitAbilities = &abilities;
        caster->health.value = caster->health.max_value = 500;
        caster->mana.value = caster->mana.max_value = 500;
        target->targtype = TARG_GROUND;
        target->unit_state->defense_type = 0;
        target->health.value = target->health.max_value = 500;
        cde_impact(caster, target, false);
        T_FEQ(target->health.value, 400, 0.001f);
        T_ASSERT(check_jass("CheckCoil"));
        cde_impact(caster, target, true);
        T_FEQ(target->health.value, 400, 0.001f);
        T_ASSERT(check_jass("CheckCoil"));
        cde_impact(caster, target, false);
        G_RunDeferredFrees();
        T_ASSERT(check_jass("CheckRemoval"));
    }
    reset_entities();
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}
#endif
