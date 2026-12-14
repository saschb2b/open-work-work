#ifdef BZ_TESTS

/* Retail 1.29.2 fires five trigger events on a cast's phases (docs/games/warcraft-3/spell-cast-phases.md), each in
 * its player form and then its unit form: CHANNEL and CAST when the cast begins (the caster faces its target and its
 * cast point starts), EFFECT at the cast point, FINISH and ENDCAST when the backswing or the channel ends. A cast cut
 * after it began fires ENDCAST alone, which still names the target; FINISH and ENDCAST at the natural end name none.
 * An instant spell fires all five inside its order. Measured with Divine Shield, Storm Bolt and Blizzard, run out and
 * stopped. A Channel with no target names its caster as the target unit on all five, at the end too (1.29.2's
 * berserk-ordered Channels). Only SPELL_EFFECT was published before (issue #595). Each test casts through the shared
 * cast entry and runs whole simulation frames through G_RunEntities. */

#include "test.h"
#include "../skills/s_skills.h"

#define SLE(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define SLE_NOVA SLE('A', 'U', 'f', 'n')
#define SLE_SHIELD SLE('A', 'H', 'd', 's')
#define SLE_CHANNEL SLE('A', 'N', 'c', 'l')
#define SLE_SELF SLE('A', '0', 'S', 'C') /* the map's Channel with no target (DataB 0), as maps make dummy spells */
#define SLE_X 512.0f // world x; the caster's place, well inside the test world
#define SLE_Y 512.0f // world y; every unit's row and the channel's point
#define SLE_NEAR 300.0f // world units; caster to enemy and to the channel's point, inside both ranges
#define SLE_POINT 0.4f // seconds; the caster's castpt, the Mountain King's in UnitWeapons
#define SLE_SWING 0.5f // seconds; the caster's castbsw, the Mountain King's
#define SLE_FOLLOW 1.5f // seconds; the fixture Channel's follow-through (DataA), not a retail spell's duration
#define SLE_MAX 16 // events; more than the ten a whole cast fires, so a surplus shows in the count

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);
void order_stop(edict_t *ent);

/* Frost Nova and Divine Shield as 1.29.2's AbilityData has their targets and costs; Channel as 1.29.2 has it, with
 * the fixture's follow-through and a point target (DataB 2). */
static char const sle_abilities[] =
    "ID;PWXL;N;E\nB;X12;Y4;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"Cost1\"\nC;X5;K\"Rng1\"\nC;X6;K\"Area1\"\n"
    "C;X7;K\"DataA1\"\nC;X8;K\"DataB1\"\nC;X9;K\"Dur1\"\nC;X10;K\"HeroDur1\"\nC;X11;K\"BuffID1\"\nC;X12;K\"DataF1\"\n"
    "C;X1;Y2;K\"AUfn\"\nC;X2;K\"AUfn\"\nC;X3;K\"air,ground,enemy\"\nC;X4;K10\nC;X5;K800\nC;X6;K200\n"
    "C;X7;K50\nC;X8;K100\nC;X9;K4\nC;X10;K2\nC;X11;K\"Bfro\"\n"
    "C;X1;Y3;K\"AHds\"\nC;X2;K\"AHds\"\nC;X3;K\"\"\nC;X4;K25\nC;X9;K15\nC;X10;K15\nC;X11;K\"BHds\"\n"
    "C;X1;Y4;K\"ANcl\"\nC;X2;K\"ANcl\"\nC;X3;K\"_\"\nC;X4;K0\nC;X5;K500\nC;X7;K1.5\nC;X8;K2\nC;X12;K\"channel\"\n"
    "E\n";

static UnitAbilities_t const sle_spells = { .abilList = "AUfn,AHds,ANcl,A0SC" };

/* The no-target Channel's fields as World Editor writes them: Target Type none (Ncl2), Base Order ID "berserk". */
static unitModification_t sle_self_mods[] = {
    { SLE('N','c','l','2'), mod_int, 1, 2, &(int32_t){ 0 } },
    { SLE('N','c','l','6'), mod_string, 1, 6, "berserk" },
};
static unitData_t sle_custom[] = {
    { SLE('A','N','c','l'), SLE_SELF, sizeof(sle_self_mods) / sizeof(*sle_self_mods), sle_self_mods },
};
static mapInfo_t const sle_map = { .num_userCreatedAbilities = 1, .userCreatedAbilities = sle_custom };

