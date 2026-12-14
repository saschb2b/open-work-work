#ifdef BZ_TESTS
/*
 * t_ambient_loop.c — the map's day and night ambience.
 *
 * Retail's Blizzard.j plays it: SetAmbientDaySound and SetAmbientNightSound (called by World Editor's main with the
 * tileset's [DayAmbience]/[NightAmbience] labels from WorldEditData.txt) create CreateMIDISound(label, 20, 20) and
 * start the one for the current time of day; InitDNCSounds' GAME_STATE_TIME_OF_DAY triggers stop one and start the
 * other at dawn and dusk. The labels name UI\SoundInfo\AmbientMusic.slk rows (LordaeronSummerDay.wav, ...).
 * CreateMIDISound returned null, so no map had ambience. Covered: a started MIDI sound is the loop of one world
 * entity, on the ambient bus, heard everywhere and sent to every player; stopping the other sound leaves it; stopping
 * it ends it; dusk swaps day for night through the real time-of-day scheduler; the entity survives a save.
 */
#include "test.h"
#include "t_utils.h"
#include "../g_minimap_markers.h"

bool run_test_jass(cstring_t src);
void reset_entities(void);
void setup_test_world(void);
slkTestData_t *parse_slk_string(char const *);
void free_slk_rows(slkTestData_t *);
bool WriteGame(cstring_t filename);
bool ReadGame(cstring_t filename);
void G_RunEntities(void);

#define AL_DAY 61   // sound index the stand-in registry gives the day file
#define AL_NIGHT 62 // sound index the stand-in registry gives the night file
#define AL_FRAMES 20 // frames; 2 s of a 480 s day is 0.1 game hours, past 18:00 from 17.98

typedef struct { slkTestData_t *rows, *old; gameTestMedia_t media; bool ok; } ambientFix_t;

/* AmbientMusic.slk's shape: the directory has no trailing backslash and the volume is retail's 5. */
static int al_sound_index(cstring_t path, cstring_t alias) {
    (void)alias;
    if (!strcmp(path, "Sound\\Ambient\\Test\\TestDay.wav")) return AL_DAY;
    if (!strcmp(path, "Sound\\Ambient\\Test\\TestNight.wav")) return AL_NIGHT;
    return 0;
}

static void al_setup(ambientFix_t *fix, cstring_t script) {
    static char const music[] =
        "ID;PWXL;N;E\n"
        "B;X4;Y3;D0\n"
        "C;Y1;X1;K\"SoundName\"\nC;Y1;X2;K\"FileNames\"\nC;Y1;X3;K\"DirectoryBase\"\nC;Y1;X4;K\"Volume\"\n"
        "C;Y2;X1;K\"TestDay\"\nC;Y2;X2;K\"TestDay.wav\"\nC;Y2;X3;K\"Sound\\Ambient\\Test\"\nC;Y2;X4;K5\n"
        "C;Y3;X1;K\"TestNight\"\nC;Y3;X2;K\"TestNight.wav\"\nC;Y3;X3;K\"Sound\\Ambient\\Test\"\nC;Y3;X4;K5\n"
        "E\n";
    reset_entities(); setup_test_world();
    fix->media = game_test_media;
    game_test_media.SoundIndexAlias = al_sound_index;
    fix->rows = parse_slk_string(music); fix->old = G_SetSLKRows("AmbientMusic", fix->rows);
    fix->ok = fix->old && run_test_jass(script);
}

static void al_done(ambientFix_t *fix) {
    if (fix->old) G_SetSLKRows("AmbientMusic", fix->old);
    free_slk_rows(fix->rows);
    game_test_media = fix->media;
}

/* The world entity that plays the ambience, and how many there are. */
static edict_t *al_entity(uint32_t *count) {
    edict_t *found = NULL;
    *count = 0;
    FILTER_EDICTS(ent, ent->inuse && (ent->s.flags & EF_SOUND_EVERYWHERE)) { found = ent; (*count)++; }
    return found;
}

/* Blizzard.j's shape: two MIDI sounds, the day one started by main, and the calls its DNC triggers make. */
#define AL_SCRIPT_HEAD \
    "globals\n" \
    "  sound day = null\n" \
    "  sound night = null\n" \
    "  trigger dusk = null\n" \
    "endglobals\n" \
    "function to_night takes nothing returns nothing\n" \
    "  call StopSound(day, false, true)\n" \
    "  call StartSound(night)\n" \
    "endfunction\n" \
    "function stop_day takes nothing returns nothing\n" \
    "  call StopSound(day, false, true)\n" \
    "endfunction\n" \
    "function stop_night takes nothing returns nothing\n" \
    "  call StopSound(night, false, true)\n" \
    "endfunction\n" \
    "function start_day takes nothing returns nothing\n" \
    "  call StartSound(day)\n" \
    "endfunction\n" \
    "function main takes nothing returns nothing\n" \
    "  set day = CreateMIDISound(\"TestDay\", 20, 20)\n" \
    "  set night = CreateMIDISound(\"TestNight\", 20, 20)\n" \
    "  call BJassAssert(day != null and night != null, \"CreateMIDISound returns a sound for an AmbientMusic label\")\n" \
    "  call StartSound(day)\n"

