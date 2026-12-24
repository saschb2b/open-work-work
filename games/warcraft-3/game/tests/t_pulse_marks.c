#ifdef BZ_TESTS
/*
 * t_pulse_marks.c - which of two sources of the same repeated area damage hurts a unit (#3202).
 *
 * 1.29.2 (tools/parity/probes/pulse-ranks.j, pulse-stack.j): the first source keeps the unit to itself, and an equal or a
 * weaker one does not hurt it. A stronger one takes the unit over with the pulse that finds it, which does no damage, and
 * hurts it from its next pulse on. Here every source hit.
 */
#include "t_utils.h"
#include "../skills/s_skills.h"

#define PLM_START 1000u // milliseconds; level.time as the first source starts
#define PLM_LIFE 5000.0f // hit points; more than any scene takes

/* Ranks 1 and 3 of each spell, no stock numbers. DataA: Immolation's damage, the waves of the other two, Flame Strike's
 * full damage and Earthquake's slow; DataB: a wave's damage, Flame Strike's interval, a building's loss a second. */
static char const plm_rows[] =
    "ID;PWXL;N;E\nB;X27;Y7;D0\n"
    "C;Y1;X1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"targs1\"\nC;X5;K\"targs3\"\nC;X6;K\"Dur1\"\nC;X7;K\"Dur3\"\n"
    "C;X8;K\"HeroDur1\"\nC;X9;K\"HeroDur3\"\nC;X10;K\"Area1\"\nC;X11;K\"Area3\"\nC;X12;K\"Rng1\"\nC;X13;K\"Rng3\"\n"
    "C;X14;K\"Cast1\"\nC;X15;K\"Cast3\"\nC;X16;K\"DataA1\"\nC;X17;K\"DataA3\"\nC;X18;K\"DataB1\"\nC;X19;K\"DataB3\"\n"
    "C;X20;K\"DataC1\"\nC;X21;K\"DataC3\"\nC;X22;K\"DataD1\"\nC;X23;K\"DataD3\"\nC;X24;K\"DataE1\"\nC;X25;K\"DataE3\"\n"
    "C;X26;K\"BuffID1\"\nC;X27;K\"BuffID3\"\n"
#define PLM_ROW(Y, CODE, TARGS, DUR, HERO, CAST, A1, A3, B1, B3, C1, C3, D, E1, E3, BUFF) \
    "C;Y" #Y ";X1;K\"" CODE "\"\nC;X2;K\"" CODE "\"\nC;X3;K3\nC;X4;K\"" TARGS "\"\nC;X5;K\"" TARGS "\"\nC;X6;K" #DUR "\nC;X7;K" #DUR "\n" \
    "C;X8;K" #HERO "\nC;X9;K" #HERO "\nC;X10;K200\nC;X11;K200\nC;X12;K900\nC;X13;K900\nC;X14;K" #CAST "\nC;X15;K" #CAST "\n" \
    "C;X16;K" #A1 "\nC;X17;K" #A3 "\nC;X18;K" #B1 "\nC;X19;K" #B3 "\nC;X20;K" #C1 "\nC;X21;K" #C3 "\nC;X22;K" #D "\nC;X23;K" #D "\n" \
    "C;X24;K" #E1 "\nC;X25;K" #E3 "\nC;X26;K\"" BUFF "\"\nC;X27;K\"" BUFF "\"\n"
    PLM_ROW(2, "AEim", "ground,enemy,neutral,organic", 0, 0, 0, 10, 23, 0, 0, 0, 0, 0, 0, 0, "BEim")
    PLM_ROW(3, "AHbz", "ground,enemy,structure", 0, 0, 1, 4, 4, 31, 53, 1, 1, 0.5, 0, 0, "BHbd,BHbz")
    PLM_ROW(4, "ANrf", "ground,enemy,structure", 3, 3, 1, 3, 3, 21, 37, 1, 1, 0.5, 5, 13, "BNrd,BNrf")
    PLM_ROW(5, "AHfs", "ground,enemy,structure", 3, 1, 1, 17, 39, 0.4, 0.4, 3, 7, 1, 0.7, 0.7, "BHfs")
    PLM_ROW(6, "AOeq", "ground,structure", 4, 4, 1, 0.5, 0.5, 47, 47, 0, 0, 0, 0, 0, "BOeq,BOea") "E\n";

static UnitBalance_t const plm_still = { .healthRegenType = "none" };

typedef struct {
    cstring_t code;
    uint32_t ranks[2]; /* of the first and the second source, 0 for none */
    uint32_t later;    /* milliseconds; the second's start after the first's */
    bool building;
} plmScene_t;

static edict_t *plm_unit(uint32_t player, float x, UnitAbilities_t const *skills) {
    edict_t *unit = alloc_test_unit(FS_SLKKey("hfoo"), x, 0.0f);
    if (skills) unit->data.UnitAbilities = skills;
    unit->s.player = player, unit->svflags |= SVF_MONSTER, unit->targtype = TARG_GROUND, unit->stand = unit_stand;
    unit->data.UnitBalance = &plm_still;
    unit->health.value = unit->health.max_value = PLM_LIFE;
    unit->mana.value = unit->mana.max_value = 1000.0f;
    unit->unit_state->armor_value = 0.0f, unit->unit_state->weaps_on = WC3_WEAPS_ON_SET; /* nobody fights */
    unit_stand(unit);
    unit->think = monster_think;
    return unit;
}

