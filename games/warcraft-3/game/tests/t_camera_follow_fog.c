#ifdef BZ_TESTS
/*
 * t_camera_follow_fog.c — a player's own camera follow ends with the selection of a unit it does not control (#2201,
 * #2138, docs/architecture/fog-leaks.md). `camera selected` and `+portraitcamera` need the unit selected only when
 * they start; the follow then ran until released, and ps.vieworigin carried an enemy's position through the fog after
 * the selection had dropped it. A script's SetCameraTargetController is the map's own and stays.
 */
#include "t_utils.h"

#define CFF_SIGHT 600.0f // world units; the viewer's one unit sees this far from the origin
#define CFF_NEAR 256.0f // world units; inside that sight
#define CFF_FAR 2000.0f // world units; far outside it

static edict_t *cff_unit(uint32_t player, float x, float sight) {
    edict_t *unit = alloc_test_unit(MAKEFOURCC('h','f','o','o'), x, 0);
    unit->svflags |= SVF_MONSTER, unit->s.player = player;
    unit->health.value = unit->health.max_value = 100;
    unit->runtime.sight_radius.day = unit->runtime.sight_radius.night = sight;
    return unit;
}

static gameClient_t *cff_begin(void) {
    gameClient_t *client = &game.clients[0];
    reset_entities(); setup_test_world(); level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    client->connected = true, client->ps.number = 0, g_edicts[0].client = client;
    level.camera_bounds = (box2_t){ .min = { -4096.0f, -4096.0f }, .max = { 4096.0f, 4096.0f } };
    G_FowInit(); G_FowConnectPlayer(0);
    return client;
}

TEST(wc3_camera_follow_fog, following_an_enemy_ends_when_the_fog_takes_it) {
    cstring_t focus[] = { "camera", "selected" };
    gameClient_t *client = cff_begin();
    edict_t *enemy;
    cff_unit(0, 0, CFF_SIGHT);
    enemy = cff_unit(1, CFF_NEAR, 0);
    G_FowUpdate();
    G_SelectEntity(client, enemy);
    G_ClientCommand(&g_edicts[0], 2, focus);
    T_ASSERT(client->camera.target_controller == enemy);
    enemy->s.origin.x = enemy->s.origin2.x = CFF_FAR;
    G_FowUpdate();
    G_UpdateClientSelections();
    T_ASSERT(!G_IsEntitySelected(client, enemy));
    T_NULL(client->camera.target_controller); /* it kept following, and the camera showed where the enemy went */
    client->connected = false;
    G_FowShutdown();
}

TEST(wc3_camera_follow_fog, own_units_and_scripts_keep_their_follow) {
    cstring_t focus[] = { "camera", "selected" };
    gameClient_t *client = cff_begin();
    edict_t *own = cff_unit(0, 0, CFF_SIGHT), *enemy = cff_unit(1, CFF_FAR, 0);
    G_FowUpdate();
    G_SelectEntity(client, own);
    G_ClientCommand(&g_edicts[0], 2, focus);
    G_DeselectEntity(client, own);
    G_UpdateClientSelections();
    T_ASSERT(client->camera.target_controller == own); /* a unit of its own may be followed unselected, as before */
    /* SetCameraTargetController on an enemy in fog: the map's cinematic, not the player's follow. */
    client->camera.target_controller = enemy, client->camera.target_mode = CAMERA_TARGET_FOLLOW;
    G_UpdateClientSelections();
    T_ASSERT(client->camera.target_controller == enemy);
    client->connected = false;
    G_FowShutdown();
}

/* The mode is in the raw client record (save version 257): a loaded game's follow of an enemy still ends with it. */
TEST(wc3_camera_follow_fog, the_follow_mode_survives_a_save) {
    cstring_t filename = Test_TempPath("wc3-camera-follow-fog.bin"), focus[] = { "camera", "selected" };
    gameClient_t *client = cff_begin();
    edict_t *enemy;
    cff_unit(0, 0, CFF_SIGHT);
    enemy = cff_unit(1, CFF_NEAR, 0);
    G_FowUpdate();
    G_SelectEntity(client, enemy);
    G_ClientCommand(&g_edicts[0], 2, focus);
    T_ASSERT(WriteGame(filename));
    client->camera.target_mode = CAMERA_TARGET_FOLLOW; /* only the load can bring it back */
    T_ASSERT(ReadGame(filename));
    T_EQ(client->camera.target_mode, CAMERA_TARGET_SELECTION);
    T_ASSERT(client->camera.target_controller == enemy);
    G_DeselectEntity(client, enemy);
    G_UpdateClientSelections();
    T_NULL(client->camera.target_controller);
    client->connected = false;
    G_FowShutdown();
    remove(filename);
}

#endif
