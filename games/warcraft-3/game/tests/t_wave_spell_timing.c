#ifdef BZ_TESTS

/* How long a wave spell channels and when its waves land (docs/games/warcraft-3/wave-spell-timing.md). Blizzard
 * and Rain of Fire share one field family (AbilityMetaData Hbz1..Hbz6: waves, damage, shards, building reduction,
 * burn, cap), and in every 1.29.2 row of it `Cast` is 1: one wave per second, the channel lasting waves x Cast.
 * Each test casts through the shared cast entry and runs whole simulation frames through G_RunEntities, the real
 * scheduler, recording the frame at which each wave lands (the thinker's remaining waves drop). */

#include "test.h"
#include "t_channel_clock.h"
#include "../skills/s_skills.h"

#define WV_START 1000u // milliseconds; level.time when every test casts
#define WV_FRAMES 120u // frames; 12 s, well past every fixture's channel
#define WV_LIFE 1000.0f // hit points; every unit's life, more than all waves of every fixture together

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

/* Rows shaped as 1.29.2's AbilityData.slk has them (empty target list, Cast, Dur, Area, DataA..F, EfctID, BuffID),
 * plus `Awvx`, a custom Blizzard with three waves 0.4 s apart and no Dur, so no constant can pass for the data. */
static char const wv_abilities[] =
    "ID;PWXL;N;E\nB;X16;Y7;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"Cast1\"\nC;X5;K\"Dur1\"\nC;X6;K\"HeroDur1\"\n"
    "C;X7;K\"Area1\"\nC;X8;K\"DataA1\"\nC;X9;K\"DataB1\"\nC;X10;K\"DataC1\"\nC;X11;K\"DataD1\"\nC;X12;K\"DataE1\"\n"
    "C;X13;K\"DataF1\"\nC;X14;K\"EfctID1\"\nC;X15;K\"BuffID1\"\nC;X16;K\"Rng1\"\n"
    "C;X1;Y2;K\"AHbz\"\nC;X2;K\"AHbz\"\nC;X3;K\"_\"\nC;X4;K1\nC;X5;K0\nC;X6;K0\n"
    "C;X7;K200\nC;X8;K6\nC;X9;K30\nC;X10;K6\nC;X11;K0.5\nC;X12;K0\nC;X13;K150\n"
    "C;X14;K\"XHbz\"\nC;X15;K\"BHbd,BHbz\"\nC;X16;K800\n"
    "C;X1;Y3;K\"ACbz\"\nC;X2;K\"AHbz\"\nC;X3;K\"_\"\nC;X4;K1\nC;X5;K0\nC;X6;K0\n"
    "C;X7;K200\nC;X8;K6\nC;X9;K15\nC;X10;K6\nC;X11;K0.5\nC;X12;K0\nC;X13;K\"-\"\n"
    "C;X14;K\"XHbz\"\nC;X15;K\"BHbd,BHbz\"\nC;X16;K800\n"
    "C;X1;Y4;K\"ANrf\"\nC;X2;K\"ANrf\"\nC;X3;K\"_\"\nC;X4;K1\nC;X5;K3\nC;X6;K3\n"
    "C;X7;K200\nC;X8;K6\nC;X9;K25\nC;X10;K6\nC;X11;K0.5\nC;X12;K5\nC;X13;K125\n"
    "C;X14;K\"XErf\"\nC;X15;K\"BNrd,BNrf\"\nC;X16;K800\n"
    "C;X1;Y5;K\"ACrf\"\nC;X2;K\"ANrf\"\nC;X3;K\"_\"\nC;X4;K1\nC;X5;K0\nC;X6;K0\n"
    "C;X7;K200\nC;X8;K6\nC;X9;K25\nC;X10;K6\nC;X11;K0.5\nC;X12;K0\nC;X13;K\"-\"\n"
    "C;X14;K\"XErf\"\nC;X15;K\"BNrd,BNrf\"\nC;X16;K800\n"
    "C;X1;Y6;K\"Awvx\"\nC;X2;K\"AHbz\"\nC;X3;K\"_\"\nC;X4;K0.4\nC;X5;K0\nC;X6;K0\n"
    "C;X7;K200\nC;X8;K3\nC;X9;K20\nC;X10;K2\nC;X11;K0.5\nC;X12;K0\nC;X13;K0\n"
    "C;X14;K\"XHbz\"\nC;X15;K\"BHbd,BHbz\"\nC;X16;K800\n"
    "E\n";