/* The five lifecycle events in their player form, in the order a whole cast fires them. */
static EVENTTYPE const sle_types[] = {
    EVENT_PLAYER_UNIT_SPELL_CHANNEL,
    EVENT_PLAYER_UNIT_SPELL_CAST,
    EVENT_PLAYER_UNIT_SPELL_EFFECT,
    EVENT_PLAYER_UNIT_SPELL_FINISH,
    EVENT_PLAYER_UNIT_SPELL_ENDCAST,
};

/* The unit form of each, the same five in the same order. */
static EVENTTYPE const sle_unit_types[] = {
    EVENT_UNIT_SPELL_CHANNEL,
    EVENT_UNIT_SPELL_CAST,
    EVENT_UNIT_SPELL_EFFECT,
    EVENT_UNIT_SPELL_FINISH,
    EVENT_UNIT_SPELL_ENDCAST,
};

enum { SLE_CH, SLE_CA, SLE_EF, SLE_FI, SLE_EN }; /* indices into sle_types */

/* The swapped-in AbilityData and the caster's own UnitData row, with its turn rate and cast timings. */
typedef struct { slkTestData_t *rows, *old; UnitData_t data; } sleFix_t;

/* One lifecycle event as the queue holds it: which of the five, and its form. */
typedef struct { uint32_t kind; bool unit; gameEvent_t const *evt; } sleEvent_t;

static edict_t *sle_unit(uint32_t player, float x) {
    edict_t *ent = alloc_test_unit(SLE('h', 'f', 'o', 'o'), x, SLE_Y);
    ent->spawn_time = G_Time(); ent->s.player = player; ent->svflags |= SVF_MONSTER; ent->targtype = TARG_GROUND;
    ent->stand = unit_stand; ent->collision = 16.0f;
    ent->health.value = ent->health.max_value = 1000.0f;
    unit_stand(ent);
    return ent;
}

/* A caster at SLE_X facing east, at war with player 1, with Frost Nova, Divine Shield and Channel. */
static edict_t *sle_begin(sleFix_t *fix) {
    edict_t *caster;
    reset_entities(); setup_test_world(); level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    fix->rows = parse_slk_string(sle_abilities);
    fix->old = G_SetSLKRows("AbilityData", fix->rows);
    G_SetMapAbilityOverrides(&sle_map);
    caster = sle_unit(0, SLE_X);
    fix->data = *caster->data.UnitData;
    fix->data.turnRate = 0.5f, fix->data.castPoint = SLE_POINT, fix->data.castBackSwing = SLE_SWING;
    caster->data.UnitData = &fix->data;
    caster->data.UnitAbilities = &sle_spells;
    caster->mana.value = 100.0f; caster->mana.max_value = 1000;
    caster->facing = 0.0f;
    return caster;
}

static void sle_end(sleFix_t *fix) {
    G_SetMapAbilityOverrides(NULL);
    G_SetSLKRows("AbilityData", fix->old);
    free_slk_rows(fix->rows);
    reset_entities(); setup_test_world();
}

static void sle_run(uint32_t frames) {
    FOR_LOOP(i, frames) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
    }
}

static uint32_t sle_frames(float seconds) { return (uint32_t)ceilf(seconds * 1000.0f / FRAMETIME - 0.001f); }

/* What the slots past the count hold, so a missing event fails an assertion instead of reading garbage. */
static gameEvent_t const sle_none = { 0 };

/* The lifecycle events `caster` fired since queue index `from`, at most SLE_MAX; their count. */
static uint32_t sle_events(edict_t const *caster, uint32_t from, sleEvent_t *out) {
    uint32_t n = 0;
    FOR_LOOP(i, SLE_MAX) out[i] = MAKE(sleEvent_t, .kind = 5, .evt = &sle_none);
    for (uint32_t i = from; i < level.events.write && n < SLE_MAX; i++) {
        gameEvent_t const *evt = G_QueuedEvent(i);
        FOR_LOOP(k, 5) {
            if (evt->edict != caster || (evt->type != sle_types[k] && evt->type != sle_unit_types[k])) continue;
            out[n++] = MAKE(sleEvent_t, .kind = k, .unit = evt->type == sle_unit_types[k], .evt = evt);
        }
    }
    return n;
}

/* Whether events [at, at + count) of `ev` are `kinds`, each player form followed by its unit form, for `code`. */
static bool sle_pairs(sleEvent_t const *ev, uint32_t at, uint32_t const *kinds, uint32_t count, uint32_t code) {
    FOR_LOOP(i, count * 2) {
        sleEvent_t const *e = &ev[at + i];
        if (e->kind != kinds[i / 2] || e->unit != (i & 1) || e->evt->value != (int32_t)code) return false;
    }
    return true;
}

