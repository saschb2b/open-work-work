#ifdef BZ_TESTS
/*
 * t_fog_effect_leak.c — what a player's snapshot carries of special effects it cannot see (#2138,
 * docs/architecture/fog-leaks.md). An effect's edict keeps G_Spawn's player 0, so the snapshot's ownership shortcut
 * sent Player 0 and everyone Player 0 shares vision with every effect on the map: spell art in fog, buff art on
 * enemies in fog. Art attached to a unit is drawn on that unit, so it is seen exactly when the unit is; art on an
 * invisible enemy in plain sight gave the unit away.
 */

#include "t_utils.h"
#include "common/replay.h"

#define FEL_MODEL "TestUI\\Models\\anim_pulse.mdx" // fixture model of the test archive; only visibility is tested
#define FEL_SIGHT 600.0f // world units; the viewer's one unit sees this far from the origin
#define FEL_NEAR 256.0f // world units; inside that sight
#define FEL_FAR 2000.0f // world units; far outside it, never explored

static edict_t *fel_unit(uint32_t player, float x, float sight) {
    edict_t *unit = alloc_test_unit(MAKEFOURCC('h','f','o','o'), x, 0);
    unit->svflags |= SVF_MONSTER, unit->s.player = player;
    unit->health.value = unit->health.max_value = 100;
    unit->runtime.sight_radius.day = unit->runtime.sight_radius.night = sight;
    return unit;
}

static void fel_begin(void) {
    reset_entities(); setup_test_world(); level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    G_FowInit(); G_FowConnectPlayer(0); G_FowConnectPlayer(1);
}

TEST(wc3_fog_effect_leak, player_zero_gets_no_effect_in_its_fog) {
    vec2_t const near = { FEL_NEAR, 0 }, far = { FEL_FAR, 0 };
    edict_t *seen, *hidden, *enemy, *on_enemy;
    fel_begin();
    fel_unit(0, 0, FEL_SIGHT);
    enemy = fel_unit(1, FEL_FAR, 0);
    seen = G_SpawnModelEffect(FEL_MODEL, &near, NULL, NULL, false);
    hidden = G_SpawnModelEffect(FEL_MODEL, &far, NULL, NULL, false);
    on_enemy = G_SpawnModelEffect(FEL_MODEL, NULL, enemy, "origin", false);
    T_NOT_NULL(seen); T_NOT_NULL(hidden); T_NOT_NULL(on_enemy);
    G_FowUpdate();
    T_ASSERT(globals.CanSeeEntity(0, seen));
    T_ASSERT(!globals.CanSeeEntity(0, hidden));   /* Flame Strike's art in fog went to Player 0 */
    T_ASSERT(!globals.CanSeeEntity(0, on_enemy)); /* and buff art on an enemy in fog, which moves with it */
    T_ASSERT(!globals.CanSeeEntity(1, seen));     /* the enemy sees neither the origin nor Player 0's art there */
    T_ASSERT(globals.CanSeeEntity(1, on_enemy));  /* its own unit's art, wherever the unit is */
    T_ASSERT(globals.CanSeeEntity(BZ_REPLAY_OBSERVER, hidden)); /* the replay's full view sees all */
    G_FowShutdown();
}

TEST(wc3_fog_effect_leak, art_on_an_invisible_enemy_hides_with_it) {
    edict_t *enemy, *art;
    fel_begin();
    fel_unit(0, 0, FEL_SIGHT);
    enemy = fel_unit(1, FEL_NEAR, 0);
    art = G_SpawnModelEffect(FEL_MODEL, NULL, enemy, "overhead", false);
    T_NOT_NULL(art);
    G_FowUpdate();
    T_ASSERT(globals.CanSeeEntity(0, enemy) && globals.CanSeeEntity(0, art));
    enemy->runtime.flags |= UNIT_BALANCE_PERMANENT_INVISIBLE;
    T_ASSERT(!globals.CanSeeEntity(0, enemy));
    T_ASSERT(!globals.CanSeeEntity(0, art)); /* the art in a seen cell marked where the invisible unit stood */
    T_ASSERT(globals.CanSeeEntity(1, art));
    G_FowShutdown();
}

/* ShowUnit(unit, false) takes the unit's art along (#3133). Without the unit in the scene the art stood on the ground for
 * the unit's own player. */
TEST(wc3_fog_effect_leak, art_on_a_hidden_unit_hides_with_it) {
    edict_t *own, *art;
    fel_begin();
    own = fel_unit(0, 0, FEL_SIGHT);
    art = G_SpawnModelEffect(FEL_MODEL, NULL, own, "overhead", false);
    T_NOT_NULL(art);
    G_FowUpdate();
    T_ASSERT(globals.CanSeeEntity(0, art));
    own->s.renderfx |= RF_HIDDEN;
    T_ASSERT(!globals.CanSeeEntity(0, art));
    T_ASSERT(!globals.CanSeeEntity(BZ_REPLAY_OBSERVER, art));
    T_ASSERT(unit_addtimedstatus(own, "Binv", 1, 10.0f));
    T_ASSERT(globals.CanSeeEntity(0, art)); /* the same flag also means invisible, which its player sees through */
    own->s.renderfx &= ~RF_HIDDEN;
    G_FowShutdown();
}

/* The mark is in the raw edict record (save version 256): a loaded game's art stays nobody's. */
TEST(wc3_fog_effect_leak, effects_stay_unowned_through_a_save) {
    cstring_t filename = Test_TempPath("wc3-fog-effect-leak.bin");
    vec2_t const far = { FEL_FAR, 0 };
    edict_t *art;
    uint32_t index;
    fel_begin();
    fel_unit(0, 0, FEL_SIGHT);
    art = G_SpawnModelEffect(FEL_MODEL, &far, NULL, NULL, false);
    T_NOT_NULL(art);
    index = (uint32_t)(art - g_edicts);
    T_ASSERT(WriteGame(filename));
    art->unit_flags &= ~UNIT_FLAG_SPECIAL_EFFECT; /* only the load can bring it back */
    T_ASSERT(ReadGame(filename));
    art = g_edicts + index;
    T_ASSERT(art->unit_flags & UNIT_FLAG_SPECIAL_EFFECT);
    G_FowUpdate();
    T_ASSERT(!globals.CanSeeEntity(0, art));
    G_FowShutdown();
    remove(filename);
}

#endif
