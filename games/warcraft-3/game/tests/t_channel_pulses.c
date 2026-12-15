#ifdef BZ_TESTS
#include "t_utils.h"
#include "../skills/s_channel_pulse.h"

/* The stationary groups in channel-intervals.j distinguish an independent
 * first hit from an independent interval between every pair of hits. */
static char const pulse_rows[] =
    "ID;PWXL;N;E\nB;X11;Y5;D0\n"
    "C;Y1;X1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"Rng1\"\n"
    "C;X5;K\"Area1\"\nC;X6;K\"Dur1\"\nC;X7;K\"HeroDur1\"\nC;X8;K\"DataA1\"\n"
    "C;X9;K\"DataB1\"\nC;X10;K\"BuffID1\"\nC;X11;K\"levels\"\n"
    "C;Y2;X1;K\"AUdd\"\nC;X2;K\"AUdd\"\nC;X3;K\"air,ground,structure,ward\"\nC;X4;K1000\n"
    "C;X5;K300\nC;X6;K35\nC;X7;K35\nC;X8;K0.04\nC;X9;K1\nC;X10;K\"BUdd\"\nC;X11;K1\n"
    "C;Y3;X1;K\"AEsf\"\nC;X2;K\"AEsf\"\nC;X3;K\"air,ground,enemy,structure\"\n"
    "C;X5;K1000\nC;X6;K45\nC;X7;K45\nC;X8;K50\nC;X9;K1.5\nC;X11;K1\n"
    "C;Y4;X1;K\"Afs1\"\nC;X2;K\"AEsf\"\nC;X3;K\"air,ground,enemy,structure\"\n"
    "C;X5;K1000\nC;X6;K45\nC;X7;K45\nC;X8;K50\nC;X9;K0.5\nC;X11;K1\n"
    "C;Y5;X1;K\"Afs2\"\nC;X2;K\"AEsf\"\nC;X3;K\"air,ground,enemy,structure\"\n"
    "C;X5;K1000\nC;X6;K45\nC;X7;K45\nC;X8;K50\nC;X9;K3\nC;X11;K1\nE\n";

static edict_t *pulse_unit(uint32_t player, float x) {
    edict_t *unit = alloc_test_unit(FS_SLKKey("hfoo"), x, 0);
    unit->s.player = player;
    unit->svflags |= SVF_MONSTER;
    unit->targtype = TARG_GROUND;
    unit->health.value = unit->health.max_value = 2000;
    unit->stand = unit_stand;
    unit_stand(unit);
    return unit;
}

static void pulse_advance(void) {
    level.time += FRAMETIME;
    level.framenum++;
    G_RunTimers();
    G_RunEntities();
}

