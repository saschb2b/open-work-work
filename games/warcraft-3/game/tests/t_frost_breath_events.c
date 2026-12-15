#ifdef BZ_TESTS
#include "t_utils.h"

bool check_jass(cstring_t func);

static char const fbe_rows[] =
    "ID;PWXL;N;E\nB;X5;Y2;D0\n"
    "C;Y1;X1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"Dur1\"\nC;X5;K\"BuffID1\"\n"
    "C;Y2;X1;K\"Afrb\"\nC;X2;K\"Afrb\"\nC;X3;K1\nC;X4;K10\nC;X5;K\"Bfro\"\nE\n";

TEST(wc3_frost_breath_events, first_hit_and_refresh_notify_after_damage) {
    static UnitAbilities_t const breath = { .abilList = "Afrb" };
    edict_t *wyrm = NULL, *victim = NULL;
    reset_entities();
    setup_test_world();
    slkTestData_t *rows = parse_slk_string(fbe_rows), *old = G_SetSLKRows("AbilityData", rows);
    T_ASSERT(run_test_jass(
        "globals\n unit w\n unit v\n integer hits = 0\n integer zeros = 0\n boolean valid = true\nendglobals\n"
        "function Record takes nothing returns nothing\n"
        " set valid = valid and GetEventDamageSource() == w and GetTriggerUnit() == v\n"
        " if GetEventDamage() == 0.0 then\n"
        "  set zeros = zeros + 1\n"
        "  set valid = valid and hits == zeros and GetUnitAbilityLevel(v, 'Bfro') == 1\n"
        " elseif hits == 0 then\n"
        "  set valid = valid and GetUnitAbilityLevel(v, 'Bfro') == 0\n  set hits = 1\n"
        " else\n  set hits = hits + 1\n endif\nendfunction\n"
        "function main takes nothing returns nothing\n local trigger t = CreateTrigger()\n"
        " set w = CreateUnit(Player(0), 'hfoo', 0, 0, 0)\n set v = CreateUnit(Player(1), 'hfoo', 100, 0, 0)\n"
        " call SetUnitUserData(w, 11)\n call SetUnitUserData(v, 12)\n"
        " call TriggerRegisterUnitEvent(t, v, EVENT_UNIT_DAMAGED)\n call TriggerAddAction(t, function Record)\nendfunction\n"
        "function Verify takes nothing returns nothing\n"
        " call BJassAssert(hits == 3, \"primary hits\")\n"
        " call BJassAssert(valid and zeros == 2, \"expected hit then frost on each Afrb impact\")\nendfunction\n"));
    FILTER_EDICTS(u, u->inuse && u->user_data == 11) wyrm = u;
    FILTER_EDICTS(u, u->inuse && u->user_data == 12) victim = u;
    T_ASSERT(wyrm && victim);
    if (wyrm && victim) {
        wyrm->data.UnitAbilities = &breath;
        wyrm->unit_state->attack1.weapon = WPN_MSPLASH;
        victim->health.value = victim->health.max_value = 500;
        victim->targtype = TARG_GROUND;
        S_ResolveAttackHit(wyrm, victim, 20);
        S_ResolveAttackHit(wyrm, victim, 20);
        T_ASSERT(S_UnitHasStatus(victim, FS_SLKKey("Bfro")));
        wyrm->data.UnitAbilities = NULL; /* The old slow alone must not notify. */
        S_ResolveAttackHit(wyrm, victim, 20);
        T_ASSERT(check_jass("Verify"));
    }
    reset_entities();
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}
#endif
