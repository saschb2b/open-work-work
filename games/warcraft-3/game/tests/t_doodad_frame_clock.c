#ifdef BZ_TESTS
#include "../g_local.h"
#include "t_utils.h"
#include "shared/test.h"
#include "common/stb_slk.h"

/* EF_FRAME_CLOCK: a doodad whose animation runs says so in its snapshot, and the renderer advances its frame between
 * two server samples, forward through the loop (issue #1317: Tree Tag's 300 ms YOlb bolt was drawn from 10 Hz samples
 * and lerped backwards from 533 to 333). A sequence held on its last frame is off the clock. */
TEST(wc3_doodad_frame_clock, a_running_doodad_is_on_the_clock_and_a_held_one_is_not) {
    static char const *slk =
        "ID;PWXL;N;E\n"
        "C;Y1;X1;K\"ID\"\nC;Y1;X2;K\"file\"\nC;Y1;X3;K\"numVar\"\n"
        "C;Y2;X1;K\"ASv0\"\n"
        "C;Y2;X2;K\"Buildings\\Other\\ElvenFishVillageBuilding0\\ElvenFishVillageBuilding0\"\n"
        "C;Y2;X3;K1\nE\n";
    slkTestData_t *rows = parse_slk_string(slk), *saved = G_SetSLKRows("Doodads", rows);
    animation_t const death = { .name = "Death", .interval = { 1800, 1833 }, .flags = 1 };
    box2_t const area = { .min = { -1, -1 }, .max = { 1, 1 } };
    edict_t *ent = G_Spawn();

    ent->class_id = MAKEFOURCC('A', 'S', 'v', '0');
    SP_CallSpawn(ent); /* same path as a war3map.doo placement: enters its Stand */
    T_ASSERT(G_IsDoodad(ent));
    T_ASSERT(ent->s.flags & EF_FRAME_CLOCK);
    ent->s.frame = 6666; /* the Stand's last frame: it replays and stays on the clock */
    ent->think(ent);
    T_EQ(ent->s.frame, 4167);
    T_ASSERT(ent->s.flags & EF_FRAME_CLOCK);
    ent->animation = &death; /* a one-shot Death holds its last frame, as Prologue01's banner */
    ent->s.frame = 1820;
    ent->think(ent);
    T_EQ(ent->s.frame, 1832);
    T_ASSERT(ent->aiflags & AI_HOLD_FRAME);
    T_ASSERT(!(ent->s.flags & EF_FRAME_CLOCK));
    T_EQ(G_SetDoodadAnimationRect(&area, ent->class_id, "stand", false), 1); /* a script starts it again */
    T_ASSERT(ent->s.flags & EF_FRAME_CLOCK);
    G_FreeEdict(ent);
    G_SetSLKRows("Doodads", saved); free_slk_rows(rows);
}
#endif
