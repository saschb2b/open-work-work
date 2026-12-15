#ifdef BZ_TESTS
#include "t_utils.h"

#define FROST_NOVA_HERO_DEFENSE 5u
#define FROST_NOVA_CASTER_TAG 100u
#define FROST_NOVA_TARGET_TAG 200u

bool check_jass(cstring_t func);

static char const frost_nova_event_slk[] =
    "ID;PWXL;N;EBB;Y2;X13\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"targs\"\n"
    "C;Y1;X4;K\"Dur1\"\nC;Y1;X5;K\"HeroDur1\"\nC;Y1;X6;K\"Area1\"\n"
    "C;Y1;X7;K\"DataA1\"\nC;Y1;X8;K\"DataB1\"\nC;Y1;X9;K\"BuffID1\"\n"
    "C;Y1;X10;K\"Rng1\"\nC;Y1;X11;K\"Cost1\"\nC;Y1;X12;K\"Cool1\"\nC;Y1;X13;K\"levels\"\n"
    "C;Y2;X1;K\"AUfn\"\nC;Y2;X2;K\"AUfn\"\nC;Y2;X3;K\"ground,air,enemy,organic\"\n"
    "C;Y2;X4;K\"4\"\nC;Y2;X5;K\"2\"\nC;Y2;X6;K\"200\"\n"
    "C;Y2;X7;K\"50\"\nC;Y2;X8;K\"100\"\nC;Y2;X9;K\"Bfro\"\n"
    "C;Y2;X10;K\"800\"\nC;Y2;X11;K\"0\"\nC;Y2;X12;K\"0\"\nC;Y2;X13;K\"1\"\nE\n";

static char const frost_nova_event_script[] =
    "globals\n"
    "  unit array lich\n"
    "  unit array victim\n"
    "  unit outer = null\n"
    "  integer array count\n"
    "  real array amount\n"
    "  real array life\n"
    "  integer array buff\n"
    "  boolean sources = true\n"
    "  boolean areaFirst = true\n"
    "  boolean restored = false\n"
    "  boolean nestedAccepted = false\n"
    "  integer nestedCount = 0\n"
    "  integer ordinaryCount = 0\n"
    "  integer playerCanceled = 0\n"
    "endglobals\n"
    "function NovaDamage takes nothing returns nothing\n"
    "  local unit u = GetTriggerUnit()\n"
    "  local integer i = GetUnitUserData(u) - 200\n"
    "  local integer k = 4 * i + count[i]\n"
    "  set amount[k] = GetEventDamage()\n"
    "  set life[k] = GetWidgetLife(u)\n"
    "  set buff[k] = GetUnitAbilityLevel(u, 'Bfro')\n"
    "  set count[i] = count[i] + 1\n"
    "  set sources = sources and GetEventDamageSource() == lich[i / 2] and BlzGetEventDamageTarget() == u\n"
    "  if (i / 2) * 2 == i and count[i] == 3 then\n"
    "    set areaFirst = areaFirst and count[i + 1] == 1\n"
    "  endif\n"
    "  if i == 4 and amount[k] == 50.0 then\n"
    "    call BlzSetEventDamage(0.0)\n"
    "  endif\n"
    "  if (i == 6 and amount[k] == 0.0) or (i == 8 and amount[k] == 50.0) then\n"
    "    call RemoveUnit(u)\n"
    "  endif\n"
    "endfunction\n"
    "function OrdinaryDamage takes nothing returns nothing\n"
    "  set ordinaryCount = ordinaryCount + 1\n"
    "  if GetEventDamage() == 12.0 and GetEventDamageSource() == lich[0] then\n"
    "    set nestedAccepted = IssueTargetOrder(lich[2], \"frostnova\", victim[4])\n"
    "    set nestedCount = count[4]\n"
    "    set restored = GetEventDamage() == 12.0 and GetEventDamageSource() == lich[0]\n"
    "  endif\n"
    "endfunction\n"
    "function CancelOrdinaryDamage takes nothing returns nothing\n"
    "  if GetTriggerUnit() == outer and GetEventDamage() == 13.0 then\n"
    "    set playerCanceled = playerCanceled + 1\n"
    "    call BlzSetEventDamage(0.0)\n"
    "  endif\n"
    "endfunction\n"
    "function CastNovas takes nothing returns nothing\n"
    "  call BJassAssert(IssueTargetOrder(lich[0], \"frostnova\", victim[0]), \"Footman Nova order\")\n"
    "  call BJassAssert(IssueTargetOrder(lich[1], \"frostnova\", victim[2]), \"Paladin Nova order\")\n"
    "  call BJassAssert(IssueTargetOrder(lich[3], \"frostnova\", victim[6]), \"removal Nova order\")\n"
    "  call BJassAssert(IssueTargetOrder(lich[4], \"frostnova\", victim[8]), \"removal during area damage\")\n"
    "  call UnitDamageTarget(lich[0], outer, 12.0, false, false, ATTACK_TYPE_NORMAL, DAMAGE_TYPE_UNIVERSAL, null)\n"
    "  call UnitDamageTarget(lich[0], outer, 13.0, false, false, ATTACK_TYPE_NORMAL, DAMAGE_TYPE_UNIVERSAL, null)\n"
    "  call BJassAssert(nestedAccepted and ordinaryCount == 1 and restored, \"ordinary outer damage and source survive nesting\")\n"
    "  call BJassAssert(playerCanceled == 1, \"player damage callback can still cancel a hit\")\n"
    "endfunction\n"
    "function CheckNovas takes nothing returns nothing\n"
    "  call BJassAssert(count[0] == 3 and amount[0] == 0.0 and amount[1] == 50.0 and amount[2] == 100.0, \"Footman 0/50/100\")\n"
    "  call BJassAssert(count[2] == 3 and amount[8] == 0.0 and amount[9] == 35.0 and amount[10] == 70.0, \"Paladin 0/35/70\")\n"
    "  call BJassAssert(buff[0] == 0 and buff[1] == 0 and buff[2] == 1 and life[2] == 450.0, \"slow and area damage before target damage\")\n"
    "  call BJassAssert(count[1] == 1 and amount[4] == 50.0 and count[3] == 1 and amount[12] == 50.0, \"area-only neighbors\")\n"
    "  call BJassAssert(nestedCount == 3 and amount[16] == 0.0 and amount[17] == 50.0 and amount[18] == 100.0, \"nested Nova 0/50/100\")\n"
    "  call BJassAssert(buff[18] == 1 and life[18] == 500.0 and GetWidgetLife(victim[4]) == 400.0, \"cancel area damage only\")\n"
    "  call BJassAssert(count[6] == 1 and amount[24] == 0.0 and GetUnitTypeId(victim[6]) == 0, \"removed primary has no later hit\")\n"
    "  call BJassAssert(count[8] == 2 and amount[33] == 50.0 and GetUnitTypeId(victim[8]) == 0, \"area removal skips direct hit\")\n"
    "  call BJassAssert(count[7] == 1 and amount[28] == 50.0 and count[9] == 1 and amount[36] == 50.0 and sources and areaFirst, \"area pass, remaining neighbors and source\")\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    "  local trigger nova = CreateTrigger()\n"
    "  local trigger ordinary = CreateTrigger()\n"
    "  local trigger playerDamage = CreateTrigger()\n"
    "  local integer i = 0\n"
    "  local real x\n"
    "  loop\n"
    "    exitwhen i == 5\n"
    "    set x = -900.0 + 600.0 * i\n"
    "    set lich[i] = CreateUnit(Player(0), 'hfoo', x - 100.0, 0.0, 0.0)\n"
    "    call SetUnitUserData(lich[i], 100 + i)\n"
    "    set victim[2 * i] = CreateUnit(Player(1), 'hfoo', x, 0.0, 0.0)\n"
    "    set victim[2 * i + 1] = CreateUnit(Player(1), 'hfoo', x, 100.0, 0.0)\n"
    "    call SetUnitUserData(victim[2 * i], 200 + 2 * i)\n"
    "    call SetUnitUserData(victim[2 * i + 1], 201 + 2 * i)\n"
    "    call TriggerRegisterUnitEvent(nova, victim[2 * i], EVENT_UNIT_DAMAGED)\n"
    "    call TriggerRegisterUnitEvent(nova, victim[2 * i + 1], EVENT_UNIT_DAMAGED)\n"
    "    set i = i + 1\n"
    "  endloop\n"
    "  set outer = CreateUnit(Player(1), 'hfoo', -1800.0, 0.0, 0.0)\n"
    "  call SetUnitUserData(outer, 300)\n"
    "  call TriggerRegisterUnitEvent(ordinary, outer, EVENT_UNIT_DAMAGED)\n"
    "  call TriggerRegisterPlayerUnitEvent(playerDamage, Player(1), EVENT_PLAYER_UNIT_DAMAGED, null)\n"
    "  call TriggerAddAction(nova, function NovaDamage)\n"
    "  call TriggerAddAction(ordinary, function OrdinaryDamage)\n"
    "  call TriggerAddAction(playerDamage, function CancelOrdinaryDamage)\n"
    "endfunction\n";

