#ifdef BZ_TESTS
#include "t_utils.h"

void attack_melee(edict_t *self);

/* Read an independent countdown from the damage trigger, just as a map script does (#2337, #2420). */
static void hc_pair(edict_t **source, edict_t **target) {
    reset_entities();
    setup_test_world();
    level.time = 1000;
    T_ASSERT(run_test_jass(
        "globals\n"
        "  timer clock = null\n"
        "  real at = 0.0\n"
        "  integer hits = 0\n"
        "  integer zeros = 0\n"
        "  unit victim = null\n"
        "endglobals\n"
        "function hit takes nothing returns nothing\n"
        "  if GetEventDamage() == 0.0 then\n" /* the hit for nothing a bolt lands with (#3103) */
        "    set zeros = zeros + 1\n"
        "    return\n"
        "  endif\n"
        "  set hits = hits + 1\n"
        "  set at = TimerGetElapsed(clock)\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local trigger t = CreateTrigger()\n"
        "  local unit u = CreateUnit(Player(1), 'hfoo', 150.0, 0.0, 0.0)\n"
        "  call PauseUnit(u, true)\n"
        "  set victim = u\n"
        "  call TriggerRegisterUnitEvent(t, u, EVENT_UNIT_DAMAGED)\n"
        "  call TriggerAddAction(t, function hit)\n"
        "  set clock = CreateTimer()\n"
        "  call TimerStart(clock, 5.0, false, null)\n"
        "endfunction\n"
        "function cancel takes nothing returns nothing\n"
        "  call RemoveUnit(victim)\n"
        "endfunction\n"
        "function cancelEarly takes nothing returns nothing\n"
        "  call TimerStart(CreateTimer(), 0.14, false, function cancel)\n"
        "endfunction\n"
        "function checkCancel takes nothing returns nothing\n"
        "  call BJassAssert(hits == 0, \"a removed unit took damage\")\n"
        "endfunction\n"
        "function checkShot takes nothing returns nothing\n"
        "  call BJassAssert(hits == 1 and R2I(at * 1000.0 + 0.5) == 170, \"instant shot at \" + R2S(at))\n"
        "endfunction\n"
        "function checkBolt takes nothing returns nothing\n"
        "  call BJassAssert(hits == 1 and zeros == 1 and R2I(at * 1000.0 + 0.5) == 150, \"bolt at \" + R2S(at))\n"
        "endfunction\n"));
    FILTER_EDICTS(u, u->inuse && u->class_id == MAKEFOURCC('h','f','o','o')) *target = u;
    T_NOT_NULL(*target);
    *source = alloc_test_unit(MAKEFOURCC('h','r','i','f'), (*target)->s.origin.x - 150, (*target)->s.origin.y);
    (*source)->unit_state->attack_target_spawn_time = (*target)->spawn_time;
    (*source)->s.player = 0;
    (*target)->targtype = TARG_GROUND;
    memset(level.alliances, 0, sizeof(level.alliances));
    (*source)->svflags |= SVF_MONSTER;
    (*source)->health.value = (*source)->health.max_value = 500;
    (*source)->stand = unit_stand;
    (*source)->think = monster_think;
    (*source)->goalentity = *target;
    (*target)->health.value = (*target)->health.max_value = 500;
}

static void hc_check(cstring_t name) {
    FOR_LOOP(i, 3) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunTimers();
        G_RunEntities();
    }
    jass_callbyname(level.vm, name, false);
    if (jass_rterror_pending(level.vm)) fprintf(stderr, "%s\n", jass_rterror_message(level.vm));
    T_ASSERT(!jass_rterror_pending(level.vm));
}

TEST(wc3_hit_clock, instant_shot_lands_at_the_damage_point) {
    edict_t *source = NULL, *target = NULL;
    hc_pair(&source, &target);
    source->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_PIERCE, .weapon = WPN_INSTANT,
        .range = 400, .cooldown = 1.5f, .damagePoint = 0.17f, .backswingPoint = 0.7f,
        .damageBase = 16, .numberOfDice = 1, .sidesPerDie = 1, .targetsAllowed = WC3_TARGET_FLAG_GROUND);
    attack_melee(source);
    hc_check("checkShot");
}

static void hc_bolt(void) {
    edict_t *source = NULL, *target = NULL;
    hc_pair(&source, &target);
    abilityitem_t item = S_AbilityItem(FS_SLKKey("AHtb"));
    spellTarget_t st = MAKE(spellTarget_t, .type = SPELL_TARGET_UNIT, .entity = target);
    T_ASSERT(S_AbilityMessage(source, A_EXECUTE, &MAKE(abilityCall_t, .item = &item, .target = &st)));
    FILTER_EDICTS(m, m->inuse && m->movetype == MOVETYPE_FLYMISSILE) {
        m->damage = 20;
        m->velocity = 1.0f;
    }
}

TEST(wc3_hit_clock, bolt_arrives_between_timer_expiries) {
    hc_bolt();
    hc_check("checkBolt");
}

TEST(wc3_hit_clock, earlier_timer_removes_the_bolt_target) {
    hc_bolt();
    jass_callbyname(level.vm, "cancelEarly", false);
    hc_check("checkCancel");
}
#endif
