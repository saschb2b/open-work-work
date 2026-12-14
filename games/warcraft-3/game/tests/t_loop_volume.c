#ifdef BZ_TESTS
/*
 * t_loop_volume.c — a looping sound plays at its row's authored volume.
 *
 * A loop is an entity's s.sound; the client plays it at (255 - s.sound_damp) / 255. Each game frame sets sound_damp
 * from the loop's sound row (Volume 0..127, as one-shots use it), whoever set s.sound, so a doodad's Volume 90 loop
 * plays at 90/127 and a sound with no row at full volume. Covered through the real frame (globals.RunFrame).
 */
#include "test.h"
#include "t_utils.h"

void reset_entities(void);
void setup_test_world(void);
slkTestData_t *parse_slk_string(char const *);
void free_slk_rows(slkTestData_t *);
bool run_test_jass(cstring_t src);

#define LV_LOOP 72 // sound index the stand-in registry gives the doodad's loop
#define LV_RAW 73 // a sound index no row registered

static int lv_sound_index(cstring_t path, cstring_t alias) { (void)path, (void)alias; return LV_LOOP; }

/* One game frame, its scripts counted as started as a map's are once main has run. */
static void lv_frame(void) {
    level.started = level.scriptsStarted = true;
    level.time += FRAMETIME;
    globals.RunFrame();
    level.started = level.scriptsStarted = false;
}

TEST(wc3_loop_volume, a_loop_carries_its_rows_volume) {
    static char const doodads[] =
        "ID;PWXL;N;E\n"
        "B;X4;Y2;D0\n"
        "C;Y1;X1;K\"doodID\"\nC;Y1;X2;K\"dir\"\nC;Y1;X3;K\"file\"\nC;Y1;X4;K\"soundLoop\"\n"
        "C;Y2;X1;K\"ZZv1\"\nC;Y2;X2;K\"Doodads\\Test\"\nC;Y2;X3;K\"Cauldron\"\nC;Y2;X4;K\"TestQuietLoop\"\n"
        "E\n";
    static char const ambience[] =
        "ID;PWXL;N;E\n"
        "B;X4;Y2;D0\n"
        "C;Y1;X1;K\"SoundName\"\nC;Y1;X2;K\"FileNames\"\nC;Y1;X3;K\"DirectoryBase\"\nC;Y1;X4;K\"Volume\"\n"
        "C;Y2;X1;K\"TestQuietLoop\"\nC;Y2;X2;K\"QuietLoop.wav\"\nC;Y2;X3;K\"Sound\\Ambient\\\"\nC;Y2;X4;K90\n"
        "E\n";
    gameTestMedia_t const media = game_test_media;
    slkTestData_t *drows = parse_slk_string(doodads), *arows = parse_slk_string(ambience);
    slkTestData_t *dold = G_SetSLKRows("Doodads", drows), *aold = G_SetSLKRows("AmbienceSounds", arows);
    edict_t *doodad, *raw;

    reset_entities(); setup_test_world();
    T_ASSERT(run_test_jass("function main takes nothing returns nothing\nendfunction\n")); /* a frame runs a map's VM */
    game_test_media.SoundIndexAlias = lv_sound_index;
    doodad = G_Spawn();
    doodad->class_id = MAKEFOURCC('Z', 'Z', 'v', '1');
    SP_CallSpawn(doodad);
    raw = G_Spawn();
    raw->s.sound = LV_RAW;
    raw->s.sound_damp = 200; /* stale: a frame sets it anew */
    T_EQ(doodad->s.sound, LV_LOOP);

    lv_frame();
    T_EQ(doodad->s.sound_damp, 255 - (int)lrintf(90.0f / 127.0f * 255.0f)); /* 75 */
    T_EQ(raw->s.sound_damp, 0);
    doodad->s.sound = 0;
    lv_frame();
    T_EQ(doodad->s.sound_damp, 0); /* no loop, nothing to damp */

    game_test_media = media;
    G_SetSLKRows("Doodads", dold); free_slk_rows(drows);
    G_SetSLKRows("AmbienceSounds", aold); free_slk_rows(arows);
}

#endif
