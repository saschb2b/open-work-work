#ifdef BZ_TESTS

#include "t_ai_cast_boulder.h"

/* #2267, #3255. The spells a creep opens a fight with, at the enemy its camp calls it against, that hits it or that it
 * sees by itself (tools/parity/probes/creep-opener.j). Targets are in hold position out of everybody's reach. Life
 * Drain takes 55 for 8 seconds as in 1.29.2, which is what its rule goes by. */
#define COF_ROW(y, alias, code, targs, range, data, dur) \
    "C;X1;Y" y ";K\"" alias "\"\nC;X2;K\"" code "\"\nC;X3;K\"" targs "\"\nC;X4;K75\nC;X5;K8\nC;X6;K" range "\n" \
    "C;X7;K" data "\nC;X8;K" dur "\nC;X9;K" dur "\n"
static char const cof_data[] = "ID;PWXL;N;E\nB;X9;Y11;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"Cost1\"\nC;X5;K\"Cool1\"\nC;X6;K\"Rng1\"\n"
    "C;X7;K\"DataA1\"\nC;X8;K\"Dur1\"\nC;X9;K\"HeroDur1\"\n"
    COF_ROW("2", "ACsl", "AUsl", "air,ground,enemy,organic,neutral", "800", "100", "2")
    COF_ROW("3", "ACcy", "Acyc", "ground,enemy,neutral,organic", "600", "100", "2")
    COF_ROW("4", "ACpu", "Aprg", "air,ground,ward,vuln,invu,tree", "700", "100", "2")
    COF_ROW("5", "ACtb", "ACtb", "air,ground,organic,enemy,neutral", "800", "100", "2")
    COF_ROW("6", "ACfb", "ANfb", "air,ground,organic,enemy,neutral", "800", "100", "2")
    COF_ROW("7", "ACcb", "AHtb", "air,ground,structure,enemy,neutral", "600", "100", "2")
    COF_ROW("8", "ACch", "ANch", "air,ground,nonhero,enemy,neutral", "700", "100", "2")
    COF_ROW("9", "ACdr", "ACdr", "air,ground,organic", "500", "55", "8")
    COF_ROW("10", "ACen", "Aens", "ground,air,enemy,nonhero,neutral", "500", "100", "2")
    COF_ROW("11", "ACpy", "Aply", "air,ground,nonhero,enemy,organic,neutral", "500", "100", "2") "E\n";
static char const cof_orders[] = "[ACsl]\nOrder=sleep\n[ACcy]\nOrder=cyclone\n[ACpu]\nOrder=purge\n"
    "[ACtb]\nOrder=creepthunderbolt\n[ACfb]\nOrder=firebolt\n[ACcb]\nOrder=thunderbolt\n[ACch]\nOrder=charm\n"
    "[ACdr]\nOrder=drain\n[ACen]\nOrder=ensnare\n[ACpy]\nOrder=polymorph\n";

typedef struct { slkTestData_t *rows, *old; float hour; } cofWorld_t;
/* How the caster comes by its enemy. COF_FOUND: it sees the enemy and calls the others; COF_MATE: it already fights as
 * another creep of its camp is hit. */
typedef enum { COF_CALLED, COF_HIT, COF_MATE, COF_FOUND } cofStart_t;

static cofWorld_t cof_begin(void) {
    cofWorld_t w = { .rows = parse_slk_string(cof_data), .hour = G_GetTimeOfDay() };
    reset_entities();
    setup_test_world();
    level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[PLAYER_NEUTRAL_AGGRESSIVE].playerType = kPlayerTypeNeutral;
    G_SetTimeOfDay(12);
    G_UpdateTimeOfDay();
    w.old = G_SetSLKRows("AbilityData", w.rows);
    T_ASSERT(G_TestPushAbilityConfig(cof_orders));
    return w;
}

