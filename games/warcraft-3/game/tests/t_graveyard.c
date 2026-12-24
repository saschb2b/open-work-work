#ifdef BZ_TESTS
/* The corpses a Graveyard lays round itself (#3076), as tools/parity/probes/grave-slots.j measured them in 1.29.2: five
 * places 250 away, a corpse for the first free one every Cool. The Cool is 1 s here in place of 15 and the corpses are
 * Footmen's. Ours laid them 200 away on a spiral, counted every such corpse nearby and let them rot. */
#include "t_utils.h"
#include "units/corpse_decay.h"

#define GY_CORPSE MAKEFOURCC('h', 'f', 'o', 'o')
#define GY_COOL 10 // server frames of 100 ms; the Cool1 below
#define GY_PLACES 5 // DataA1 below, as in the stock row

/* Create Corpse, and what a Meat Wagon loads corpses with. */
static char const gy_rows[] =
    "ID;PWXL;N;E\nB;X10;Y4;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"targs1\"\nC;X5;K\"Cool1\"\nC;X6;K\"Rng1\"\n"
    "C;X7;K\"DataA1\"\nC;X8;K\"DataB1\"\nC;X9;K\"DataC1\"\nC;X10;K\"UnitID1\"\n"
    "C;X1;Y2;K\"Agyd\"\nC;X2;K\"Agyd\"\nC;X3;K1\nC;X5;K1\nC;X7;K5\nC;X8;K200\nC;X9;K250\nC;X10;K\"hfoo\"\n"
    "C;X1;Y3;K\"Sch2\"\nC;X2;K\"Amtc\"\nC;X3;K1\nC;X4;K\"dead\"\nC;X6;K160\nC;X7;K8\n"
    "C;X1;Y4;K\"Amel\"\nC;X2;K\"Amel\"\nC;X3;K1\nC;X4;K\"ground,dead,nonhero\"\nC;X6;K300\nE\n";
static char const gy_units[] =
    "ID;PWXL;N;E\nB;X4;Y2;D0\nC;X1;Y1;K\"unitID\"\nC;X2;K\"deathType\"\nC;X3;K\"targType\"\nC;X4;K\"cargoSize\"\n"
    "C;X1;Y2;K\"hfoo\"\nC;X2;K3\nC;X3;K\"ground\"\nC;X4;K1\nE\n";

/* 1.29.2's five places, from the middle of the building, in the order they are filled. */
static vec2_t const gy_place[GY_PLACES] =
    { { 0, 250 }, { 237.8f, 77.3f }, { 146.9f, -202.3f }, { -146.9f, -202.3f }, { -237.8f, 77.3f } };

typedef struct { slkTestData_t *rows, *old, *units, *old_units; float flesh, bone; edict_t *yard; } gyFix_t;

static edict_t *gy_unit(uint32_t type, float x, float y) {
    edict_t *unit = alloc_test_unit(type, x, y);
    unit->s.player = 0, unit->svflags |= SVF_MONSTER, unit->targtype = TARG_GROUND, unit->spawn_time = G_Time();
    unit->health.value = unit->health.max_value = 900;
    unit->stand = unit_stand, unit->think = monster_think, unit->die = unit_die;
    return unit;
}

static edict_t *gy_yard(float x) {
    edict_t *yard = gy_unit(MAKEFOURCC('u', 'g', 'r', 'v'), x, 0);
    yard->unit_state->ranks[0] = MAKE(heroability_t, .code = MAKEFOURCC('A', 'g', 'y', 'd'), .level = 1);
    return yard;
}

/* A Graveyard that has just come, and corpses that decay within half a second each phase. */
static gyFix_t gy_begin(void) {
    gyFix_t fix = { .rows = parse_slk_string(gy_rows), .units = parse_slk_string(gy_units) };
    reset_entities(), setup_test_world(), level.time = 10000;
    fix.old = G_SetSLKRows("AbilityData", fix.rows), fix.old_units = G_SetSLKRows("UnitData", fix.units);
    fix.flesh = game.constants.decayTime, fix.bone = game.constants.boneDecayTime;
    game.constants.decayTime = game.constants.boneDecayTime = 0.5f;
    fix.yard = gy_yard(0);
    return fix;
}

static void gy_end(gyFix_t *fix) {
    reset_entities();
    game.constants.decayTime = fix->flesh, game.constants.boneDecayTime = fix->bone;
    G_SetSLKRows("AbilityData", fix->old), G_SetSLKRows("UnitData", fix->old_units);
    free_slk_rows(fix->rows), free_slk_rows(fix->units);
}

