#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"

/* Issue #605: art attached at "overhead" (the stuns of Storm Bolt, Thunder Clap and Bash, Inner Fire, Curse) sat at
 * the unit's radius x 2.5 instead of the model's own overhead point (Footman.mdx's "OverHead Ref"). The effect now
 * names the socket for the renderer and keeps the old height in its origin for a scene without the unit. */
#define OH_MODEL "TestUI\\Models\\anim_pulse.mdx" // fixture model of the test archive; any lasting art does

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);

TEST(wc3_effect_attach, overhead_art_names_the_overhead_socket_and_keeps_the_old_height) {
    edict_t *unit, *art;
    reset_entities(); setup_test_world(); level.time = 1000;
    unit = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 0, 0);
    unit->svflags |= SVF_MONSTER;
    unit->s.radius = 32.0f;
    art = G_SpawnModelEffect(OH_MODEL, NULL, unit, "overhead", false);
    T_NOT_NULL(art);
    if (!art) return;
    T_ASSERT(art->s.flags & EF_NAMED_ATTACHMENT);
    T_EQ(art->s.hover_value, unit->s.number + 1);
    T_EQ(art->s.name, G_NameConfigstring("Overhead"));
    T_FEQ(art->s.origin.z, unit->s.origin.z + unit->s.radius * 2.5f, 0.001f);
}

/* "origin" is a point of the model too (#3134): a Zeppelin's lies 73 below the unit, a Lumber Mill's 45 above it. */
TEST(wc3_effect_attach, origin_art_names_the_origin_socket) {
    edict_t *unit, *art;
    reset_entities(); setup_test_world(); level.time = 1000;
    unit = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 0, 0);
    unit->svflags |= SVF_MONSTER;
    art = G_SpawnModelEffect(OH_MODEL, NULL, unit, "origin", false);
    T_NOT_NULL(art);
    if (!art) return;
    T_ASSERT(art->s.flags & EF_NAMED_ATTACHMENT);
    T_EQ(art->s.name, G_NameConfigstring("Origin"));
    T_FEQ(art->s.origin.z, unit->s.origin.z, 0.001f);
}

#endif