static UnitAbilities_t const wv_caster_abilities = { .abilList = "AHbz,ACbz,ANrf,ACrf,Awvx" };

/* What one cast did: the time each wave landed and the enemy's loss in that frame, the frames in which it lost
 * life with no wave (burns), and when the caster was let go. */
typedef struct {
    uint32_t waves[16], count, stray, released;
    float drops[16];
    bool cast;
} wvRun_t;

static edict_t *wv_unit(uint32_t player, float x) {
    edict_t *ent = alloc_test_unit(MAKEFOURCC('h','f','o','o'), x, 0);
    ent->spawn_time = G_Time(); ent->svflags |= SVF_MONSTER; ent->s.player = player; ent->targtype = TARG_GROUND;
    ent->health.value = ent->health.max_value = WV_LIFE;
    ent->mana.value = ent->mana.max_value = 1000;
    ent->stand = unit_stand; unit_stand(ent);
    return ent;
}

static edict_t *wv_thinker(edict_t *caster) {
    FILTER_EDICTS(ent, ent->owner == caster && ent->think && G_GetChannel(ent)) return ent;
    return NULL;
}

/* Casts `code` from a caster at the origin on an enemy 300 away and runs frames until `cancel_after` waves have
 * landed (then breaks the channel) or WV_FRAMES pass. Waves are read off the thinker's remaining count. */
static wvRun_t wv_cast(char const *code, edict_t **enemy, uint32_t cancel_after) {
    wvRun_t run = { 0 };
    edict_t *caster, *thinker;
    void (*think)(edict_t *);
    uint32_t left;
    bool alive = true;
    reset_entities(); setup_test_world(); level.time = WV_START;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    caster = wv_unit(0, 0);
    caster->data.UnitAbilities = &wv_caster_abilities;
    *enemy = wv_unit(1, 300);
    vec2_t point = (*enemy)->s.origin2;
    run.cast = S_CastPointTargetSpell(caster, FS_SLKKey(code), &point);
    thinker = wv_thinker(caster);
    if (!run.cast || !thinker) return run;
    think = thinker->think;
    /* Start from the row's DataA, so a wave issued inside the cast itself counts at WV_START. */
    left = (uint32_t)S_SpellData(FS_SLKKey(code), 1, 1);
    FOR_LOOP(i, WV_FRAMES + 1) {
        float const before = i ? (*enemy)->health.value : WV_LIFE;
        float drop;
        if (i) {
            level.time += FRAMETIME;
            level.framenum++;
            G_RunEntities();
        }
        drop = before - (*enemy)->health.value;
        /* The freed thinker's slot may be reused, by a burn thinker for one. A thinker that ends its channel in the
         * frame its last wave lands (Cast no longer than the shard fall) is gone before its count can be read. */
        alive = alive && thinker->inuse && thinker->think == think;
        if (alive && thinker->resources < left) {
            FOR_LOOP(k, left - thinker->resources)
                if (run.count < 16) run.drops[run.count] = drop, run.waves[run.count++] = G_Time();
            left = thinker->resources;
        } else if (!alive && left == 1 && drop > 0.0f) {
            run.drops[run.count] = drop, run.waves[run.count++] = G_Time();
            left = 0;
        } else if (drop > 0.0f) {
            run.stray++;
        }
        if (!run.released && !S_SpellIsChanneling(caster)) run.released = G_Time();
        if (cancel_after && run.count == cancel_after && S_SpellIsChanneling(caster)) S_SpellCancelChannel(caster);
    }
    return run;
}

