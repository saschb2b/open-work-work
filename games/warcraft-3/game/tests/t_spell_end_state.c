#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"
#include "../skills/s_skills.h"

/* unit-mana-regen.j reads Bloodlust directly after KillUnit. Berserk has the same lifetime. */
TEST(wc3_spell_end_state, death_removes_buffs_and_keeps_skills) {
    reset_entities();
    setup_test_world();
    level.time = 1000;
    edict_t *unit = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 128, 128);
    uint32_t const skill = MAKEFOURCC('A','b','s','k');
    unit->die = unit_die;
    G_SetHealth(unit, 100);
    unit->unit_state->ranks[0] = (heroability_t){ .code = skill, .level = 1 };
    T_NOT_NULL(S_SpellApplyTimedStatus(unit, "Bblo", 1, 60));
    T_NOT_NULL(S_SpellApplyTimedStatusFromAbility(unit, skill, 1, "Bbsk", 12));
    unit_die(unit, NULL);
    T_ASSERT(M_IsDead(unit));
    T_EQ(G_UnitStatusLevel(unit, MAKEFOURCC('B','b','l','o')), 0u);
    T_EQ(G_UnitStatusLevel(unit, MAKEFOURCC('B','b','s','k')), 0u);
    T_EQ(G_UnitAbilityLevel(unit, skill), 1u);
}

/* hero-effects-human.j and hero-effects-orc.j sample cooldown inside ENDCAST, then again after the order. */
static void ses_cast(uint32_t code, float point) {
    reset_entities();
    setup_test_world();
    level.time = 1000;
    slkTestData_t *rows = parse_slk_string(
        "ID;PWXL;N;E\nB;X7;Y3;D0\n"
        "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"Cost1\"\nC;X4;K\"Cool1\"\nC;X5;K\"Dur1\"\n"
        "C;X6;K\"BuffID1\"\nC;X7;K\"DataD1\"\n"
        "C;X1;Y2;K\"AHav\"\nC;X2;K\"AHav\"\nC;X3;K25\nC;X4;K37\nC;X5;K60\nC;X6;K\"BHav\"\n"
        "C;X1;Y3;K\"AOmi\"\nC;X2;K\"AOmi\"\nC;X3;K25\nC;X4;K37\nC;X5;K60\nC;X6;K\"BOmi\"\nC;X7;K0.5\nE\n");
    slkTestData_t *old = G_SetSLKRows("AbilityData", rows);
    edict_t *unit = alloc_test_unit(MAKEFOURCC('H','p','a','l'), 256, 256);
    UnitData_t data = *unit->data.UnitData;
    data.castPoint = point;
    unit->data.UnitData = &data;
    unit->s.player = 0;
    unit->stand = unit_stand;
    unit->svflags |= SVF_MONSTER;
    unit->health.value = unit->health.max_value = 650;
    unit->mana.value = unit->mana.max_value = 100;
    unit->unit_state->ranks[0] = (heroability_t){ .code = code, .level = 1 };
    T_ASSERT(run_test_jass_reforged(
        "globals\n integer ends = 0\n integer finishes = 0\n real cool = -1.0\n real mana = -1.0\nendglobals\n"
        "function observe takes nothing returns nothing\n"
        " if GetTriggerEventId() == EVENT_PLAYER_UNIT_SPELL_FINISH then\n"
        "  set finishes = finishes + 1\n else\n"
        "  set ends = ends + 1\n"
        "  set cool = BlzGetUnitAbilityCooldownRemaining(GetTriggerUnit(), GetSpellAbilityId())\n"
        "  set mana = GetUnitState(GetTriggerUnit(), UNIT_STATE_MANA)\n endif\nendfunction\n"
        "function verify takes nothing returns nothing\n"
        " call BJassAssert(ends == 1, \"one ENDCAST\")\n"
        " call BJassAssert(finishes == 0, \"no FINISH\")\n"
        " call BJassAssert(cool == 0.0, \"cooldown at ENDCAST\")\n"
        " call BJassAssert(mana == 75.0, \"paid at ENDCAST\")\nendfunction\n"
        "function main takes nothing returns nothing\n local trigger t = CreateTrigger()\n"
        " call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_SPELL_FINISH, null)\n"
        " call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_SPELL_ENDCAST, null)\n"
        " call TriggerAddAction(t, function observe)\nendfunction\n"));
    T_ASSERT(S_CastNoTargetSpell(unit, code));
    if (point) {
        level.time += 300;
        G_RunEntities();
    }
    G_RunEventsNow();
    jass_callbyname(level.vm, "verify", false);
    if (jass_rterror_pending(level.vm)) fprintf(stderr, "ENDCAST: %s\n", jass_rterror_message(level.vm));
    T_ASSERT(!jass_rterror_pending(level.vm));
    T_FEQ(S_SpellCooldownRemaining(unit, code), 37, 0.001f);
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
    reset_entities();
    setup_test_world();
}

TEST(wc3_spell_end_state, avatar) { ses_cast(MAKEFOURCC('A','H','a','v'), 0); }
TEST(wc3_spell_end_state, mirror_image) { ses_cast(MAKEFOURCC('A','O','m','i'), 0.3f); }
#endif