/* Source `n` goes to work on the target: an Immolation beside it, the others from afar. */
static void plm_source(plmScene_t const *scene, uint32_t n, edict_t *target) {
    static UnitAbilities_t skills;
    uint32_t const code = FS_SLKKey(scene->code);
    bool const lit = !strcmp(scene->code, "AEim");
    skills = (UnitAbilities_t){ .abilList = scene->code };
    edict_t *source = plm_unit(0, (lit ? 100.0f : 700.0f) * (n ? -1.0f : 1.0f), &skills);
    source->unit_state->ranks[0] = MAKE(heroability_t, .code = code, .level = scene->ranks[n]);
    T_ASSERT(lit ? S_CastNoTargetSpell(source, code) : S_CastPointTargetSpell(source, code, &target->s.origin2));
}

/* What the unit loses in nine seconds, frame by frame from the first source's start on: "0.1=10 1.6=23". */
static cstring_t plm_log(plmScene_t const *scene) {
    static char log[1024];
    char *end = log;
    reset_entities(); setup_test_world(); level.time = PLM_START;
    memset(level.alliances, 0, sizeof(level.alliances));
    FOR_LOOP(i, 2) ((mapInfo_t *)level.mapinfo)->players[i].playerType = kPlayerTypeHuman;
    slkTestData_t *rows = parse_slk_string(plm_rows), *old = G_SetSLKRows("AbilityData", rows);
    edict_t *target = plm_unit(1, 0.0f, NULL);
    if (scene->building) target->targtype = TARG_STRUCTURE, target->s.flags |= EF_BUILDING;
    log[0] = 0;
    for (uint32_t ms = 0; ms <= 9000; ms += FRAMETIME) {
        float const life = target->health.value;
        if (ms) level.time += FRAMETIME, level.framenum++, G_RunTimers(), G_RunEntities(), G_RunEvents();
        if (life - target->health.value > 0.01f && end < log + sizeof(log) - 32)
            end += snprintf(end, 32, "%s%.1f=%.0f", end > log ? " " : "", ms / 1000.0f, life - target->health.value);
        if (!ms) plm_source(scene, 0, target);
        if (ms == scene->later && scene->ranks[1]) plm_source(scene, 1, target);
    }
    reset_entities();
    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
    return log;
}

static void plm_check(plmScene_t const *scene, cstring_t expected) {
    cstring_t const log = plm_log(scene);
    if (strcmp(log, expected)) { T_STREQ(log, expected); T_STREQ(scene->code, "the pulses that hurt the unit"); }
}

/* The second one works as if it were not there, and the first alone does what both do. */
TEST(wc3_pulse_marks, an_equal_or_a_weaker_source_does_not_hurt) {
    static plmScene_t const scenes[] = {
        { "AEim", { 1, 1 }, 500 }, { "AEim", { 3, 1 }, 500 }, { "AHbz", { 1, 1 }, 300 }, { "AHbz", { 3, 1 }, 300 },
        { "ANrf", { 1, 1 }, 300 }, { "ANrf", { 3, 1 }, 300 }, { "AHfs", { 1, 1 }, 200 }, { "AHfs", { 3, 1 }, 200 },
        { "AOeq", { 1, 1 }, 300, true },
    };
    FOR_LOOP(i, sizeof(scenes) / sizeof(*scenes)) {
        char alone[1024], both[1024];
        plmScene_t one = scenes[i];
        one.ranks[1] = 0;
        strlcpy(alone, plm_log(&one), sizeof(alone));
        strlcpy(both, plm_log(scenes + i), sizeof(both));
        T_ASSERT(alone[0]);
        /* The second's last waves come after the first's end and find nobody's mark. */
        if (strncmp(both, alone, strlen(alone))) { T_STREQ(both, alone); T_STREQ(scenes[i].code, "hurts as one"); }
    }
}

/* The burn that Rain of Fire leaves (5, then 13) keeps its beat and takes the stronger rank. */
TEST(wc3_pulse_marks, a_stronger_source_takes_the_unit_over_without_damage) {
    plm_check(&(plmScene_t){ "AEim", { 1, 3 }, 500 }, "0.1=10 1.6=23 2.6=23 3.6=23 4.6=23 5.6=23 6.6=23 7.6=23 8.6=23");
    plm_check(&(plmScene_t){ "AHbz", { 1, 3 }, 300 }, "0.9=31 2.2=53 3.2=53 4.2=53");
    plm_check(&(plmScene_t){ "ANrf", { 1, 3 }, 300 }, "0.9=26 1.9=13 2.2=37 2.9=13 3.2=37 3.9=13 4.9=13");
    plm_check(&(plmScene_t){ "AHfs", { 1, 3 }, 200 }, "1.0=17 1.6=39 2.0=39 3.0=3 4.2=7");
}
#endif