static void cof_end(cofWorld_t w) {
    G_TestPopAbilityConfig();
    G_SetTimeOfDay(w.hour);
    G_UpdateTimeOfDay();
    reset_entities();
    G_SetSLKRows("AbilityData", w.old);
    free_slk_rows(w.rows);
}

static edict_t *cof_caster(cstring_t ability, float x) {
    static UnitAbilities_t skills[4];
    static uint32_t next;
    edict_t *caster = boulder_unit("ndth", PLAYER_NEUTRAL_AGGRESSIVE, x);
    skills[next %= 4] = MAKE(UnitAbilities_t, .abilList = ability);
    caster->data.UnitAbilities = skills + next++;
    caster->mana.value = caster->mana.max_value = 400;
    return caster;
}

static edict_t *cof_foe(cstring_t type, float x, float life) {
    static UnitBalance_t const hero = { .strength = 20 }, worker = { .type = "Peon" };
    edict_t *foe = boulder_unit(type, 0, x);
    if (!strcmp(type, "Hpal")) foe->data.UnitBalance = &hero;
    if (!strcmp(type, "hpea")) foe->data.UnitBalance = &worker;
    if (!strcmp(type, "hwtw")) { /* a Scout Tower, which has no weapon */
        foe->s.flags |= EF_BUILDING, foe->targtype = TARG_STRUCTURE;
        foe->data.UnitWeapons = NULL, foe->unit_state->attack1.type = ATK_NONE;
    }
    foe->collision = 31;
    foe->health.value = foe->health.max_value = life;
    gi.LinkEntity(foe);
    T_ASSERT(unit_issueimmediateorder(foe, "holdposition"));
    return foe;
}

/* Did the caster order its spell at the enemy as the fight began? */
static bool cof_opens(edict_t *finder, edict_t *caster, edict_t *foe, cofStart_t start) {
    if (start == COF_HIT) T_Damage(caster, foe, 10);
    else if (start == COF_FOUND) G_UnitAcquire(caster);
    else if (start == COF_CALLED) G_UnitAcquire(finder);
    else {
        order_attack(caster, foe);
        G_CreepGuardAutoCombat(caster);
        T_Damage(finder, foe, 10);
    }
    return G_GetIssuedOrderTarget(caster) == foe;
}

static bool cof_scene(cstring_t ability, cstring_t type, float life, bool company, cofStart_t start) {
    cofWorld_t const w = cof_begin();
    edict_t *finder = boulder_unit("ngno", PLAYER_NEUTRAL_AGGRESSIVE, 0);
    edict_t *caster = cof_caster(ability, start == COF_FOUND ? 0 : -450);
    if (start == COF_HIT) G_FreeEdict(finder);
    edict_t *foe = cof_foe(type, 450, life);
    if (company) cof_foe("hfoo", caster->s.origin2.x - 850, 420);
    bool const opens = cof_opens(finder, caster, foe, start);
    cof_end(w);
    return opens;
}

/* Whom a spell is for, and whether for the sake of another creep of the camp it is for a Hero alone. */
typedef struct { cstring_t ability; bool foot, worker, hero, only; } cofRow_t;
/* Footman (420 life), Peasant (220) and Paladin, 900 away and beyond each spell's range. */
static cofRow_t const cof_rows[] = {
    { "ACsl", true, false, true, true },
    { "ACcy", true, false, false },
    { "ACpu", true, true, true },
    { "ACtb", false, true, true, true },
    { "ACfb", false, true, true, true },
    { "ACcb", false, true, true, true },
    { "ACch", true, false, false },
    { "ACdr", true, true, false },
    { "ACen", false, false, false },
    { "ACpy", false, false, false },
};

TEST(wc3_creep_opener, each_spell_picks_its_enemies) {
    FOR_LOOP(i, sizeof(cof_rows) / sizeof(*cof_rows)) {
        cofRow_t const *row = cof_rows + i;
        FOR_LOOP(start, COF_FOUND) {
            T_EQ(cof_scene(row->ability, "hfoo", 420, true, start), row->foot);
            T_EQ(cof_scene(row->ability, "hpea", 220, true, start), row->worker);
            T_EQ(cof_scene(row->ability, "Hpal", 650, true, start), row->hero);
        }
    }
}

