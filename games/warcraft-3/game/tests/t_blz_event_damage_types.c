#ifdef BZ_TESTS
/* 1.31 damage-event type natives: BlzGetEventAttackType, BlzGetEventDamageType,
 * BlzGetEventWeaponType and their BlzSetEvent*Type setters across UnitDamageTarget
 * and natural weapon attacks. */
#include "test.h"
#include "../skills/s_skills.h"

bool run_test_jass_reforged(cstring_t src);
void reset_entities(void);
void setup_test_world(void);

TEST(wc3_blz_event_types, script_and_attack_damage_expose_attack_damage_and_weapon_types) {
    reset_entities();
    setup_test_world();
    T_ASSERT(run_test_jass_reforged(
        "globals\n"
        "  unit g_atk = null\n"
        "  unit g_vic = null\n"
        "  boolean g_saw_pierce_fire = false\n"
        "  boolean g_saw_override = false\n"
        "  boolean g_saw_melee = false\n"
        "endglobals\n"
        "function on_damaging takes nothing returns nothing\n"
        "  if BlzGetEventAttackType() == ATTACK_TYPE_PIERCE and BlzGetEventDamageType() == DAMAGE_TYPE_FIRE and BlzGetEventWeaponType() == WEAPON_TYPE_METAL_LIGHT_SLICE then\n"
        "    set g_saw_pierce_fire = true\n"
        "    call BJassAssert(BlzSetEventAttackType(ATTACK_TYPE_CHAOS), \"set attack type\")\n"
        "    call BJassAssert(BlzSetEventDamageType(DAMAGE_TYPE_DIVINE), \"set damage type\")\n"
        "    call BJassAssert(BlzSetEventWeaponType(WEAPON_TYPE_WOOD_HEAVY_BASH), \"set weapon type\")\n"
        "  endif\n"
        "endfunction\n"
        "function on_damaged takes nothing returns nothing\n"
        "  if BlzGetEventAttackType() == ATTACK_TYPE_CHAOS and BlzGetEventDamageType() == DAMAGE_TYPE_DIVINE and BlzGetEventWeaponType() == WEAPON_TYPE_WOOD_HEAVY_BASH then\n"
        "    set g_saw_override = true\n"
        "  endif\n"
        "  if BlzGetEventAttackType() == ATTACK_TYPE_MELEE and BlzGetEventDamageType() == DAMAGE_TYPE_NORMAL then\n"
        "    set g_saw_melee = true\n"
        "  endif\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local trigger t1 = CreateTrigger()\n"
        "  local trigger t2 = CreateTrigger()\n"
        "  set g_atk = CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 0.0)\n"
        "  set g_vic = CreateUnit(Player(1), 'hfoo', 64.0, 0.0, 0.0)\n"
        "  call TriggerRegisterPlayerUnitEvent(t1, Player(1), EVENT_PLAYER_UNIT_DAMAGING, null)\n"
        "  call TriggerAddAction(t1, function on_damaging)\n"
        "  call TriggerRegisterPlayerUnitEvent(t2, Player(1), EVENT_PLAYER_UNIT_DAMAGED, null)\n"
        "  call TriggerAddAction(t2, function on_damaged)\n"
        "  call UnitDamageTarget(g_atk, g_vic, 10.0, true, true, ATTACK_TYPE_PIERCE, DAMAGE_TYPE_FIRE, WEAPON_TYPE_METAL_LIGHT_SLICE)\n"
        "  call BJassAssert(g_saw_pierce_fire, \"expected ATTACK_TYPE_PIERCE / DAMAGE_TYPE_FIRE\")\n"
        "  call BJassAssert(g_saw_override, \"expected BlzSetEvent*Type override to reach DAMAGED\")\n"
        "  call UnitDamageTarget(g_atk, g_vic, 5.0, true, false, ATTACK_TYPE_MELEE, DAMAGE_TYPE_NORMAL, WEAPON_TYPE_WHOKNOWS)\n"
        "  call BJassAssert(g_saw_melee, \"expected ATTACK_TYPE_MELEE / DAMAGE_TYPE_NORMAL\")\n"
        "endfunction\n"));
}
#endif
