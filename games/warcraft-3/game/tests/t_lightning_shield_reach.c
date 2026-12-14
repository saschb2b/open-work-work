#ifdef BZ_TESTS

/* Lightning Shield (Alsh, the wand's AIls) as retail 1.29.2 deals it (#1546, probes lightning-shield-reach.j and
 * lightning-shield-sleep.j): half of DataA every 0.5 s, the first as the buff lands, to every unit whose
 * collision circle reaches into Area around the shielded unit, never to a sleeping creep, and with the shielded unit
 * as the damage source. The engine dealt all of DataA each second, centre to centre, woke the camp
 * it hit asleep and credited the caster, all read from Alsh's row whatever the cast's own alias. */

#include "t_utils.h"

#define LSR_AREA 150.0f // map units; the fixture's AIls Area1, not the stock 160, so only AIls's row can answer
#define LSR_TICK 15.0f  // hit points; half of the fixture's DataA1 (30), dealt each 0.5 s

static edict_t *lsr_killer;

static void lsr_die(edict_t *self, edict_t *attacker) { (void)self; lsr_killer = attacker; }

static edict_t *lsr_unit(float x, float y, uint32_t player) {
    edict_t *ent = alloc_test_unit(MAKEFOURCC('h','f','o','o'), x, y);
    ent->s.player = player; ent->svflags |= SVF_MONSTER; ent->targtype = TARG_GROUND;
    ent->movetype = MOVETYPE_STEP; ent->collision = 32.0f; ent->stand = unit_stand; ent->die = unit_die;
    ent->health.value = ent->health.max_value = 1000.0f;
    unit_stand(ent); gi.LinkEntity(ent);
    return ent;
}

static float lsr_lost(edict_t const *ent) { return 1000.0f - ent->health.value; }

static void lsr_run(edict_t *thinker, uint32_t until) {
    for (; level.time <= until; level.time += 100) G_RunEntity(thinker);
}

TEST(wc3_lightning_shield_reach, half_data_a_each_half_second_to_collision_reach_sparing_sleepers) {
    char const slk[] =
        "ID;PWXL;N;EBB;Y2;X7\n"
        "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"targs\"\nC;Y1;X4;K\"Dur1\"\n"
        "C;Y1;X5;K\"DataA1\"\nC;Y1;X6;K\"Area1\"\nC;Y1;X7;K\"BuffID1\"\n"
        "C;Y2;X1;K\"AIls\"\nC;Y2;X2;K\"Alsh\"\nC;Y2;X3;K\"ground,friend,enemy,neutral\"\nC;Y2;X4;K\"20\"\n"
        "C;Y2;X5;K\"30\"\nC;Y2;X6;K\"150\"\nC;Y2;X7;K\"Blsh\"\nE\n";
    slkTestData_t *rows, *old;
    edict_t *caster, *carrier, *reach, *beyond, *sleeper, *weak, *thinker = NULL;
    stbIniCache_t misc = game.config.misc;
    float const hour = G_GetTimeOfDay();
    abilityitem_t item;
    spellTarget_t st;
    reset_entities(); setup_test_world(); level.time = 1000;
    rows = parse_slk_string(slk); old = G_SetSLKRows("AbilityData", rows);
    game.config.misc = (stbIniCache_t){0};
    game.clients[PLAYER_NEUTRAL_AGGRESSIVE].jass.no_creep_sleep = 0;
    G_SetTimeOfDay(game.constants.duskTimeGameHours); G_UpdateTimeOfDay();
    caster = lsr_unit(2000, 0, 0);
    carrier = lsr_unit(0, 0, 0);
    reach = lsr_unit(LSR_AREA + 30.0f, 0, 1);  /* its 32 collision reaches 2 into the area */
    beyond = lsr_unit(0, LSR_AREA + 36.0f, 1); /* 4 short of it */
    sleeper = lsr_unit(-100, 0, PLAYER_NEUTRAL_AGGRESSIVE);
    ((sleep_t *)G_AddSleep(sleeper))->can_sleep = true;
    G_CreepGuardInit(sleeper); ai_stand(sleeper);
    T_ASSERT(G_UnitIsSleeping(sleeper));
    weak = lsr_unit(0, -100, 1);
    weak->health.value = 10.0f; weak->die = lsr_die; lsr_killer = NULL;
    item = S_AbilityItem(FS_SLKKey("AIls")); st = MAKE(spellTarget_t, .type = SPELL_TARGET_UNIT, .entity = carrier);
    S_AbilityMessage(caster, A_EXECUTE, &MAKE(abilityCall_t, .item = &item, .target = &st));
    T_ASSERT(S_UnitHasStatus(carrier, MAKEFOURCC('B','l','s','h')));
    FILTER_EDICTS(ent, ent->owner == carrier && ent->think == lsh_think) thinker = ent;
    T_NOT_NULL(thinker);
    T_FEQ(lsr_lost(reach), LSR_TICK, 0.001f); /* the first tick lands with the buff */
    T_ASSERT(lsr_killer == carrier); /* the shielded unit deals it */
    level.time += 100; lsr_run(thinker, 1400);
    T_FEQ(lsr_lost(reach), LSR_TICK, 0.001f);
    lsr_run(thinker, 1500);
    T_FEQ(lsr_lost(reach), 2.0f * LSR_TICK, 0.001f);
    lsr_run(thinker, 2000);
    T_FEQ(lsr_lost(reach), 3.0f * LSR_TICK, 0.001f);
    T_FEQ(lsr_lost(beyond), 0.0f, 0.001f);
    T_FEQ(lsr_lost(sleeper), 0.0f, 0.001f);
    T_ASSERT(G_UnitIsSleeping(sleeper));
    T_FEQ(lsr_lost(carrier), 0.0f, 0.001f);
    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
    Stb_IniCacheFree(&game.config.misc); game.config.misc = misc;
    G_SetTimeOfDay(hour); G_UpdateTimeOfDay();
    reset_entities(); setup_test_world();
}

#endif
