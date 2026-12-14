#ifdef BZ_TESTS

/* Healing Spray's waves and its channel's end (issue #1385). 1.29.2 (build/retail/hspray*.j, an Alchemist ordered by
 * script to spray a paused, wounded Footman): with DataB (the interval) 1 s, the Footman's life rose by DataA at 0.79,
 * 1.79 and 2.79 s after EFFECT and ENDCAST came at 4.27 s; with DataB 2 s at 0.79, 2.79 and 4.79 s, ENDCAST at 7.27 s;
 * with the Footman 700 away instead of 212, the same. So wave k heals at EFFECT + 0.79 + k * DataB and the channel
 * ends at EFFECT + 1.27 + DataF * DataB. The engine healed at EFFECT + k * DataB and ended with the last wave. */

#include "t_utils.h"

#define HSPT_START 1000u // milliseconds; level.time when the test orders
#define HSPT_LIFE 120.0f // hit points; the Footman's before the spray, as the probe's
#define HSPT_HEAL 40.0f // hit points; DataA, each wave's heal
#define HSPT_INTERVAL 1.5f // seconds; DataB, non-stock (stock 1) so the interval is read from the data
#define HSPT_WAVES 3 // waves; DataF at level 1
#define HSPT_FRAMES 90u // frames; 9 s, past the channel's end

static char const hspt_abilities[] =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\nC;Y1;X4;K\"targs1\"\nC;Y1;X5;K\"Rng1\"\n"
    "C;Y1;X6;K\"Area1\"\nC;Y1;X7;K\"DataA1\"\nC;Y1;X8;K\"DataB1\"\nC;Y1;X9;K\"DataC1\"\nC;Y1;X10;K\"DataD1\"\n"
    "C;Y1;X11;K\"DataF1\"\nC;Y1;X12;K\"Cost1\"\n"
    "C;Y2;X1;K\"ANhs\"\nC;Y2;X2;K\"ANhs\"\nC;Y2;X3;K1\nC;Y2;X4;K\"friend,self,ground,air,organic\"\nC;Y2;X5;K800\n"
    "C;Y2;X6;K250\nC;Y2;X7;K40\nC;Y2;X8;K1.5\nC;Y2;X9;K6\nC;Y2;X10;K280\nC;Y2;X11;K3\nC;Y2;X12;K75\nE\n";
static char const hspt_profile[] = "[ANhs]\nOrder=healingspray\nMissilespeed=700\n";
static UnitAbilities_t const hspt_spells = { .abilList = "ANhs" };

static edict_t *hspt_unit(float x, float y) {
    edict_t *ent = alloc_test_unit(MAKEFOURCC('h','f','o','o'), x, y);
    ent->spawn_time = G_Time(); ent->svflags |= SVF_MONSTER; ent->s.player = 0; ent->targtype = TARG_GROUND;
    ent->health.max_value = 420.0f; ent->health.value = HSPT_LIFE;
    ent->mana.value = ent->mana.max_value = 500.0f;
    ent->stand = unit_stand; ent->die = unit_die; unit_stand(ent);
    return ent;
}

/* The first queued event of `type` for `unit` from ordinal `from`, as a level.time, or 0. */
static uint32_t hspt_event_time(edict_t *unit, EVENTTYPE type, uint32_t from, uint32_t const *times) {
    for (uint32_t i = from; i < level.events.write; i++)
        if (G_QueuedEvent(i)->type == type && G_QueuedEvent(i)->edict == unit) return times[i - from];
    return 0;
}

TEST(wc3_healing_spray_waves, waves_heal_late_by_the_interval_and_the_channel_outlasts_them) {
    slkTestData_t *rows = parse_slk_string(hspt_abilities), *old;
    uint32_t times[512] = {0}, heals[8] = {0}, nheal = 0, effect, endcast;
    uint32_t const from = level.events.write;
    vec2_t point;
    edict_t *caster, *pal;
    float life;

    reset_entities(); setup_test_world(); level.time = HSPT_START;
    old = G_SetSLKRows("AbilityData", rows);
    T_ASSERT(G_TestPushAbilityConfig(hspt_profile));
    caster = hspt_unit(0, 0), pal = hspt_unit(-150, 150);
    caster->health.value = caster->health.max_value;
    caster->data.UnitAbilities = &hspt_spells;
    point = pal->s.origin2;
    life = pal->health.value;
    T_ASSERT(unit_issueorder(caster, "healingspray", &point));
    /* A footman casts with no cast point, so EFFECT (and a wave the engine heals at once) can come inside the order */
    for (uint32_t i = from; i < level.events.write && i - from < 512; i++) times[i - from] = level.time;
    if (pal->health.value > life + HSPT_HEAL * 0.5f) heals[nheal++] = level.time;
    life = pal->health.value;
    FOR_LOOP(f, HSPT_FRAMES) {
        uint32_t const before = level.events.write;
        level.time += FRAMETIME, level.framenum++;
        G_RunEntities();
        for (uint32_t i = before; i < level.events.write && i - from < 512; i++) times[i - from] = level.time;
        if (pal->health.value > life + HSPT_HEAL * 0.5f && nheal < 8) heals[nheal++] = level.time;
        life = pal->health.value;
    }
    effect = hspt_event_time(caster, EVENT_PLAYER_UNIT_SPELL_EFFECT, from, times);
    endcast = hspt_event_time(caster, EVENT_PLAYER_UNIT_SPELL_ENDCAST, from, times);
    T_ASSERT(effect != 0);
    T_EQ(nheal, (uint32_t)HSPT_WAVES);
    FOR_LOOP(k, MIN(nheal, (uint32_t)HSPT_WAVES)) {
        /* wave k at EFFECT + 0.79 + k * DataB, on the first frame at or after it */
        uint32_t const due = effect + 790u + (uint32_t)(k * HSPT_INTERVAL * 1000.0f);
        T_ASSERT(heals[k] >= due && heals[k] < due + FRAMETIME);
    }
    {
        uint32_t const due = effect + 1270u + (uint32_t)(HSPT_WAVES * HSPT_INTERVAL * 1000.0f);
        T_ASSERT(endcast >= due && endcast < due + FRAMETIME);
    }
    G_TestPopAbilityConfig();
    reset_entities();
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

#endif
