#ifdef BZ_TESTS
#include "t_utils.h"

static void qcs_recall(edict_t *player, float x, float y) {
    G_ClientCommand(player, 1, (cstring_t[]){ "quickcamera" });
    T_FEQ(player->client->camera.state.position.x, x, 0.001f);
    T_FEQ(player->client->camera.state.position.y, y, 0.001f);
}

TEST(wc3_quick_camera_start, uses_each_players_assigned_start_after_a_pan) {
    reset_entities();
    setup_test_world();
    mapInfo_t *map = (mapInfo_t *)level.mapinfo;
    mapPlayer_t const old_slot0 = map->players[0], old_slot1 = map->players[1], old_slot2 = map->players[2];
    box2_t const old_bounds = level.camera_bounds;
    level.camera_bounds = (box2_t){ .min = { -9000, -9000 }, .max = { 2000, 2000 } };
    map->players[0].startingPosition = (vec2_t){ 1280, -6848 };
    map->players[1].startingPosition = (vec2_t){ -6784, -2752 };
    map->players[2].startingPosition = (vec2_t){ 3100, 1200 };
    edict_t *first = &g_edicts[0], *second = &g_edicts[1];
    first->client = &game.clients[0];
    second->client = &game.clients[1];
    gameClient_t *a = first->client, *b = second->client;
    a->ps.number = 0;
    b->ps.number = 1;
    a->mapplayer = &map->players[0];
    b->mapplayer = &map->players[1];
    a->ps.start_location = 1;
    b->ps.start_location = 2;
    a->camera.quick_position_set = b->camera.quick_position_set = false;
    G_ClientSetCameraPosition(first, &map->players[0].startingPosition);
    G_ClientSetCameraPosition(second, &map->players[0].startingPosition);

    qcs_recall(first, -6784, -2752);
    qcs_recall(second, 2000, 1200);
    T_FEQ(a->camera.state.position.x, -6784, 0.001f);
    T_ASSERT(!a->camera.quick_position_set);
    T_ASSERT(!b->camera.quick_position_set);

    a->camera.quick_position = (vec2_t){ 700, 500 };
    a->camera.quick_position_set = true;
    qcs_recall(first, 700, 500);
    T_FEQ(b->camera.state.position.x, 2000, 0.001f);
    a->mapplayer = NULL;
    a->camera.quick_position = (vec2_t){ -500, 300 };
    qcs_recall(first, -500, 300);
    a->camera.quick_position_set = false;
    qcs_recall(first, -500, 300);
    a->mapplayer = &map->players[0];
    a->ps.start_location = -1;
    qcs_recall(first, -500, 300);
    a->ps.start_location = MAX_PLAYERS;
    qcs_recall(first, -500, 300);

    a->mapplayer = b->mapplayer = NULL;
    map->players[0] = old_slot0;
    map->players[1] = old_slot1;
    map->players[2] = old_slot2;
    level.camera_bounds = old_bounds;
    reset_entities();
}
#endif
