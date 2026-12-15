#ifdef BZ_TESTS
#include "t_ai_cast_boulder.h"
#include "t_utils.h"

/* Lost Temple's camp acquires a Footman before a later edict takes its creation scan (#2291).
 * A camp already fighting when the Banshee arrives must still draw Curse on that scan. */
static void curse_contact_run(bool fighting, bool hit) {
    static UnitAbilities_t const skills = { .abilList = "Acrs" };
    static char const data[] =
        "ID;PWXL;N;E\nB;X9;Y2;D0\n"
        "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"Cost1\"\nC;X5;K\"Cool1\"\n"
        "C;X6;K\"Rng1\"\nC;X7;K\"Dur1\"\nC;X8;K\"BuffID1\"\nC;X9;K\"DataA1\"\n"
        "C;X1;Y2;K\"Acrs\"\nC;X2;K\"Acrs\"\nC;X3;K\"air,ground,enemy,organic,neutral\"\n"
        "C;X4;K40\nC;X5;K1\nC;X6;K700\nC;X7;K120\nC;X8;K\"Bcrs\"\nC;X9;K0.33\nE\n";
    reset_entities();
    setup_test_world();
    level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    slkTestData_t *rows = parse_slk_string(data), *old = G_SetSLKRows("AbilityData", rows);
    T_ASSERT(G_TestPushAbilityConfig("[Acrs]\nOrder=curse\nOrderon=curseon\nOrderoff=curseoff\n"));
    edict_t *gnoll = boulder_unit("ngns", PLAYER_NEUTRAL_AGGRESSIVE, 120);
    edict_t *foot = boulder_unit("hfoo", 0, -350);
    gnoll->unit_state->attack1.range = 600;
    G_UnitAcquire(gnoll);
    T_ASSERT(S_UnitAttackTarget(gnoll) == foot);
    if (fighting) {
        level.time += FRAMETIME;
        level.framenum++;
    }
    if (hit) T_Damage(gnoll, foot, 10);
    edict_t *caster = boulder_unit("uban", 0, 550);
    edict_t *target = boulder_unit("hfoo", PLAYER_NEUTRAL_PASSIVE, 750);
    target->unit_state->attack1.type = ATK_NONE;
    target->runtime.acquisition_range = 0;
    UnitData_t casts = *caster->data.UnitData;
    casts.castPoint = 0.5f;
    caster->data.UnitData = &casts;
    caster->spawn_time = level.time;
    caster->data.UnitAbilities = &skills;
    caster->mana.value = caster->mana.max_value = 1000;
    T_ASSERT(G_SetUnitAutocast(caster, FS_SLKKey("Acrs"), true));
    ai_stand(caster);
    FOR_LOOP(i, 20) {
        level.time += FRAMETIME;
        level.framenum++;
        if (i == 9 && !fighting) T_ASSERT(unit_issuetargetorder(caster, "curse", target));
        G_RunEntities();
    }
    T_EQ(G_UnitStatusLevel(gnoll, FS_SLKKey("Bcrs")), fighting);
    T_EQ(G_UnitStatusLevel(target, FS_SLKKey("Bcrs")), !fighting);
    G_TestPopAbilityConfig();
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

TEST(wc3_curse_contact, a_new_camp_fight_does_not_consume_the_scripted_curse) { curse_contact_run(false, false); }
TEST(wc3_curse_contact, an_established_fight_draws_curse_at_creation) { curse_contact_run(true, false); }
TEST(wc3_curse_contact, a_hit_does_not_restart_the_fight) { curse_contact_run(true, true); }
#endif
