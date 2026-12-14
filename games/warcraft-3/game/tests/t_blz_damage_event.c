#ifdef BZ_TESTS
/* 1.29/1.31 damage event natives: BlzSetEventDamage, BlzGetEventIsAttack,
 * BlzGetEventDamageTarget, and synchronous EVENT_PLAYER_UNIT_DAMAGING /
 * EVENT_PLAYER_UNIT_DAMAGED dispatch (including nested UnitDamageTarget). */
#include "test.h"
#include "t_utils.h"
#include "../skills/s_skills.h"

bool run_test_jass_reforged(cstring_t src);
void reset_entities(void);
void setup_test_world(void);

static edict_t *find_unit_by_class_and_player(uint32_t class_id, uint32_t player) {
    FOR_LOOP(i, globals.num_edicts) {
        edict_t *e = globals.edicts + i;
        if (e->inuse && e->class_id == class_id && e->s.player == player) return e;
    }
    return NULL;
}

TEST(wc3_blz_damage_event, set_event_damage_is_attack_and_target_modify_live_damage) {
    edict_t *attacker, *victim;
    reset_entities();
    setup_test_world();
    T_ASSERT(run_test_jass_reforged(
        "globals\n"
        "  unit g_atk = null\n"
        "  unit g_vic = null\n"
        "  boolean g_saw_attack = false\n"
        "  boolean g_saw_nonattack = false\n"
        "  boolean g_target_ok = false\n"
        "  real g_second_seen = 0.0\n"
        "  integer g_mode = 0\n"
        "  integer g_damaged_count = 0\n"
        "endglobals\n"
        "function on_damaging takes nothing returns nothing\n"
        "  if BlzGetEventDamageTarget() == g_vic then\n"
        "    set g_target_ok = true\n"
        "  endif\n"
        "  if g_mode == 2 then\n"
        "    call BlzSetEventDamage(0.0)\n"
        "  endif\n"
        "endfunction\n"
        "function on_damaged_1 takes nothing returns nothing\n"
        "  set g_damaged_count = g_damaged_count + 1\n"
        "  if BlzGetEventIsAttack() then\n"
        "    set g_saw_attack = true\n"
        "  else\n"
        "    set g_saw_nonattack = true\n"
        "  endif\n"
        "  if g_mode == 1 then\n"
        "    call BlzSetEventDamage(GetEventDamage() * 2.0)\n"
        "  endif\n"
        "endfunction\n"
        "function on_damaged_2 takes nothing returns nothing\n"
        "  set g_second_seen = GetEventDamage()\n"
        "endfunction\n"
        "function trigger_script_hits takes nothing returns nothing\n"
        "  set g_mode = 0\n"
        "  call UnitDamageTarget(g_atk, g_vic, 15.0, false, false, ATTACK_TYPE_NORMAL, DAMAGE_TYPE_NORMAL, WEAPON_TYPE_WHOKNOWS)\n"
        "endfunction\n"
        "function set_mode_block takes nothing returns nothing\n"
        "  set g_mode = 2\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local trigger t0 = CreateTrigger()\n"
        "  local trigger t1 = CreateTrigger()\n"
        "  local trigger t2 = CreateTrigger()\n"
        "  set g_atk = CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 0.0)\n"
        "  set g_vic = CreateUnit(Player(1), 'hpea', 64.0, 0.0, 0.0)\n"
        "  set g_mode = 1\n"
        "  call TriggerRegisterPlayerUnitEvent(t0, Player(1), EVENT_PLAYER_UNIT_DAMAGING, null)\n"
        "  call TriggerAddAction(t0, function on_damaging)\n"
        "  call TriggerRegisterPlayerUnitEvent(t1, Player(1), EVENT_PLAYER_UNIT_DAMAGED, null)\n"
        "  call TriggerAddAction(t1, function on_damaged_1)\n"
        "  call TriggerRegisterPlayerUnitEvent(t2, Player(1), EVENT_PLAYER_UNIT_DAMAGED, null)\n"
        "  call TriggerAddAction(t2, function on_damaged_2)\n"
        "endfunction\n"
        "function verify_all takes nothing returns nothing\n"
        "  call BJassAssert(g_target_ok, \"BlzGetEventDamageTarget\")\n"
        "  call BJassAssert(g_saw_attack, \"BlzGetEventIsAttack true for weapon hit\")\n"
        "  call BJassAssert(g_saw_nonattack, \"BlzGetEventIsAttack false for spell hit\")\n"
        "  call BJassAssert(g_second_seen == 15.0, \"second trigger saw script damage\")\n"
        "  call BJassAssert(g_damaged_count == 2, \"blocked lethal hit did not fire DAMAGED\")\n"
        "endfunction\n"));

    attacker = find_unit_by_class_and_player(MAKEFOURCC('h','f','o','o'), 0);
    victim = find_unit_by_class_and_player(MAKEFOURCC('h','p','e','a'), 1);
    T_NOT_NULL(attacker);
    T_NOT_NULL(victim);
    if (!attacker || !victim) return;
    victim->unit_state->armor_value = 0.0f;
    victim->health.value = victim->health.max_value = 500.0f;

    /* Attack hit of 20 is doubled to 40 by on_damaged_1 via BlzSetEventDamage. */
    S_ResolveAttackHit(attacker, victim, 20);
    T_FEQ(victim->health.value, 460.0f, 0.01f);

    /* Non-attack UnitDamageTarget(attack=false) deals 15 and sets BlzGetEventIsAttack == false. */
    jass_callbyname(level.vm, "trigger_script_hits", false);
    T_FEQ(victim->health.value, 445.0f, 0.01f);

    /* Blocking a lethal hit in EVENT_PLAYER_UNIT_DAMAGING via BlzSetEventDamage(0) keeps victim alive. */
    jass_callbyname(level.vm, "set_mode_block", false);
    S_ResolveAttackHit(attacker, victim, 1000);
    T_ASSERT(!M_IsDead(victim));
    T_FEQ(victim->health.value, 445.0f, 0.01f);

    jass_callbyname(level.vm, "verify_all", false);
    T_ASSERT(!jass_rterror_pending(level.vm));
}