/* Each wave one `interval` after the one before, the first at most one interval after the cast. */
static void wv_assert_spacing(wvRun_t const *run, uint32_t waves, uint32_t interval) {
    T_EQ(run->count, waves);
    if (!run->count) return;
    T_ASSERT(run->waves[0] >= WV_START && run->waves[0] <= WV_START + interval);
    for (uint32_t i = 1; i < run->count; i++)
        T_EQ(run->waves[i] - run->waves[i - 1], interval);
}

/* Each wave counted hit the enemy once, all alike, and nothing hurt it between waves. */
static void wv_assert_hits(wvRun_t const *run) {
    T_EQ(run->stray, 0u);
    FOR_LOOP(i, run->count) {
        T_ASSERT(run->drops[i] > 1.0f);
        T_FEQ(run->drops[i], run->drops[0], .1f); /* the Footman's 0.5/s regeneration, once wounded */
    }
}

/* Stock level 1 Blizzard: six waves one second apart (Cast 1), each landing 0.9 s after its shards, and the caster
 * free after waves x Cast = 6 s. Each wave hits the enemy once. */
TEST(wc3_wave_spell_timing, blizzard_six_waves_one_second_apart_channel_six_seconds) {
    slkTestData_t *rows = parse_slk_string(wv_abilities), *old = G_SetSLKRows("AbilityData", rows);
    edict_t *enemy;
    wvRun_t run = wv_cast("AHbz", &enemy, 0);
    T_ASSERT(run.cast);
    wv_assert_spacing(&run, 6, 1000);
    T_EQ(run.waves[0], WV_START + 900); /* the first shards fall at the cast, their damage 0.9 s later (1.29.2) */
    T_EQ(run.released, WV_START + 6000);
    wv_assert_hits(&run);
    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
}

/* The creep alias keeps the same timing from its own row. */
TEST(wc3_wave_spell_timing, creep_blizzard_six_waves_one_second_apart) {
    slkTestData_t *rows = parse_slk_string(wv_abilities), *old = G_SetSLKRows("AbilityData", rows);
    edict_t *enemy;
    wvRun_t run = wv_cast("ACbz", &enemy, 0);
    T_ASSERT(run.cast);
    wv_assert_spacing(&run, 6, 1000);
    T_EQ(run.released, WV_START + 6000);
    wv_assert_hits(&run);
    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
}

/* A custom row's Cast is the interval: three waves 0.4 s apart, the channel 1.2 s. */
TEST(wc3_wave_spell_timing, blizzard_interval_is_the_rows_cast) {
    slkTestData_t *rows = parse_slk_string(wv_abilities), *old = G_SetSLKRows("AbilityData", rows);
    edict_t *enemy;
    wvRun_t run = wv_cast("Awvx", &enemy, 0);
    T_ASSERT(run.cast);
    wv_assert_spacing(&run, 3, 400);
    T_EQ(run.released, WV_START + 1200);
    wv_assert_hits(&run);
    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
}

/* Breaking the channel after two waves leaves two: no shards already falling land afterwards. */
TEST(wc3_wave_spell_timing, blizzard_broken_after_two_waves_leaves_two) {
    slkTestData_t *rows = parse_slk_string(wv_abilities), *old = G_SetSLKRows("AbilityData", rows);
    edict_t *enemy;
    wvRun_t run = wv_cast("AHbz", &enemy, 2);
    T_ASSERT(run.cast);
    T_EQ(run.count, 2u);
    wv_assert_hits(&run);
    T_ASSERT(run.released > 0 && run.released < WV_START + 3000);
    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
}