static void gy_frames(uint32_t count) { FOR_LOOP(i, count) level.time += FRAMETIME, level.framenum++, G_RunEntities(); }

static uint32_t gy_count(void) {
    uint32_t n = 0;
    FILTER_EDICTS(ent, ent->inuse && ent->class_id == GY_CORPSE && M_IsDead(ent)) n++;
    return n;
}

/* The corpse at one of a Graveyard's places, NULL when it is free. */
static edict_t *gy_at(edict_t const *yard, uint32_t place) {
    vec2_t const at = Vector2_add(&yard->s.origin2, gy_place + place);
    FILTER_EDICTS(ent, ent->inuse && ent->class_id == GY_CORPSE && M_IsDead(ent) && !(ent->s.renderfx & RF_HIDDEN) &&
                  Vector2_distance(&ent->s.origin2, &at) < 1.0f) return ent;
    return NULL;
}

/* The first corpse comes in the building's first frame, the rest a Cool apart. */
static void gy_fill(void) { gy_frames(1 + GY_COOL * (GY_PLACES - 1)); }

/* A script's Graveyard: one corpse at once, the next clockwise every Cool, Neutral Passive's, till all places are taken. */
TEST(wc3_graveyard, corpses_fill_the_circle_clockwise_from_the_north) {
    gyFix_t fix = gy_begin();
    gy_frames(1);
    FOR_LOOP(i, GY_PLACES) {
        edict_t *corpse = gy_at(fix.yard, i);
        T_EQ(gy_count(), i + 1);
        T_NOT_NULL(corpse);
        if (corpse) {
            T_EQ((int)corpse->s.player, PLAYER_NEUTRAL_PASSIVE);
            T_FEQ(corpse->facing, 0.0f, 0.001f);
            T_ASSERT(G_UnitIsRaisableCorpse(corpse));
        }
        gy_frames(GY_COOL - 1);
        T_EQ(gy_count(), i + 1);
        gy_frames(1);
    }
    gy_frames(3 * GY_COOL);
    T_EQ(gy_count(), GY_PLACES);
    gy_end(&fix);
}

/* A built one, whose Cool starts when it is finished; the clock of one that is unfinished again stops. */
static void gy_built(bool old_link) {
    gyFix_t fix = gy_begin();
    if (old_link) fix.yard->build = fix.yard;
    else G_AddConstruction(fix.yard);
    gy_frames(3 * GY_COOL);
    T_EQ(gy_count(), 0u);
    if (old_link) fix.yard->build = NULL;
    else G_FreeConstruction(fix.yard);
    gy_frames(GY_COOL);
    T_EQ(gy_count(), 0u);
    gy_frames(1);
    T_EQ(gy_count(), 1u);
    T_NOT_NULL(gy_at(fix.yard, 0));
    if (old_link) fix.yard->build = fix.yard;
    else G_AddConstruction(fix.yard);
    gy_frames(3 * GY_COOL);
    T_EQ(gy_count(), 1u);
    FILTER_EDICTS(ent, ent->inuse) T_ASSERT(ent->think != graveyard_think);
    gy_end(&fix);
}

TEST(wc3_graveyard, a_built_one_waits_a_whole_cool_first) { gy_built(false); }
TEST(wc3_graveyard, one_built_by_the_old_self_link_does_too) { gy_built(true); }

/* While it is full the clock stands. A corpse that goes costs a whole Cool from then, and the first free place is filled. */
TEST(wc3_graveyard, a_corpse_that_goes_from_a_full_one_costs_a_whole_cool) {
    gyFix_t fix = gy_begin();
    gy_fill();
    T_EQ(gy_count(), GY_PLACES);
    gy_frames(7);
    G_FreeEdict(gy_at(fix.yard, 1));
    gy_frames(GY_COOL);
    T_EQ(gy_count(), GY_PLACES - 1);
    gy_frames(1);
    T_NOT_NULL(gy_at(fix.yard, 1));
    gy_frames(7);
    G_FreeEdict(gy_at(fix.yard, 3)), G_FreeEdict(gy_at(fix.yard, 0));
    gy_frames(GY_COOL + 1);
    T_NOT_NULL(gy_at(fix.yard, 0));
    T_NULL(gy_at(fix.yard, 3));
    gy_frames(GY_COOL);
    T_NOT_NULL(gy_at(fix.yard, 3));
    T_EQ(gy_count(), GY_PLACES);
    gy_end(&fix);
}

