#ifdef BZ_TESTS
#include "../g_local.h"
#include "shared/test.h"

/* Tree Tag's YOlb Lightning Bolt: both stands are non-looping, 300 ms long, and every material layer fades to alpha 0
 * on the last frame. 1.29.2 keeps the bolt flashing at the map's obelisks; holding the last frame hid it. */
static Doodads_t dst_bolt_row = { .id = MAKEFOURCC('Y', 'O', 'l', 'b') };
static DestructableData_t dst_not_destructable;

static edict_t *dst_make_bolt(animation_t const *anim, uint32_t frame) {
    static umove_t move = { "stand", NULL, G_DoodadAnimationEnd };
    edict_t *ent = G_Spawn();
    ent->class_id = ent->s.class_id = dst_bolt_row.id;
    ent->data.Doodads = &dst_bolt_row;
    ent->data.DestructableData = &dst_not_destructable;
    ent->svflags |= SVF_STATIC_SCENERY;
    ent->animation = anim;
    ent->currentmove = &move;
    ent->think = monster_think;
    ent->s.frame = frame;
    return ent;
}

TEST(wc3_doodad_stand, a_nonlooping_stand_replays_on_any_doodad) {
    animation_t stand = { .name = "Stand", .interval = { 333, 633 }, .flags = 1 };
    animation_t alt = { .name = "Stand Alternate", .interval = { 833, 1133 }, .flags = 1 };
    edict_t *ent = dst_make_bolt(&stand, 600);

    ent->think(ent); /* the doodad's own thinker, as SP_SpawnDoodad leaves it */
    T_EQ(ent->s.frame, 333);
    T_ASSERT(!(ent->aiflags & AI_HOLD_FRAME));
    ent->animation = &alt;
    ent->s.frame = 1100;
    ent->think(ent);
    T_EQ(ent->s.frame, 833);
    T_ASSERT(!(ent->aiflags & AI_HOLD_FRAME));
    G_FreeEdict(ent);
}

TEST(wc3_doodad_stand, a_nonlooping_death_still_holds_its_last_frame) {
    animation_t death = { .name = "Death", .interval = { 1800, 1833 }, .flags = 1 };
    edict_t *ent = dst_make_bolt(&death, 1820);

    ent->think(ent);
    T_EQ(ent->s.frame, 1832);
    T_ASSERT(ent->aiflags & AI_HOLD_FRAME);
    G_FreeEdict(ent);
}
#endif