/* Rain of Fire reads the same Cast interval; its Dur 3 is each wave's burn (its tooltip: "<ANrf,DataE1> damage per
 * second for <ANrf,Dur1> seconds"), not the length of the channel. Six waves one second apart, the caster free
 * after 6 s. */
TEST(wc3_wave_spell_timing, rain_of_fire_six_waves_one_second_apart_channel_six_seconds) {
    slkTestData_t *rows = parse_slk_string(wv_abilities), *old = G_SetSLKRows("AbilityData", rows);
    edict_t *enemy;
    wvRun_t run = wv_cast("ANrf", &enemy, 0);
    T_ASSERT(run.cast);
    wv_assert_spacing(&run, 6, 1000);
    T_EQ(run.released, WV_START + 6000);
    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
}

/* The creep Rain of Fire has no Dur and already waited Cast between waves; it keeps doing so. */
TEST(wc3_wave_spell_timing, creep_rain_of_fire_six_waves_one_second_apart) {
    slkTestData_t *rows = parse_slk_string(wv_abilities), *old = G_SetSLKRows("AbilityData", rows);
    edict_t *enemy;
    wvRun_t run = wv_cast("ACrf", &enemy, 0);
    T_ASSERT(run.cast);
    wv_assert_spacing(&run, 6, 1000);
    T_EQ(run.released, WV_START + 6000);
    wv_assert_hits(&run);
    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
}

/* Rain of Fire broken after two waves leaves two waves (their burns run on), the second a second after the first. */
TEST(wc3_wave_spell_timing, rain_of_fire_broken_after_two_waves_leaves_two) {
    slkTestData_t *rows = parse_slk_string(wv_abilities), *old = G_SetSLKRows("AbilityData", rows);
    edict_t *enemy;
    wvRun_t run = wv_cast("ANrf", &enemy, 2);
    T_ASSERT(run.cast);
    wv_assert_spacing(&run, 2, 1000);
    T_ASSERT(run.released > 0 && run.released < WV_START + 3000);
    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
}

/* Death and Decay as 1.29.2's AUdd row has it (DataA 4% of max life, DataB Building Reduction 1, Dur 35), and
 * `Awvd`, the same spell with Building Reduction 0.5 and Dur 4. AbilityMetaData labels DataA "Max Life Drained per
 * Second (%)" (Udd1) and DataB "Building Reduction" (Udd2): the row has no interval, the label says one second. */
static char const wv_decay[] =
    "ID;PWXL;N;E\nB;X10;Y3;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"Cast1\"\nC;X5;K\"Dur1\"\nC;X6;K\"HeroDur1\"\n"
    "C;X7;K\"Area1\"\nC;X8;K\"DataA1\"\nC;X9;K\"DataB1\"\nC;X10;K\"Rng1\"\n"
    "C;X1;Y2;K\"AUdd\"\nC;X2;K\"AUdd\"\nC;X3;K\"air,ground,structure,ward\"\nC;X4;K0\nC;X5;K35\nC;X6;K35\n"
    "C;X7;K300\nC;X8;K0.04\nC;X9;K1\nC;X10;K1000\n"
    "C;X1;Y3;K\"Awvd\"\nC;X2;K\"AUdd\"\nC;X3;K\"air,ground,structure,ward\"\nC;X4;K0\nC;X5;K4\nC;X6;K4\n"
    "C;X7;K300\nC;X8;K0.04\nC;X9;K0.5\nC;X10;K1000\n"
    "E\n";

static UnitAbilities_t const wv_lich_abilities = { .abilList = "AUdd,Awvd" };

/* What a Death and Decay did to a unit and a building: the times each lost life, and how much. */
typedef struct {
    uint32_t unit_at[64], unit_count, house_at[64], house_count, released;
    float unit_loss, house_loss;
} wvDecay_t;