/* The caster sees the enemy itself, and the other creep of its camp beside it calls it. A bolt is then for a Hero alone,
 * and Sleep not for one with 420 life. Fix (#3255): ours kept every spell for a Hero then; 1.29.2 charmed, purged, drained
 * and whirled a Footman whom the caster had found (creep-opener.j, the rows "finds"). */
TEST(wc3_creep_opener, those_it_finds_are_for_most_of_its_spells) {
    FOR_LOOP(i, sizeof(cof_rows) / sizeof(*cof_rows)) {
        cofRow_t const *row = cof_rows + i;
        T_EQ(cof_scene(row->ability, "hfoo", 420, true, COF_FOUND), row->foot && !row->only);
        T_EQ(cof_scene(row->ability, "hpea", 220, true, COF_FOUND), row->worker && !row->only);
        T_EQ(cof_scene(row->ability, "Hpal", 650, true, COF_FOUND), row->hero);
    }
}

/* A Rock Golem with a mate `at` sees a Paladin. `leader` stands far off and makes the mate one of another camp. */
static bool cof_hero_found(float at, bool leader, bool paused) {
    cofWorld_t const w = cof_begin();
    if (leader) boulder_unit("ngno", PLAYER_NEUTRAL_AGGRESSIVE, -900);
    edict_t *mate = boulder_unit("nftb", PLAYER_NEUTRAL_AGGRESSIVE, at), *golem = cof_caster("ACtb", 0);
    edict_t *foe = cof_foe("Hpal", 450, 650);
    golem->collision = 32;
    gi.LinkEntity(golem);
    if (paused) G_SetUnitFlag(mate, UNIT_FLAG_PAUSED, true);
    G_UnitAcquire(golem);
    bool const casts = G_GetIssuedOrderTarget(golem) == foe;
    cof_end(w);
    return casts;
}

TEST(wc3_creep_opener, a_hero_it_finds_wants_a_mate_beside_the_caster) {
    T_ASSERT(cof_hero_found(-200, false, false));
    T_ASSERT(cof_hero_found(-200, false, true));
    T_ASSERT(cof_hero_found(-632, false, false));
    T_ASSERT(!cof_hero_found(-633, false, false));
    T_ASSERT(!cof_hero_found(-200, true, false));
}

TEST(wc3_creep_opener, bolts_go_at_units_between_150_and_250_life) {
    T_ASSERT(!cof_scene("ACfb", "hfoo", 149, false, COF_CALLED));
    T_ASSERT(cof_scene("ACfb", "hfoo", 150, false, COF_CALLED));
    T_ASSERT(cof_scene("ACfb", "hfoo", 250, false, COF_CALLED));
    T_ASSERT(!cof_scene("ACfb", "hfoo", 251, false, COF_CALLED));
}

/* Sleep wants two fighters within 1000 of the caster, to their edge. The one it goes at counts if it is that near. */
static bool cof_sleep(cstring_t const *types, float const *at, uint32_t count, cofStart_t start) {
    cofWorld_t const w = cof_begin();
    edict_t *finder = boulder_unit("ngno", PLAYER_NEUTRAL_AGGRESSIVE, 0), *caster = cof_caster("ACsl", -450);
    if (start == COF_HIT) G_FreeEdict(finder);
    edict_t *foe = NULL;
    FOR_LOOP(i, count) {
        edict_t *unit = cof_foe(types[i], at[i], 420);
        if (!i) foe = unit;
    }
    bool const opens = cof_opens(finder, caster, foe, start);
    cof_end(w);
    return opens;
}
#define COF_SLEEP(start, n, t, ...) cof_sleep((cstring_t const[]){ "hfoo", t, t }, (float const[]){ __VA_ARGS__ }, n, start)