/* Neither a Footman that fell inside the circle nor the corpses of a second Graveyard take a place. */
TEST(wc3_graveyard, only_its_own_corpses_count) {
    gyFix_t fix = gy_begin();
    edict_t *second = gy_yard(384);
    FOR_LOOP(i, 3) {
        edict_t *corpse = G_CreateCorpse(1, GY_CORPSE, &MAKE(vec2_t, -100.0f * (float)i, 100.0f), 0.0f);
        T_NOT_NULL(corpse);
        if (corpse) G_SuspendDecay(corpse, true);
    }
    gy_fill();
    FOR_LOOP(i, GY_PLACES) T_ASSERT(gy_at(fix.yard, i) && gy_at(second, i));
    T_EQ(gy_count(), 3 + 2 * GY_PLACES);
    gy_end(&fix);
}

/* The corpses lie on while the Graveyard stands. When it dies or is removed they rot as fresh ones, with the event. */
static void gy_falls(bool removed) {
    gyFix_t fix = gy_begin();
    uint32_t decays = 0, from;
    gy_fill();
    T_EQ(gy_count(), GY_PLACES); /* the first has lain there for four times as long as a corpse lasts */
    from = level.events.write;
    if (removed) G_FreeEdict(fix.yard);
    else unit_die(fix.yard, NULL);
    for (uint32_t i = from; i < level.events.write; i++) {
        gameEvent_t const *evt = G_QueuedEvent(i);
        decays += evt->type == EVENT_PLAYER_UNIT_DECAY && evt->edict && evt->edict->class_id == GY_CORPSE;
    }
    T_EQ(decays, GY_PLACES);
    gy_frames(8);
    T_EQ(gy_count(), GY_PLACES);
    gy_frames(5);
    T_EQ(gy_count(), 0u);
    gy_end(&fix);
}

TEST(wc3_graveyard, its_corpses_decay_once_it_has_fallen) { gy_falls(false); }
TEST(wc3_graveyard, its_corpses_decay_once_it_is_removed) { gy_falls(true); }

/* A Meat Wagon loads one: the Graveyard lays another, and the first decays like any corpse where it is dropped. */
TEST(wc3_graveyard, a_corpse_in_a_meat_wagon_leaves_its_place) {
    gyFix_t fix = gy_begin();
    edict_t *wagon = gy_unit(MAKEFOURCC('u', 'm', 't', 'w'), 150, 250);
    G_ActorAddSkill(wagon, MAKEFOURCC('A', 'm', 'e', 'l')), G_ActorAddSkill(wagon, MAKEFOURCC('S', 'c', 'h', '2'));
    gy_fill();
    edict_t *corpse = gy_at(fix.yard, 0);
    T_ASSERT(S_CorpseCargoTryLoad(wagon, corpse));
    gy_frames(GY_COOL + 1);
    T_ASSERT(gy_at(fix.yard, 0) && gy_at(fix.yard, 0) != corpse);
    T_ASSERT(corpse->inuse && S_CorpseCargoIsStored(corpse));
    T_ASSERT(S_CargoUnloadAt(wagon, 0));
    gy_frames(15);
    T_ASSERT(!corpse->inuse);
    T_EQ(gy_count(), GY_PLACES);
    gy_end(&fix);
}

/* A full Graveyard is still full after a load, and fills the place of a corpse that goes then. */
TEST(wc3_graveyard, the_places_survive_save_load) {
    cstring_t file = Test_TempPath("wc3-graveyard.bin");
    gyFix_t fix = gy_begin();
    gy_fill();
    T_ASSERT(WriteGame(file));
    T_ASSERT(ReadGame(file));
    gy_frames(2 * GY_COOL);
    T_EQ(gy_count(), GY_PLACES);
    G_FreeEdict(gy_at(fix.yard, 2));
    gy_frames(GY_COOL + 1);
    T_NOT_NULL(gy_at(fix.yard, 2));
    remove(file);
    gy_end(&fix);
}

/* The slot of a Graveyard that went is another unit's: the old clock ends. */
TEST(wc3_graveyard, a_recycled_building_slot_ends_the_clock) {
    gyFix_t fix = gy_begin();
    edict_t *thinker = NULL;
    S_RunAbilityUpdates(fix.yard);
    FILTER_EDICTS(ent, ent->inuse && ent->owner == fix.yard && ent->think == graveyard_think) thinker = ent;
    T_NOT_NULL(thinker);
    if (thinker) {
        fix.yard->spawn_time++;
        level.time += 100 * GY_COOL;
        graveyard_think(thinker);
        T_ASSERT(!thinker->inuse);
    }
    T_EQ(gy_count(), 1u);
    gy_end(&fix);
}

#endif