/* Casts `code` on a Footman and an enemy building side by side and runs WV_FRAMES whole frames. */
static wvDecay_t wv_decay_cast(char const *code) {
    wvDecay_t run = { 0 };
    edict_t *caster, *unit, *house;
    reset_entities(); setup_test_world(); level.time = WV_START;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    caster = wv_unit(0, 0);
    caster->data.UnitAbilities = &wv_lich_abilities;
    unit = wv_unit(1, 300);
    house = wv_unit(1, 340);
    house->s.flags |= EF_BUILDING;
    house->targtype = TARG_STRUCTURE;
    vec2_t point = unit->s.origin2;
    G_SeedRandom(846);
    T_ASSERT(S_CastPointTargetSpell(caster, FS_SLKKey(code), &point));
    FOR_LOOP(i, WV_FRAMES + 1) {
        float const unit_before = i ? unit->health.value : WV_LIFE, house_before = i ? house->health.value : WV_LIFE;
        if (i) {
            channel_test_ticks(1);
            G_RunEntities();
        }
        if (unit_before - unit->health.value > 1.0f && run.unit_count < 64) {
            run.unit_loss = unit_before - unit->health.value;
            run.unit_at[run.unit_count++] = G_Time();
        }
        if (house_before - house->health.value > 1.0f && run.house_count < 64) {
            run.house_loss = house_before - house->health.value;
            run.house_at[run.house_count++] = G_Time();
        }
        if (!run.released && !S_SpellIsChanneling(caster)) run.released = G_Time();
    }
    return run;
}

/* One pulse a second from the cast, as Udd1's "per Second" says, whatever DataB holds: before, DataB was read as
 * the pulse interval, so a Building Reduction of 0.5 pulsed twice a second. Four pulses fit the 4 s duration. */
TEST(wc3_wave_spell_timing, death_and_decay_pulses_once_a_second) {
    slkTestData_t *rows = parse_slk_string(wv_decay), *old = G_SetSLKRows("AbilityData", rows);
    wvDecay_t run = wv_decay_cast("Awvd");
    T_EQ(run.unit_count, 4u);
    T_ASSERT(run.unit_at[0] > WV_START && run.unit_at[0] <= WV_START + 1000);
    FOR_LOOP(i, run.unit_count) T_EQ(run.unit_at[i], run.unit_at[0] + i * 1000);
    T_EQ(run.released, WV_START + 4000);
    T_FEQ(run.unit_loss, 40.0f, .1f); /* 4% of 1000, less the Footman's regeneration */
    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
}

/* DataB scales what buildings take: 0.5 halves a pulse on the building and leaves the unit's whole. */
TEST(wc3_wave_spell_timing, death_and_decay_building_reduction_scales_buildings) {
    slkTestData_t *rows = parse_slk_string(wv_decay), *old = G_SetSLKRows("AbilityData", rows);
    wvDecay_t run = wv_decay_cast("Awvd");
    T_EQ(run.house_count, 4u);
    T_FEQ(run.house_loss, 20.0f, .1f);
    T_FEQ(run.unit_loss, 40.0f, .1f);
    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
}

/* The stock row: a pulse a second for 35 s, buildings taking the whole 4% (reduction 1). */
TEST(wc3_wave_spell_timing, stock_death_and_decay_pulses_once_a_second) {
    slkTestData_t *rows = parse_slk_string(wv_decay), *old = G_SetSLKRows("AbilityData", rows);
    wvDecay_t run = wv_decay_cast("AUdd");
    T_EQ(run.unit_count, 12u); /* First pulse after EFFECT, then one per second. */
    T_ASSERT(run.unit_at[0] > WV_START && run.unit_at[0] <= WV_START + 1000);
    FOR_LOOP(i, run.unit_count) T_EQ(run.unit_at[i], run.unit_at[0] + i * 1000);
    T_FEQ(run.house_loss, 40.0f, .1f);
    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
}