/* Divine Shield fires all five inside its order, in retail's order, each player form before its unit form; it has
 * no target, so its events name its caster (t_spell_target_self.c). */
TEST(wc3_spell_lifecycle_events, an_instant_cast_fires_all_five_inside_its_order) {
    uint32_t const all[] = { SLE_CH, SLE_CA, SLE_EF, SLE_FI, SLE_EN };
    sleFix_t fix;
    edict_t *caster = sle_begin(&fix);
    uint32_t const from = level.events.write;
    sleEvent_t ev[SLE_MAX];

    T_ASSERT(S_CastNoTargetSpell(caster, SLE_SHIELD));
    T_EQ(sle_events(caster, from, ev), 10u);
    T_ASSERT(sle_pairs(ev, 0, all, 5, SLE_SHIELD));
    sle_end(&fix);
}

/* A cast with a cast point: CHANNEL and CAST name the target when the cast begins, EFFECT comes at the cast point,
 * FINISH and ENDCAST at the end of the backswing, naming no target. */
TEST(wc3_spell_lifecycle_events, a_cast_fires_its_events_on_its_phases) {
    uint32_t const begin[] = { SLE_CH, SLE_CA }, effect[] = { SLE_EF }, end[] = { SLE_FI, SLE_EN };
    sleFix_t fix;
    edict_t *caster = sle_begin(&fix), *enemy = sle_unit(1, SLE_X + SLE_NEAR);
    uint32_t const from = level.events.write;
    sleEvent_t ev[SLE_MAX];

    T_ASSERT(S_CastUnitTargetSpell(caster, SLE_NOVA, enemy));
    T_EQ(sle_events(caster, from, ev), 4u);
    T_ASSERT(sle_pairs(ev, 0, begin, 2, SLE_NOVA));
    T_ASSERT(ev[0].evt->source == enemy && ev[3].evt->source == enemy);
    sle_run(sle_frames(SLE_POINT) - 1);
    T_EQ(sle_events(caster, from, ev), 4u);
    sle_run(1);
    T_EQ(sle_events(caster, from, ev), 6u);
    T_ASSERT(sle_pairs(ev, 4, effect, 1, SLE_NOVA));
    sle_run(sle_frames(SLE_SWING) - 1);
    T_EQ(sle_events(caster, from, ev), 6u);
    sle_run(1);
    T_EQ(sle_events(caster, from, ev), 10u);
    T_ASSERT(sle_pairs(ev, 6, end, 2, SLE_NOVA));
    FOR_LOOP(i, 4) T_ASSERT(ev[6 + i].evt->source == NULL);
    sle_end(&fix);
}

/* A stop during the cast point cuts the cast after CHANNEL and CAST: ENDCAST alone follows, still naming the
 * target, and no EFFECT or FINISH ever does. */
TEST(wc3_spell_lifecycle_events, a_stop_during_the_cast_point_fires_endcast_alone) {
    uint32_t const end[] = { SLE_EN };
    sleFix_t fix;
    edict_t *caster = sle_begin(&fix), *enemy = sle_unit(1, SLE_X + SLE_NEAR);
    uint32_t const from = level.events.write;
    sleEvent_t ev[SLE_MAX];

    T_ASSERT(S_CastUnitTargetSpell(caster, SLE_NOVA, enemy));
    sle_run(1);
    order_stop(caster);
    sle_run(sle_frames(SLE_POINT + SLE_SWING));
    T_EQ(sle_events(caster, from, ev), 6u);
    T_ASSERT(sle_pairs(ev, 4, end, 1, SLE_NOVA));
    T_ASSERT(ev[4].evt->source == enemy && ev[5].evt->source == enemy);
    sle_end(&fix);
}

/* A channel run to its end: CHANNEL and CAST at the order, EFFECT at the cast point, FINISH and ENDCAST when the
 * follow-through runs out, naming no point; the channel has no backswing, the caster stands at once. */