TEST(wc3_creep_opener, sleep_wants_a_second_fighter_near) {
    FOR_LOOP(start, COF_MATE) {
        T_ASSERT(!COF_SLEEP(start, 1, "hfoo", 450));
        T_ASSERT(COF_SLEEP(start, 2, "hfoo", 450, -1481)); /* 1031 west of the caster, the Footman's radius is 31 */
        T_ASSERT(!COF_SLEEP(start, 2, "hfoo", 450, -1482));
        T_ASSERT(!COF_SLEEP(start, 2, "hpea", 450, -1300));
        T_ASSERT(!COF_SLEEP(start, 2, "hwtw", 450, -1300));
        T_ASSERT(COF_SLEEP(start, 2, "Hpal", 450, -1300));
    }
    /* The enemy itself is 1200 away: two others are needed. */
    T_ASSERT(!COF_SLEEP(COF_HIT, 2, "hfoo", 750, -1300));
    T_ASSERT(COF_SLEEP(COF_HIT, 3, "hfoo", 750, -1300, -1200));
}

/* The caster walks into its spell's range and casts. */
TEST(wc3_creep_opener, a_called_priest_walks_up_and_casts) {
    cofWorld_t const w = cof_begin();
    edict_t *finder = boulder_unit("ngno", PLAYER_NEUTRAL_AGGRESSIVE, 0), *priest = cof_caster("ACsl", -450);
    edict_t *foe = cof_foe("hfoo", 450, 420);
    cof_foe("hfoo", -1300, 420);
    finder->unitinfo.MoveSpeed = 0;
    G_UnitAcquire(finder);
    T_EQ(priest->mana.value, 400);
    FOR_LOOP(i, 12) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
        CM_ProcessPathJobs(65536);
        if (priest->mana.value < 400) break;
    }
    T_EQ(priest->mana.value, 325);
    T_ASSERT(unit_hasstatusstate(foe, WC3_STATUS_STATE_SLEEPING));
    T_ASSERT(priest->s.origin2.x > -410 && priest->s.origin2.x < -320); /* it stood 900 away, the spell reaches 800 */
    cof_end(w);
}

/* A spell and how much life the one it goes at has. */
typedef struct { cstring_t ability; float life; } cofShare_t;

/* Two fights 4000 apart. A spell at one enemy holds off the others for a second. */
static bool cof_after(cofShare_t const *first, cofShare_t const *second, uint32_t gap) {
    cofWorld_t const w = cof_begin();
    edict_t *caster[2], *foe[2];
    FOR_LOOP(i, 2) {
        float const x = i ? 2000 : -2000;
        cofShare_t const *spell = i ? second : first;
        caster[i] = cof_caster(spell->ability, x);
        foe[i] = cof_foe("hfoo", x + 300, spell->life);
        cof_foe("hfoo", x - 300, 420);
        order_attack(caster[i], foe[i]);
    }
    T_Damage(caster[0], foe[0], 10);
    T_ASSERT(G_GetIssuedOrderTarget(caster[0]) == foe[0]);
    level.time += gap;
    T_Damage(caster[1], foe[1], 10);
    bool const casts = G_GetIssuedOrderTarget(caster[1]) == foe[1];
    cof_end(w);
    return casts;
}

TEST(wc3_creep_opener, one_spell_a_second_for_all_creeps) {
    static cofShare_t const spells[] = {
        { "ACsl", 420 }, { "ACcy", 420 }, { "ACpu", 420 }, { "ACtb", 220 }, { "ACfb", 220 }, { "ACcb", 220 }, { "ACch", 420 },
        { "ACdr", 420 }, { "ACen", 800 },
    };
    FOR_LOOP(i, sizeof(spells) / sizeof(*spells)) {
        T_ASSERT(!cof_after(spells + i, spells, 999));
        T_ASSERT(cof_after(spells + i, spells, 1000));
        T_ASSERT(!cof_after(spells, spells + i, 999));
    }
}

#endif