static void pulse_group(cstring_t ability, uint32_t interval_ms) {
    enum { COUNT = 16 };
    static UnitAbilities_t const abilities = { .abilList = "AEsf,AUdd,Afs1,Afs2" };
    bool const stars = strcmp(ability, "AUdd") != 0;
    reset_entities();
    setup_test_world();
    level.time = 1000;
    FOR_LOOP(i, 2) ((mapInfo_t *)level.mapinfo)->players[i].playerType = kPlayerTypeHuman;
    slkTestData_t *rows = parse_slk_string(pulse_rows), *old = G_SetSLKRows("AbilityData", rows);
    edict_t *caster = pulse_unit(0, 0), *targets[COUNT];
    caster->mana.value = caster->mana.max_value = 500;
    caster->data.UnitAbilities = &abilities;
    FOR_LOOP(i, COUNT) targets[i] = pulse_unit(1, 400 + i * 5);
    G_SeedRandom(846);
    T_ASSERT(stars ? S_CastNoTargetSpell(caster, FS_SLKKey(ability)) :
                     S_CastPointTargetSpell(caster, FS_SLKKey(ability), &targets[0]->s.origin2));
    uint32_t first[COUNT] = {0}, last[COUNT] = {0}, hits[COUNT] = {0};
    uint32_t shortest = UINT32_MAX, longest = 0;
    FOR_LOOP(i, COUNT) T_FEQ(targets[i]->health.value, 2000, .001f);
    FOR_LOOP(step, 100) {
        float life[COUNT];
        FOR_LOOP(i, COUNT) life[i] = targets[i]->health.value;
        pulse_advance();
        FOR_LOOP(i, COUNT) {
            if (life[i] - targets[i]->health.value < 1) continue;
            T_FEQ(life[i] - targets[i]->health.value, stars ? 50 : 80, .1f);
            if (!hits[i]++) first[i] = G_Time() - 1000;
            else {
                uint32_t const interval = G_Time() - last[i];
                shortest = MIN(interval, shortest);
                longest = MAX(interval, longest);
            }
            last[i] = G_Time();
        }
    }
    uint32_t earliest = UINT32_MAX, latest = 0;
    FOR_LOOP(i, COUNT) {
        T_ASSERT(hits[i] >= 2);
        earliest = MIN(earliest, first[i]);
        latest = MAX(latest, first[i]);
    }
    T_ASSERT(earliest > 0 && earliest < latest);
    if (stars) {
        T_ASSERT(shortest < interval_ms && longest > interval_ms);
        T_ASSERT(shortest >= 100 && longest <= interval_ms + 1100);
        T_ASSERT(shortest + 900 >= interval_ms);
    } else {
        T_ASSERT(latest <= 1100);
        T_EQ(shortest, 1000u);
        T_EQ(longest, 1000u);
    }
    S_SpellCancelChannel(caster);
    pulse_advance();
    reset_entities();
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

TEST(wc3_channel_pulses, decay_keeps_each_recipients_own_second) { pulse_group("AUdd", 1000); }
TEST(wc3_channel_pulses, starfall_reschedules_individual_hits) { pulse_group("AEsf", 1500); }
TEST(wc3_channel_pulses, starfall_scales_with_the_authored_interval) {
    pulse_group("Afs1", 500);
    pulse_group("Afs2", 3000);
}

static edict_t *pulse_for(edict_t *target) {
    FILTER_EDICTS(p, p->inuse && p->think == S_ChannelPulseThink && p->goalentity == target) return p;
    return NULL;
}

TEST(wc3_channel_pulses, reload_repeats_remaining_stars_and_rejects_recycled_target) {
    static UnitAbilities_t const abilities = { .abilList = "AEsf" };
    cstring_t file = Test_TempPath("wc3-channel-stars.bin");
    reset_entities();
    setup_test_world();
    level.time = 2000;
    FOR_LOOP(i, 2) ((mapInfo_t *)level.mapinfo)->players[i].playerType = kPlayerTypeHuman;
    slkTestData_t *rows = parse_slk_string(pulse_rows), *old = G_SetSLKRows("AbilityData", rows);
    edict_t *caster = pulse_unit(0, 0), *target = pulse_unit(1, 150);
    caster->mana.value = caster->mana.max_value = 500;
    caster->data.UnitAbilities = &abilities;
    G_SeedRandom(846);
    T_ASSERT(S_CastNoTargetSpell(caster, FS_SLKKey("AEsf")));
    FOR_LOOP(i, 5) pulse_advance();
    edict_t *shot = pulse_for(target);
    T_NOT_NULL(shot);
    if (shot) {
        uint32_t const due = shot->freetime;
        uint32_t deadlines[60];
        float life[60];
        T_ASSERT(WriteGame(file));
        FOR_LOOP(i, 60) {
            pulse_advance();
            deadlines[i] = shot->freetime;
            life[i] = target->health.value;
        }
        T_ASSERT(life[59] <= 1900);
        T_ASSERT(ReadGame(file));
        T_ASSERT(pulse_for(target) == shot);
        T_EQ(shot->freetime, due);
        FOR_LOOP(i, 60) {
            pulse_advance();
            T_EQ(shot->freetime, deadlines[i]);
            T_FEQ(target->health.value, life[i], .001f);
        }
        uint32_t const spawn = target->spawn_time;
        G_FreeEdict(target);
        target->freetime = 0;
        edict_t *replacement = pulse_unit(1, 150);
        T_ASSERT(replacement == target);
        replacement->spawn_time = spawn;
        level.time = shot->freetime;
        S_ChannelPulseThink(shot);
        T_ASSERT(!shot->inuse);
        T_FEQ(replacement->health.value, 2000, .001f);
    }
    remove(file);
    reset_entities();
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}
#endif
