#ifdef BZ_TESTS
/*
 * t_doodad_sound.c — a doodad's authored loop.
 *
 * Doodads.slk's soundLoop names a looping sound the doodad plays where it stands (LOca CauldronLoop, LWw0
 * WaterfallLoop, YOfn FountainLoop, ...; the labels are AmbienceSounds.slk or AbilitySounds.slk rows).
 * DestructableData.slk has no such column. The doodad is already an entity, so its loop is its own s.sound,
 * positional and on the ambient bus, sent with the doodad itself. Covered: the loop through the map-placement spawn,
 * the stock "_" for none, and a label no catalog has.
 */
#include "test.h"
#include "t_utils.h"

void reset_entities(void);
void setup_test_world(void);
slkTestData_t *parse_slk_string(char const *);
void free_slk_rows(slkTestData_t *);

#define DS_LOOP 71 // sound index the stand-in registry gives the loop's file

static char ds_path[MAX_PATHLEN];
static int ds_sound_index(cstring_t path, cstring_t alias) { (void)alias; snprintf(ds_path, sizeof(ds_path), "%s", path); return DS_LOOP; }

/* Three doodads with Doodads.slk's columns: one with a loop, one with retail's "_" and one with an unknown label. */
TEST(wc3_doodad_sound, sound_loop_plays_from_the_doodad_on_the_ambient_bus) {
    static char const doodads[] =
        "ID;PWXL;N;E\n"
        "B;X4;Y4;D0\n"
        "C;Y1;X1;K\"doodID\"\nC;Y1;X2;K\"dir\"\nC;Y1;X3;K\"file\"\nC;Y1;X4;K\"soundLoop\"\n"
        "C;Y2;X1;K\"ZZd1\"\nC;Y2;X2;K\"Doodads\\Test\"\nC;Y2;X3;K\"Cauldron\"\nC;Y2;X4;K\"TestCauldronLoop\"\n"
        "C;Y3;X1;K\"ZZd2\"\nC;Y3;X2;K\"Doodads\\Test\"\nC;Y3;X3;K\"Rock\"\nC;Y3;X4;K\"_\"\n"
        "C;Y4;X1;K\"ZZd3\"\nC;Y4;X2;K\"Doodads\\Test\"\nC;Y4;X3;K\"Odd\"\nC;Y4;X4;K\"NoSuchLoop\"\n"
        "E\n";
    static char const ambience[] =
        "ID;PWXL;N;E\n"
        "B;X4;Y2;D0\n"
        "C;Y1;X1;K\"SoundName\"\nC;Y1;X2;K\"FileNames\"\nC;Y1;X3;K\"DirectoryBase\"\nC;Y1;X4;K\"Volume\"\n"
        "C;Y2;X1;K\"TestCauldronLoop\"\nC;Y2;X2;K\"CauldronLoop1.wav\"\n"
        "C;Y2;X3;K\"Sound\\Ambient\\DoodadEffects\\\"\nC;Y2;X4;K90\n"
        "E\n";
    gameTestMedia_t const media = game_test_media;
    slkTestData_t *drows = parse_slk_string(doodads), *arows = parse_slk_string(ambience);
    slkTestData_t *dold = G_SetSLKRows("Doodads", drows), *aold = G_SetSLKRows("AmbienceSounds", arows);
    edict_t *ent[3];

    reset_entities(); setup_test_world();
    game_test_media.SoundIndexAlias = ds_sound_index;
    ds_path[0] = '\0';
    FOR_LOOP(i, 3) {
        ent[i] = G_Spawn();
        ent[i]->class_id = MAKEFOURCC('Z', 'Z', 'd', '1' + i);
        SP_CallSpawn(ent[i]);
        T_ASSERT(ent[i]->svflags & SVF_STATIC_SCENERY);
        T_ASSERT(!(ent[i]->s.flags & EF_SOUND_EVERYWHERE));
    }
    T_EQ(ent[0]->s.sound, DS_LOOP);
    T_STREQ(ds_path, "Sound\\Ambient\\DoodadEffects\\CauldronLoop1.wav");
    T_ASSERT(ent[0]->s.flags & EF_SOUND_AMBIENT);
    FOR_LOOP(i, 2) {
        T_EQ(ent[i + 1]->s.sound, 0);
        T_ASSERT(!(ent[i + 1]->s.flags & EF_SOUND_AMBIENT));
    }
    game_test_media = media;
    G_SetSLKRows("Doodads", dold); free_slk_rows(drows);
    G_SetSLKRows("AmbienceSounds", aold); free_slk_rows(arows);
}

#endif
