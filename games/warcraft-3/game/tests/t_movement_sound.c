#ifdef BZ_TESTS
/*
 * t_movement_sound.c — a unit's movement loop.
 *
 * UnitUI's MovementSoundLabel (umsl: HumanKnightMovement, CatapultMovement, HumanSteamTankMovement, ...) names an
 * AmbienceSounds.slk loop retail plays while the unit walks: hooves, treads, a zeppelin's engine. It was parsed and
 * never played. The loop is the unit's s.sound while it holds its Walk pose, which s_move.c gives only to a step it
 * takes, and nothing else on a unit (a building's construction loop) is overwritten or cleared by it. Covered: a move
 * order through the scheduler starts and ends it, death ends it, and an existing loop keeps its slot.
 */
#include "test.h"
#include "t_utils.h"
#include "../skills/s_skills.h"

void reset_entities(void);
void setup_test_world(void);
slkTestData_t *parse_slk_string(char const *);
void free_slk_rows(slkTestData_t *);
void G_RunEntities(void);
void monster_think(edict_t *self);
void unit_stand(edict_t *self);
void unit_die(edict_t *self, edict_t *attacker);
bool unit_issueorder(edict_t *self, cstring_t order, vec2_t const *point);
bool WriteGame(cstring_t filename);
bool ReadGame(cstring_t filename);

#define MS_LOOP 81         // sound index the stand-in registry gives the movement loop's file
#define MS_CONSTRUCTION 55 // another loop already on the entity (a building's construction loop)
#define MS_FRAMES 40       // frames; 300 units at 300 per second arrive in 10, with room for the turn

typedef struct { slkTestData_t *rows, *old; gameTestMedia_t media; UnitProfile_t profile; edict_t *unit; } moveFix_t;

static int ms_sound_index(cstring_t path, cstring_t alias) {
    (void)alias;
    return !strcmp(path, "Units\\Human\\Knight\\HorseLoop1.wav") ? MS_LOOP : 0;
}

/* A Footman that rides: the profile row names an AmbienceSounds row shaped as retail's HumanKnightMovement. */
static void ms_setup(moveFix_t *fix) {
    static char const ambience[] =
        "ID;PWXL;N;E\n"
        "B;X4;Y2;D0\n"
        "C;Y1;X1;K\"SoundName\"\nC;Y1;X2;K\"FileNames\"\nC;Y1;X3;K\"DirectoryBase\"\nC;Y1;X4;K\"Volume\"\n"
        "C;Y2;X1;K\"TestKnightMovement\"\nC;Y2;X2;K\"HorseLoop1.wav\"\nC;Y2;X3;K\"Units\\Human\\Knight\\\"\nC;Y2;X4;K55\n"
        "E\n";
    edict_t *ent;

    reset_entities(); setup_test_world();
    fix->media = game_test_media;
    game_test_media.SoundIndexAlias = ms_sound_index;
    fix->rows = parse_slk_string(ambience); fix->old = G_SetSLKRows("AmbienceSounds", fix->rows);
    ent = fix->unit = alloc_test_unit(MAKEFOURCC('h', 'f', 'o', 'o'), 0, 0);
    fix->profile = *ent->data.UnitProfile;
    fix->profile.movementSoundLabel = "TestKnightMovement";
    ent->data.UnitProfile = &fix->profile;
    ent->health.value = ent->health.max_value = 100;
    ent->svflags |= SVF_MONSTER;
    ent->movetype = MOVETYPE_STEP;
    ent->stand = unit_stand;
    ent->die = unit_die;
    ent->think = monster_think;
    ent->unitinfo.MoveSpeed = 300;
    ent->targtype = TARG_GROUND;
    G_RegisterUnitSounds(ent);
    unit_stand(ent);
    gi.LinkEntity(ent);
}

static void ms_done(moveFix_t *fix) {
    G_SetSLKRows("AmbienceSounds", fix->old); free_slk_rows(fix->rows);
    game_test_media = fix->media;
}

TEST(wc3_movement_sound, move_order_plays_the_loop_until_arrival) {
    vec2_t const goal = { 300, 0 };
    bool heard = false;
    moveFix_t fix;

    ms_setup(&fix);
    T_EQ(fix.unit->s.sound, 0);
    T_ASSERT(unit_issueorder(fix.unit, "move", &goal));
    FOR_LOOP(i, MS_FRAMES) {
        level.time += FRAMETIME;
        G_RunEntities();
        if (!fix.unit->movement) break;
        heard |= fix.unit->s.sound == MS_LOOP;
        /* The loop sounds exactly while the unit holds its Walk pose. */
        T_EQ(fix.unit->s.sound, !strncasecmp(fix.unit->animation_request, "walk", 4) ? MS_LOOP : 0);
    }
    T_ASSERT(heard);
    T_NULL(fix.unit->movement);
    T_FEQ(fix.unit->s.origin2.x, goal.x, 32.0f);
    T_EQ(fix.unit->s.sound, 0);
    ms_done(&fix);
}

TEST(wc3_movement_sound, death_ends_the_loop) {
    vec2_t const goal = { 600, 0 };
    moveFix_t fix;

    ms_setup(&fix);
    T_ASSERT(unit_issueorder(fix.unit, "move", &goal));
    FOR_LOOP(i, 5) { level.time += FRAMETIME; G_RunEntities(); }
    T_EQ(fix.unit->s.sound, MS_LOOP);
    unit_die(fix.unit, NULL);
    T_EQ(fix.unit->s.sound, 0);
    ms_done(&fix);
}

/* unitSounds_t.movement is saved with the unit's sounds: a loaded walking unit still ends its loop when it stops. */
TEST(wc3_movement_sound, loop_survives_a_save) {
    /* A per-process scratch path: build/tests/ is shared by the TFT and ROC shards, which run this test at once. */
    cstring_t filename = Test_TempPath("wc3-movement-sound.sav");
    moveFix_t fix;
    uint32_t index;

    ms_setup(&fix);
    index = (uint32_t)(fix.unit - g_edicts);
    G_SetUnitAnimation(fix.unit, "walk");
    T_ASSERT(WriteGame(filename));
    fix.unit->sound->movement = 0;
    fix.unit->s.sound = 0;
    T_ASSERT(ReadGame(filename));
    T_NOT_NULL(g_edicts[index].sound);
    if (g_edicts[index].sound) T_EQ(g_edicts[index].sound->movement, MS_LOOP);
    T_EQ(g_edicts[index].s.sound, MS_LOOP);
    g_edicts[index].data.UnitProfile = &fix.profile;
    G_SetUnitAnimation(g_edicts + index, "stand");
    T_EQ(g_edicts[index].s.sound, 0);
    remove(filename);
    ms_done(&fix);
}

/* Another loop on the entity keeps its slot: Walk does not replace it and Stand does not clear it. */
TEST(wc3_movement_sound, another_loop_keeps_its_slot) {
    moveFix_t fix;

    ms_setup(&fix);
    fix.unit->s.sound = MS_CONSTRUCTION;
    G_SetUnitAnimation(fix.unit, "walk");
    T_EQ(fix.unit->s.sound, MS_CONSTRUCTION);
    G_SetUnitAnimation(fix.unit, "stand");
    T_EQ(fix.unit->s.sound, MS_CONSTRUCTION);
    /* A unit type without a movement label plays nothing. */
    fix.unit->s.sound = 0;
    fix.profile.movementSoundLabel = "_";
    G_RegisterUnitSounds(fix.unit);
    G_SetUnitAnimation(fix.unit, "walk");
    T_EQ(fix.unit->s.sound, 0);
    ms_done(&fix);
}

#endif