TEST(wc3_spell_lifecycle_events, a_channel_run_to_its_end_fires_finish_and_endcast) {
    uint32_t const end[] = { SLE_FI, SLE_EN };
    sleFix_t fix;
    edict_t *caster = sle_begin(&fix);
    vec2_t const at = { SLE_X + SLE_NEAR, SLE_Y };
    uint32_t const from = level.events.write;
    uint32_t frames = 0;
    sleEvent_t ev[SLE_MAX];

    T_ASSERT(S_CastPointTargetSpell(caster, SLE_CHANNEL, &at));
    T_EQ(sle_events(caster, from, ev), 4u);
    T_ASSERT(ev[0].evt->has_point && ev[0].evt->point.x == at.x);
    while (sle_events(caster, from, ev) < 10 && frames < sle_frames(SLE_POINT + SLE_FOLLOW) + 2) sle_run(1), frames++;
    T_EQ(sle_events(caster, from, ev), 10u);
    T_ASSERT(sle_pairs(ev, 6, end, 2, SLE_CHANNEL));
    T_ASSERT(!ev[6].evt->has_point && !ev[9].evt->has_point);
    T_ASSERT(frames >= sle_frames(SLE_POINT + SLE_FOLLOW) && frames <= sle_frames(SLE_POINT + SLE_FOLLOW) + 1);
    T_ASSERT(!S_SpellIsChanneling(caster));
    sle_end(&fix);
}

/* A stop during the channel fires ENDCAST alone, at the stop and still naming the point; FINISH never comes. */
TEST(wc3_spell_lifecycle_events, a_channel_cut_by_a_stop_fires_endcast_alone) {
    uint32_t const end[] = { SLE_EN };
    sleFix_t fix;
    edict_t *caster = sle_begin(&fix);
    vec2_t const at = { SLE_X + SLE_NEAR, SLE_Y };
    uint32_t const from = level.events.write;
    sleEvent_t ev[SLE_MAX];

    T_ASSERT(S_CastPointTargetSpell(caster, SLE_CHANNEL, &at));
    sle_run(sle_frames(SLE_POINT) + 2);
    T_EQ(sle_events(caster, from, ev), 6u);
    T_ASSERT(S_SpellIsChanneling(caster));
    order_stop(caster);
    T_EQ(sle_events(caster, from, ev), 8u);
    T_ASSERT(sle_pairs(ev, 6, end, 1, SLE_CHANNEL));
    T_ASSERT(ev[6].evt->has_point && ev[6].evt->point.x == at.x);
    sle_run(sle_frames(SLE_FOLLOW) + 2);
    T_EQ(sle_events(caster, from, ev), 8u);
    sle_end(&fix);
}

/* A Channel with no target names its caster as the target unit, from CHANNEL to the FINISH and ENDCAST of its end. */
TEST(wc3_spell_lifecycle_events, a_channel_with_no_target_names_its_caster) {
    sleFix_t fix;
    edict_t *caster = sle_begin(&fix);
    uint32_t const from = level.events.write;
    uint32_t frames = 0;
    sleEvent_t ev[SLE_MAX];

    T_ASSERT(unit_issueimmediateorder(caster, "berserk"));
    while (sle_events(caster, from, ev) < 10 && frames < sle_frames(SLE_POINT + SLE_FOLLOW) + 2) sle_run(1), frames++;
    T_EQ(sle_events(caster, from, ev), 10u);
    FOR_LOOP(i, 10) T_ASSERT(ev[i].evt->source == caster && ev[i].evt->value == (int32_t)SLE_SELF);
    sle_end(&fix);
}

/* A channel saved on its way keeps its point: stopped after loading, its ENDCAST still names it. */
TEST(wc3_spell_lifecycle_events, a_saved_channel_keeps_its_point) {
    cstring_t path = Test_TempPath("spell-lifecycle-save.bin");
    sleFix_t fix;
    edict_t *caster = sle_begin(&fix);
    vec2_t const at = { SLE_X + SLE_NEAR, SLE_Y };
    uint32_t const from = level.events.write;
    sleEvent_t ev[SLE_MAX];

    T_ASSERT(S_CastPointTargetSpell(caster, SLE_CHANNEL, &at));
    sle_run(sle_frames(SLE_POINT) + 2);
    T_ASSERT(WriteGame(path));
    G_GetChannel(caster)->has_point = false, G_GetChannel(caster)->point = MAKE(vec2_t, 0);
    T_ASSERT(ReadGame(path));
    order_stop(caster);
    T_EQ(sle_events(caster, from, ev), 8u);
    T_ASSERT(ev[6].kind == SLE_EN && ev[6].evt->has_point && ev[6].evt->point.x == at.x);
    remove(path);
    sle_end(&fix);
}

#endif
