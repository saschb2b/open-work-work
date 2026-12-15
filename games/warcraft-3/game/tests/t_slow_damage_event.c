#ifdef BZ_TESTS
#include "t_utils.h"

bool check_jass(cstring_t func);

/* unit-idle-acquire.j counts every EVENT_UNIT_DAMAGED. Slow's zero comes before Bslo,
 * while the shot it interrupted has yet to reach its damage point (#2269). */
static char const slow_event_script[] =
    "globals\n unit caster\n unit victim\n integer hits = 0\n boolean valid = true\nendglobals\n"
    "function RecordSlow takes nothing returns nothing\n"
    " set hits = hits + 1\n"
    " set valid = valid and GetEventDamageSource() == caster and GetTriggerUnit() == victim\n"
    " set valid = valid and GetEventDamage() == 0.0 and GetUnitAbilityLevel(victim, 'Bslo') == 0\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    " local trigger t = CreateTrigger()\n"
    " set caster = CreateUnit(Player(0), 'hfoo', 0, 0, 0)\n"
    " set victim = CreateUnit(Player(1), 'hfoo', 200, 0, 180)\n"
    " call SetUnitUserData(caster, 11)\n call SetUnitUserData(victim, 12)\n"
    " call TriggerRegisterUnitEvent(t, victim, EVENT_UNIT_DAMAGED)\n"
    " call TriggerAddAction(t, function RecordSlow)\nendfunction\n"
    "function CheckSlow takes nothing returns nothing\n"
    " call BJassAssert(valid and hits == 1, \"one zero before Slow\")\nendfunction\n";

TEST(wc3_slow_event, slow_interrupts_the_shot_and_notifies_before_the_buff) {
    static UnitAbilities_t const skills = { .abilList = "Aslo" };
    static char const data[] =
        "ID;PWXL;N;E\nB;X7;Y2;D0\n"
        "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"Cost1\"\n"
        "C;X5;K\"Rng1\"\nC;X6;K\"Dur1\"\nC;X7;K\"BuffID1\"\n"
        "C;X1;Y2;K\"Aslo\"\nC;X2;K\"Aslo\"\nC;X3;K\"ground,enemy\"\n"
        "C;X4;K50\nC;X5;K700\nC;X6;K60\nC;X7;K\"Bslo\"\nE\n";
    reset_entities();
    setup_test_world();
    memset(level.alliances, 0, sizeof(level.alliances));
    FOR_LOOP(i, 2) ((mapInfo_t *)level.mapinfo)->players[i].playerType = kPlayerTypeHuman;
    slkTestData_t *rows = parse_slk_string(data), *old = G_SetSLKRows("AbilityData", rows);
    T_ASSERT(G_TestPushAbilityConfig("[Aslo]\nOrder=slow\n"));
    T_ASSERT(run_test_jass(slow_event_script));
    edict_t *caster = NULL, *target = NULL;
    FILTER_EDICTS(u, u->inuse && u->user_data == 11) caster = u;
    FILTER_EDICTS(u, u->inuse && u->user_data == 12) target = u;
    T_ASSERT(caster && target);
    if (caster && target) {
        UnitData_t casts = *caster->data.UnitData;
        casts.castPoint = 0.45f;
        casts.castBackSwing = 1.0f;
        caster->data.UnitData = &casts;
        caster->data.UnitAbilities = &skills;
        caster->mana.value = caster->mana.max_value = 75;
        caster->unit_state->weaps_on = WC3_WEAPS_ON_SET | 1u;
        caster->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_MAGIC, .weapon = WPN_MISSILE,
            .damageBase = 10, .cooldown = 1.75f, .damagePoint = 0.75f, .range = 600,
            .targetsAllowed = WC3_TARGET_FLAG_GROUND, .projectile.speed = 900);
        target->targtype = TARG_GROUND;
        target->unit_state->attack1.type = ATK_NONE;
        target->health.value = target->health.max_value = 5000;
        order_attack(caster, target);
        T_ASSERT(S_UnitAttackTarget(caster) == target);
        attack_ranged(caster);
        FOR_LOOP(i, 15) {
            if (i == 5) {
                T_ASSERT(caster->unit_state->attack_hit_time > level.time);
                T_ASSERT(unit_issuetargetorder(caster, "slow", target));
            }
            level.time += FRAMETIME;
            level.framenum++;
            G_RunEntities();
        }
        T_ASSERT(S_UnitHasStatus(target, FS_SLKKey("Bslo")));
        T_EQ(target->health.value, 5000);
        T_ASSERT(check_jass("CheckSlow"));
    }
    reset_entities();
    G_TestPopAbilityConfig();
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}
#endif
