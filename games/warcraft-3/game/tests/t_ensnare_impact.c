#ifdef BZ_TESTS
#include "t_utils.h"
#include "../skills/s_skills.h"

/* unit-buff-timers.j polls the ground buff at 100 ms intervals after EFFECT.
 * The duration starts on arrival. A recycled target cannot inherit a flying net. */
static void net_cast(uint32_t type, uint32_t duration, bool recycle) {
    uint32_t const code = MAKEFOURCC('A','e','n','s');
    reset_entities();
    setup_test_world();
    level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    slkTestData_t *rows = parse_slk_string(
        "ID;PWXL;N;E\nB;X7;Y2;D0\n"
        "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"Rng1\"\n"
        "C;X5;K\"Dur1\"\nC;X6;K\"HeroDur1\"\nC;X7;K\"BuffID1\"\n"
        "C;X1;Y2;K\"Aens\"\nC;X2;K\"Aens\"\nC;X3;K\"ground,air,enemy,neutral\"\nC;X4;K500\n"
        "C;X5;K12\nC;X6;K3\nC;X7;K\"Bena,Beng\"\nE\n");
    slkTestData_t *old = G_SetSLKRows("AbilityData", rows);
    T_ASSERT(G_TestPushAbilityConfig("[Aens]\nOrder=ensnare\nMissilespeed=1500\nMissileHoming=1\n"));
    edict_t *early = G_Spawn();
    edict_t *caster = alloc_test_unit(MAKEFOURCC('o','r','a','i'), 0, 0);
    edict_t *target = alloc_test_unit(type, 200, 0);
    caster->s.player = 0;
    target->s.player = PLAYER_NEUTRAL_PASSIVE;
    caster->svflags |= SVF_MONSTER;
    target->svflags |= SVF_MONSTER;
    caster->targtype = target->targtype = TARG_GROUND;
    caster->unit_state->ranks[0] = MAKE(heroability_t, .code = code, .level = 1);
    caster->health.value = target->health.value = 500;
    UnitData_t data = *caster->data.UnitData;
    data.castPoint = 0.1f;
    caster->data.UnitData = &data;
    caster->stand = unit_stand;
    unit_stand(caster);
    T_ASSERT(S_CastUnitTargetSpell(caster, code, target));
    /* Exercise a recycled slot both before and after the cast thinker. */
    edict_t *hole = duration == 12000 ? early : G_Spawn();
    G_FreeEdict(hole);
    hole->freetime = 0;
    level.time += FRAMETIME;
    G_RunEntities();
    /* Timer polls precede G_RunEntities. The first sees the launch frame's step. */
    T_ASSERT(hole->inuse && hole->movetype == MOVETYPE_FLYMISSILE);
    T_ASSERT(!S_UnitIsEnsnared(target));
    if (duration == 12000) {
        cstring_t file = Test_TempPath("wc3-net-flight.bin");
        T_ASSERT(WriteGame(file));
        hole->currentmove = NULL;
        T_ASSERT(ReadGame(file));
        T_NOT_NULL(hole->currentmove);
        remove(file);
    }
    if (recycle) target->spawn_time++;
    level.time += FRAMETIME;
    G_RunEntities();
    T_EQ(S_UnitIsEnsnared(target), !recycle);
    if (!recycle) {
        heroabilitystatus_t *buff = unit_findstatus(target, MAKEFOURCC('B','e','n','g'));
        T_NOT_NULL(buff);
        if (buff) T_EQ(buff->timestamp, 1200 + duration);
        level.time = 1200 + duration;
        G_RunEntities();
        T_ASSERT(!S_UnitIsEnsnared(target));
    }
    G_TestPopAbilityConfig();
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

TEST(wc3_ensnare_impact, footman) { net_cast(MAKEFOURCC('h','f','o','o'), 12000, false); }
TEST(wc3_ensnare_impact, paladin) { net_cast(MAKEFOURCC('H','p','a','l'), 3000, false); }
TEST(wc3_ensnare_impact, recycled_target) { net_cast(MAKEFOURCC('h','f','o','o'), 0, true); }
#endif