/* Death and Decay "damages everything in its area of effect" (its tooltip) and its target list names no side: an
 * ally and a neutral take the pulse as the enemy does, and so does the caster standing in it: 1.29.2's Lich took his
 * own Death and Decay until he died (hero-effects-undead.j, #1803). */
TEST(wc3_wave_spell_timing, death_and_decay_damages_every_side_and_its_caster) {
    slkTestData_t *rows = parse_slk_string(wv_decay), *old = G_SetSLKRows("AbilityData", rows);
    edict_t *caster, *enemy, *ally, *neutral;
    reset_entities(); setup_test_world(); level.time = WV_START;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    caster = wv_unit(0, 300);
    caster->data.UnitAbilities = &wv_lich_abilities;
    enemy = wv_unit(1, 320);
    ally = wv_unit(0, 280);
    neutral = wv_unit(PLAYER_NEUTRAL_AGGRESSIVE, 300);
    vec2_t point = caster->s.origin2;
    G_SeedRandom(846);
    T_ASSERT(S_CastPointTargetSpell(caster, FS_SLKKey("AUdd"), &point));
    channel_test_ticks(10);
    T_FEQ(enemy->health.value, WV_LIFE - 40, .1f);
    T_FEQ(ally->health.value, WV_LIFE - 40, .1f);
    T_FEQ(neutral->health.value, WV_LIFE - 40, .1f);
    T_FEQ(caster->health.value, WV_LIFE - 40, .1f);
    S_SpellCancelChannel(caster);
    G_RunEntities();
    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
}

/* Starfall and Tranquility as their 1.29.2 rows are shaped (Dur, HeroDur, Area, DataA damage or heal, DataB the
 * interval), with a 4 s duration and a 1 s interval: Starfall's waves end with it and Tranquility's heal too. */
static char const wv_rains[] =
    "ID;PWXL;N;E\nB;X9;Y3;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"Dur1\"\nC;X5;K\"HeroDur1\"\nC;X6;K\"Area1\"\n"
    "C;X7;K\"DataA1\"\nC;X8;K\"DataB1\"\nC;X9;K\"Cast1\"\n"
    "C;X1;Y2;K\"AEsf\"\nC;X2;K\"AEsf\"\nC;X3;K\"air,ground,structure,enemy,neutral\"\nC;X4;K4\nC;X5;K4\n"
    "C;X6;K900\nC;X7;K30\nC;X8;K1\nC;X9;K0\n"
    "C;X1;Y3;K\"AEtq\"\nC;X2;K\"AEtq\"\nC;X3;K\"air,ground,friend,self,vuln,invu,neutral\"\nC;X4;K4\nC;X5;K4\n"
    "C;X6;K900\nC;X7;K20\nC;X8;K1\nC;X9;K0\n"
    "E\n";

static UnitAbilities_t const wv_rain_abilities = { .abilList = "AEsf,AEtq" };

/* Casts the no-target `code` beside `target` (an enemy for Starfall, a wounded ally for Tranquility) and counts the
 * frames in which the target's life moved by more than regeneration, until the caster is let go. */
static uint32_t wv_rain_pulses(char const *code, bool friendly, uint32_t *released) {
    edict_t *caster, *target;
    uint32_t count = 0;
    reset_entities(); setup_test_world(); level.time = WV_START;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    caster = wv_unit(0, 0);
    caster->data.UnitAbilities = &wv_rain_abilities;
    target = wv_unit(friendly ? 0 : 1, 100);
    target->health.value = WV_LIFE / 2;
    *released = 0;
    float last = target->health.value;
    T_ASSERT(S_CastNoTargetSpell(caster, FS_SLKKey(code)));
    FOR_LOOP(i, WV_FRAMES + 1) {
        if (i) {
            channel_test_ticks(1);
            G_RunEntities();
        }
        if (fabsf(target->health.value - last) > 1.0f) count++;
        last = target->health.value;
        if (!*released && !S_SpellIsChanneling(caster)) *released = G_Time();
    }
    return count;
}