static cstring_t const al_script = AL_SCRIPT_HEAD "endfunction\n";

TEST(wc3_ambient_loop, midi_sound_is_one_world_loop_heard_everywhere) {
    ambientFix_t fix;
    uint32_t count;
    edict_t *ent;

    al_setup(&fix, al_script);
    T_ASSERT(fix.ok);
    ent = al_entity(&count);
    T_EQ(count, 1u);
    T_NOT_NULL(ent);
    if (ent) {
        T_EQ(ent->s.sound, AL_DAY);
        T_ASSERT(ent->s.flags & EF_SOUND_AMBIENT);
        T_EQ(ent->s.model, 0);
        /* No fog, no minimap marker and no distance keeps it from a player's snapshot, nor a full one. */
        FOR_LOOP(i, MAX_PLAYERS) T_ASSERT(G_SnapshotCanSeeEntity(i, ent));
        T_ASSERT(G_IsSnapshotPriorityEntity(5, ent));
    }
    /* Dusk in Blizzard.j: stop the day, start the night; the night plays on the same entity. */
    jass_callbyname(level.vm, "to_night", false);
    ent = al_entity(&count);
    T_EQ(count, 1u);
    if (ent) T_EQ(ent->s.sound, AL_NIGHT);
    /* SetAmbientDaySound stops the old day sound when a script replaces it: the night keeps playing. */
    jass_callbyname(level.vm, "stop_day", false);
    if (ent) T_EQ(ent->s.sound, AL_NIGHT);
    jass_callbyname(level.vm, "stop_night", false);
    if (ent) T_EQ(ent->s.sound, 0);
    jass_callbyname(level.vm, "start_day", false);
    T_ASSERT(al_entity(&count) == ent);
    T_EQ(count, 1u);
    if (ent) T_EQ(ent->s.sound, AL_DAY);
    al_done(&fix);
}

/* A label AmbientMusic.slk does not have plays nothing, as retail's CreateMIDISound of an unknown label. */
TEST(wc3_ambient_loop, unknown_label_starts_no_loop) {
    ambientFix_t fix;
    uint32_t count;

    al_setup(&fix,
        "function main takes nothing returns nothing\n"
        "  call StartSound(CreateMIDISound(\"NoSuchAmbience\", 20, 20))\n"
        "endfunction\n");
    T_ASSERT(fix.ok);
    T_NULL(al_entity(&count));
    T_EQ(count, 0u);
    al_done(&fix);
}

/* InitDNCSounds' dusk trigger, driven by the game's own clock: G_RunFrame crosses 18:00 and the loop turns night. */
TEST(wc3_ambient_loop, dusk_trigger_swaps_day_for_night_through_the_clock) {
    ambientFix_t fix;
    uint32_t count;
    edict_t *ent;

    al_setup(&fix, AL_SCRIPT_HEAD
        "  set dusk = CreateTrigger()\n"
        "  call TriggerRegisterGameStateEvent(dusk, GAME_STATE_TIME_OF_DAY, GREATER_THAN_OR_EQUAL, 18.0)\n"
        "  call TriggerAddAction(dusk, function to_night)\n"
        "endfunction\n");
    T_ASSERT(fix.ok);
    G_SetTimeOfDay(17.98f);
    ent = al_entity(&count);
    T_NOT_NULL(ent);
    if (ent) T_EQ(ent->s.sound, AL_DAY);
    level.started = level.scriptsConfigured = level.scriptsStarted = true;
    FOR_LOOP(i, AL_FRAMES) globals.RunFrame();
    level.started = level.scriptsConfigured = level.scriptsStarted = false;
    T_ASSERT(G_GetTimeOfDay() >= 18.0f);
    ent = al_entity(&count);
    T_EQ(count, 1u);
    if (ent) T_EQ(ent->s.sound, AL_NIGHT);
    al_done(&fix);
}

/* The loop is an ordinary edict: a save keeps it, and the restored sound handles still drive it. */
TEST(wc3_ambient_loop, loop_and_midi_handles_survive_a_save) {
    /* A per-process scratch path: build/tests/ is shared by the TFT and ROC shards, whose concurrent writes of one
     * fixed file failed WriteGame on Windows. */
    cstring_t filename = Test_TempPath("wc3-ambient-loop.sav");
    ambientFix_t fix;
    uint32_t count;
    edict_t *ent;

    al_setup(&fix, al_script);
    T_ASSERT(fix.ok);
    T_ASSERT(WriteGame(filename));
    ent = al_entity(&count);
    if (ent) ent->s.sound = 0, ent->s.flags = 0;
    T_ASSERT(ReadGame(filename));
    ent = al_entity(&count);
    T_EQ(count, 1u);
    if (ent) T_EQ(ent->s.sound, AL_DAY);
    if (ent) T_ASSERT(ent->s.flags & EF_SOUND_AMBIENT);
    jass_callbyname(level.vm, "to_night", false);
    T_ASSERT(al_entity(&count) == ent);
    if (ent) T_EQ(ent->s.sound, AL_NIGHT);
    remove(filename);
    al_done(&fix);
}

#endif