TEST(wc3_blz_damage_event, nested_damage_preserves_outer_event_context) {
    edict_t *attacker, *victim, *bystander;
    reset_entities();
    setup_test_world();
    T_ASSERT(run_test_jass_reforged(
        "globals\n"
        "  unit g_atk = null\n"
        "  unit g_vic = null\n"
        "  unit g_other = null\n"
        "  boolean g_outer_ok = false\n"
        "endglobals\n"
        "function on_damaged takes nothing returns nothing\n"
        "  local real before\n"
        "  if BlzGetEventDamageTarget() == g_vic then\n"
        "    set before = GetEventDamage()\n"
        "    call UnitDamageTarget(g_atk, g_other, 10.0, false, false, ATTACK_TYPE_NORMAL, DAMAGE_TYPE_NORMAL, WEAPON_TYPE_WHOKNOWS)\n"
        "    if BlzGetEventDamageTarget() == g_vic and GetEventDamage() == before and BlzGetEventIsAttack() then\n"
        "      set g_outer_ok = true\n"
        "      call BlzSetEventDamage(before + 5.0)\n"
        "    endif\n"
        "  endif\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local trigger t = CreateTrigger()\n"
        "  set g_atk = CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 0.0)\n"
        "  set g_vic = CreateUnit(Player(1), 'hpea', 64.0, 0.0, 0.0)\n"
        "  set g_other = CreateUnit(Player(1), 'hfoo', 128.0, 0.0, 0.0)\n"
        "  call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_DAMAGED, null)\n"
        "  call TriggerAddAction(t, function on_damaged)\n"
        "endfunction\n"
        "function verify_nested takes nothing returns nothing\n"
        "  call BJassAssert(g_outer_ok, \"outer damage context survived nested UnitDamageTarget\")\n"
        "endfunction\n"));

    attacker = find_unit_by_class_and_player(MAKEFOURCC('h','f','o','o'), 0);
    victim = find_unit_by_class_and_player(MAKEFOURCC('h','p','e','a'), 1);
    bystander = find_unit_by_class_and_player(MAKEFOURCC('h','f','o','o'), 1);
    T_NOT_NULL(attacker); T_NOT_NULL(victim); T_NOT_NULL(bystander);
    if (!attacker || !victim || !bystander) return;
    victim->unit_state->armor_value = bystander->unit_state->armor_value = 0.0f;
    victim->health.value = victim->health.max_value = 500.0f;
    bystander->health.value = bystander->health.max_value = 500.0f;

    S_ResolveAttackHit(attacker, victim, 20);
    T_FEQ(bystander->health.value, 490.0f, 0.01f);
    T_FEQ(victim->health.value, 475.0f, 0.01f);
    jass_callbyname(level.vm, "verify_nested", false);
    T_ASSERT(!jass_rterror_pending(level.vm));
}
#endif