/* This seed produces four stars inside the channel. The next one must not land after it ends. */
TEST(wc3_wave_spell_timing, starfall_cuts_off_at_channel_end) {
    slkTestData_t *rows = parse_slk_string(wv_rains), *old = G_SetSLKRows("AbilityData", rows);
    G_SeedRandom(846);
    uint32_t released, waves = wv_rain_pulses("AEsf", false, &released);
    T_EQ(waves, 4u);
    T_EQ(released, WV_START + 4000);
    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
}

/* Tranquility heals in every frame of its four seconds, and no longer. This counted four whole pulses until 1.29.2 was
 * measured giving the life in steps (#3129, t_tranquility.c). */
TEST(wc3_wave_spell_timing, tranquility_heals_all_through_its_duration) {
    slkTestData_t *rows = parse_slk_string(wv_rains), *old = G_SetSLKRows("AbilityData", rows);
    uint32_t released, heals = wv_rain_pulses("AEtq", true, &released);
    T_EQ(heals, 4000u / FRAMETIME);
    T_EQ(released, WV_START + 4000);
    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
}

/* Earthquake as 1.29.2's AOeq row is shaped (DataA Effect Delay, DataB "Damage per Second to Buildings", DataC slow,
 * Dur), with a 0.3 s delay, 40 a second and a 4 s Dur: the row names no interval, its DataB label says a second. */
static char const wv_quake[] =
    "ID;PWXL;N;E\nB;X12;Y2;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"Cast1\"\nC;X5;K\"Dur1\"\nC;X6;K\"HeroDur1\"\n"
    "C;X7;K\"Area1\"\nC;X8;K\"DataA1\"\nC;X9;K\"DataB1\"\nC;X10;K\"DataC1\"\nC;X11;K\"BuffID1\"\nC;X12;K\"Rng1\"\n"
    "C;X1;Y2;K\"AOeq\"\nC;X2;K\"AOeq\"\nC;X3;K\"ground,structure,debris,tree\"\nC;X4;K0\nC;X5;K4\nC;X6;K3\n"
    "C;X7;K250\nC;X8;K0.3\nC;X9;K40\nC;X10;K0.75\nC;X11;K\"BOeq,BOea\"\nC;X12;K1000\n"
    "E\n";

static UnitAbilities_t const wv_quake_abilities = { .abilList = "AOeq" };

/* An enemy building takes DataB at DataA, then once a second, Dur pulses in all, and the caster is free at Dur. */
TEST(wc3_wave_spell_timing, earthquake_pulses_once_a_second_after_its_delay) {
    slkTestData_t *rows = parse_slk_string(wv_quake), *old = G_SetSLKRows("AbilityData", rows);
    edict_t *caster, *house;
    uint32_t at[16], count = 0, released = 0;
    float loss = 0;
    reset_entities(); setup_test_world(); level.time = WV_START;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    caster = wv_unit(0, 0);
    caster->data.UnitAbilities = &wv_quake_abilities;
    house = wv_unit(1, 300);
    house->s.flags |= EF_BUILDING;
    house->targtype = TARG_STRUCTURE;
    vec2_t point = house->s.origin2;
    T_ASSERT(S_CastPointTargetSpell(caster, FS_SLKKey("AOeq"), &point));
    FOR_LOOP(i, WV_FRAMES) {
        float const before = house->health.value;
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
        if (before - house->health.value > 1.0f && count < 16) {
            loss = before - house->health.value;
            at[count++] = G_Time();
        }
        if (!released && !S_SpellIsChanneling(caster)) released = G_Time();
    }
    T_EQ(count, 4u);
    FOR_LOOP(i, MIN(count, 4u)) T_EQ(at[i], WV_START + 300 + i * 1000);
    T_FEQ(loss, 40.0f, .1f);
    T_EQ(released, WV_START + 4000);
    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
}

#endif /* BZ_TESTS */