TEST(wc3_frost_nova_events, primary_hits_and_nested_zero_events_have_independent_contexts) {
    static UnitAbilities_t const nova = { .abilList = "AUfn" };
    static UnitData_t const no_cast_point = {0};
    slkTestData_t *rows, *old;
    edict_t *outer = NULL;

    reset_entities(); setup_test_world(); level.time = 1000;
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = { -2048.0f, -2048.0f }, .max = { 2048.0f, 2048.0f }));
    memset(level.alliances, 0, sizeof(level.alliances));
    FOR_LOOP(i, 2) ((mapInfo_t *)level.mapinfo)->players[i].playerType = kPlayerTypeHuman;
    rows = parse_slk_string(frost_nova_event_slk);
    old = G_SetSLKRows("AbilityData", rows);
    T_ASSERT(run_test_jass_reforged(frost_nova_event_script));
    FILTER_EDICTS(unit, unit->inuse && unit->user_data >= FROST_NOVA_CASTER_TAG) {
        unit->health.value = unit->health.max_value = 500.0f;
        unit->svflags |= SVF_MONSTER;
        unit->targtype = TARG_GROUND;
        unit->unit_state->armor_value = 0.0f;
        unit->unit_state->defense_type = unit->user_data == FROST_NOVA_TARGET_TAG + 2 ? FROST_NOVA_HERO_DEFENSE : 0u;
        if (unit->user_data < FROST_NOVA_TARGET_TAG) {
            unit->data.UnitAbilities = &nova;
            unit->data.UnitWeapons = NULL;
            unit->data.UnitData = &no_cast_point;
            unit->mana.value = unit->mana.max_value = 300.0f;
        }
        if (unit->user_data == 300u) outer = unit;
    }
    T_NOT_NULL(outer);
    T_ASSERT(check_jass("CastNovas"));
    if (outer) T_FEQ(outer->health.value, 488.0f, 0.001f);
    G_RunDeferredFrees();
    T_ASSERT(check_jass("CheckNovas"));
    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
    reset_entities(); setup_test_world();
}
#endif
