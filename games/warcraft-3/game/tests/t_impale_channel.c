#ifdef BZ_TESTS

/* Impale holds its caster for its wave (issue #1387). 1.29.2 (build/retail/cl_*.j, a Crypt Lord ordered by script to
 * impale toward a target): ENDCAST came DataB (Wave Time) + 0.09 s after EFFECT, 0.39 s for stock 0.3, 1.09 s for 1
 * and 2.09 s for 2, with FINISH; the Crypt Lord's castbsw (0.1 or 2) and the Wave Distance did not change it. A stop
 * 0.19 s after EFFECT, before the wave reached a sheep 183 away, ended the cast at once (ENDCAST, no FINISH) and the
 * sheep took nothing; unstopped, it took Impale's damage. The engine held the caster for its castbsw (1.1 s for the
 * Crypt Lord) and let the wave run on after a stop. */

#include "t_utils.h"

#define IMPC_START 1000u // milliseconds; level.time when the test orders
#define IMPC_LIFE 500.0f // hit points; the victim's, above Impale's damage
#define IMPC_DAMAGE 73.0f // hit points; DataC
#define IMPC_WAVE_MS 500u // milliseconds; DataB (Wave Time) 0.5 s, non-stock (stock 0.3) so it is read from the data
#define IMPC_TAIL_MS 90u // milliseconds; 1.29.2's ENDCAST after the wave's time
#define IMPC_FRAMES 30u // frames; 3 s, past the channel's end and the 0.8 s air time
#define IMPC_STOP_MS 100u // milliseconds; after EFFECT, before the 600-per-0.5 s wave reaches the victim 200 away

static char const impc_abilities[] =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"targs1\"\nC;Y1;X4;K\"DataA1\"\nC;Y1;X5;K\"DataB1\"\n"
    "C;Y1;X6;K\"DataC1\"\nC;Y1;X7;K\"Area1\"\nC;Y1;X8;K\"BuffID1\"\nC;Y1;X9;K\"Dur1\"\nC;Y1;X10;K\"HeroDur1\"\n"
    "C;Y1;X11;K\"levels\"\nC;Y1;X12;K\"Rng1\"\nC;Y1;X13;K\"DataD1\"\n"
    "C;Y2;X1;K\"AUim\"\nC;Y2;X2;K\"AUim\"\nC;Y2;X3;K\"ground,enemy,organic\"\nC;Y2;X4;K600\nC;Y2;X5;K0.5\n"
    "C;Y2;X6;K73\nC;Y2;X7;K80\nC;Y2;X8;K\"BUim\"\nC;Y2;X9;K2\nC;Y2;X10;K1\nC;Y2;X11;K1\nC;Y2;X12;K700\n"
    "C;Y2;X13;K0.8\nE\n";
static char const impc_profile[] = "[AUim]\nOrder=impale\n";
static UnitAbilities_t const impc_spells = { .abilList = "AUim" };
static UnitBalance_t impc_balance = { .maxHealth = 500, .healthRegenType = "none" }; /* only Impale changes life */

typedef struct {
    slkTestData_t *rows, *old;
    edict_t *caster, *victim;
    uint32_t from, times[512];
} impcFix_t;

static edict_t *impc_unit(uint32_t player, float x) {
    edict_t *ent = alloc_test_unit(MAKEFOURCC('h','f','o','o'), x, 0);
    ent->spawn_time = G_Time(); ent->svflags |= SVF_MONSTER; ent->s.player = player; ent->targtype = TARG_GROUND;
    ent->health.max_value = ent->health.value = IMPC_LIFE;
    ent->data.UnitBalance = &impc_balance;
    ent->mana.value = ent->mana.max_value = 500.0f;
    ent->stand = unit_stand; ent->die = unit_die; unit_stand(ent);
    return ent;
}

/* Stamps the events published since the last stamp with the current level.time. */
static void impc_stamp(impcFix_t *fix) {
    for (uint32_t i = fix->from; i < level.events.write && i - fix->from < 512; i++)
        if (!fix->times[i - fix->from]) fix->times[i - fix->from] = level.time;
}

/* Orders Impale toward an enemy 200 away, on the real order path. */
static void impc_setup(impcFix_t *fix) {
    reset_entities(); setup_test_world(); level.time = IMPC_START;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman; /* players 0 and 1 are enemies */
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    fix->rows = parse_slk_string(impc_abilities);
    fix->old = G_SetSLKRows("AbilityData", fix->rows);
    T_ASSERT(G_TestPushAbilityConfig(impc_profile));
    fix->caster = impc_unit(0, 0), fix->victim = impc_unit(1, 200);
    fix->caster->data.UnitAbilities = &impc_spells;
    fix->from = level.events.write;
    T_ASSERT(unit_issueorder(fix->caster, "impale", &(vec2_t){ 700, 0 }));
    impc_stamp(fix);
}

static void impc_frame(impcFix_t *fix) {
    level.time += FRAMETIME, level.framenum++;
    G_RunEntities();
    impc_stamp(fix);
}

/* The first queued event of `type` for the caster since the order, as a level.time, or 0. */
static uint32_t impc_event_time(impcFix_t const *fix, EVENTTYPE type) {
    for (uint32_t i = fix->from; i < level.events.write; i++)
        if (G_QueuedEvent(i)->type == type && G_QueuedEvent(i)->edict == fix->caster) return fix->times[i - fix->from];
    return 0;
}

static void impc_done(impcFix_t *fix) {
    G_TestPopAbilityConfig();
    reset_entities();
    G_SetSLKRows("AbilityData", fix->old);
    free_slk_rows(fix->rows);
}

TEST(wc3_impale_channel, the_cast_holds_for_the_wave_time) {
    impcFix_t fix = {0};
    uint32_t effect, endcast;

    impc_setup(&fix);
    FOR_LOOP(f, IMPC_FRAMES) impc_frame(&fix);
    effect = impc_event_time(&fix, EVENT_PLAYER_UNIT_SPELL_EFFECT);
    endcast = impc_event_time(&fix, EVENT_PLAYER_UNIT_SPELL_ENDCAST);
    T_ASSERT(effect != 0);
    /* ENDCAST and FINISH at EFFECT + DataB + 0.09 s, on the first frame at or after it */
    T_ASSERT(endcast >= effect + IMPC_WAVE_MS + IMPC_TAIL_MS && endcast < effect + IMPC_WAVE_MS + IMPC_TAIL_MS + FRAMETIME);
    T_EQ(impc_event_time(&fix, EVENT_PLAYER_UNIT_SPELL_FINISH), endcast);
    T_FEQ(fix.victim->health.value, IMPC_LIFE - IMPC_DAMAGE, 0.001f);
    impc_done(&fix);
}

TEST(wc3_impale_channel, a_stop_ends_the_cast_and_its_wave) {
    impcFix_t fix = {0};
    uint32_t effect = 0, stop = 0;

    impc_setup(&fix);
    effect = impc_event_time(&fix, EVENT_PLAYER_UNIT_SPELL_EFFECT);
    FOR_LOOP(f, IMPC_FRAMES) {
        impc_frame(&fix);
        if (!effect) effect = impc_event_time(&fix, EVENT_PLAYER_UNIT_SPELL_EFFECT);
        if (effect && !stop && level.time >= effect + IMPC_STOP_MS) {
            stop = level.time;
            T_FEQ(fix.victim->health.value, IMPC_LIFE, 0.001f); /* the wave has not reached it yet */
            T_ASSERT(unit_issueimmediateorder(fix.caster, "stop"));
            impc_stamp(&fix);
        }
    }
    T_ASSERT(stop != 0);
    T_EQ(impc_event_time(&fix, EVENT_PLAYER_UNIT_SPELL_ENDCAST), stop);
    T_EQ(impc_event_time(&fix, EVENT_PLAYER_UNIT_SPELL_FINISH), 0u);
    T_FEQ(fix.victim->health.value, IMPC_LIFE, 0.001f); /* the stop cut the wave */
    impc_done(&fix);
}

TEST(wc3_impale_channel, a_saved_wave_still_holds_its_channel) {
    cstring_t path = Test_TempPath("wc3-impale-channel.bin");
    impcFix_t fix = {0};
    edict_t *wave = NULL;

    impc_setup(&fix);
    impc_frame(&fix);
    FILTER_EDICTS(ent, ent->think == impale_wave_think) { wave = ent; break; }
    T_NOT_NULL(wave);
    if (wave) {
        T_ASSERT(S_SpellChannelActive(wave));
        T_ASSERT(WriteGame(path));
        G_GetChannel(wave)->serial = 0;
        T_ASSERT(ReadGame(path));
        T_ASSERT(S_SpellChannelActive(wave)); /* the wave's channel serial and the caster's channel survive the load */
        FOR_LOOP(f, IMPC_FRAMES) impc_frame(&fix);
        T_ASSERT(!wave->inuse);
        T_ASSERT(impc_event_time(&fix, EVENT_PLAYER_UNIT_SPELL_FINISH) != 0);
    }
    remove(path);
    impc_done(&fix);
}

#endif
