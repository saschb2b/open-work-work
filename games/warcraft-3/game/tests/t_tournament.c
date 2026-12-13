#ifdef BZ_TESTS
#include "test.h"
#include "../g_local.h"
#include "../g_tournament.h"
#include "../hud/hud_local.h"

void reset_entities(void);
void setup_test_world(void);
edict_t *alloc_test_unit(uint32_t class_id, float x, float y);

/* Capture what the real shortcut scheduler unicasts, including the recipient.
 * The player and observer send identical commands. Only one may get the board. */
static char output[8192];
static edict_t *recipient;
static uint32_t deliveries;

static void capture_frame(pfWriteType_t type, void const *data) {
    if (type != PF_UIFRAME) return;
    uiFrame_t const *frame = data;
    if (frame->text) strlcat(output, frame->text, sizeof(output));
    if (frame->onclick) strlcat(output, frame->onclick, sizeof(output));
    strlcat(output, "|", sizeof(output));
}

static void capture_recipient(edict_t *ent) {
    recipient = ent;
    deliveries++;
}

static void watch_command(uint32_t slot, cstring_t panel) {
    output[0] = 0;
    recipient = NULL;
    deliveries = 0;
    G_ClientCommand(&g_edicts[slot], 2, (cstring_t[]){ "tournament", panel });
    G_UpdateClientUnitShortcuts();
}

TEST(wc3_tournament, only_the_watcher_gets_every_players_live_economy) {
    void (*write)(pfWriteType_t, void const *) = gi.Write;
    void (*send)(edict_t *) = gi.unicast;
    reset_entities();
    setup_test_world();
    UI_ResetHud();
    FOR_LOOP(i, 3) {
        game.clients[i].connected = true;
        game.clients[i].shortcuts.dirty = false;
        game.clients[i].ps.stats[PLAYERSTATE_OBSERVER] = i == 2;
        game.clients[i].ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 3120 + i;
    }
    game.clients[0].ps.name = "North";
    game.clients[1].ps.name = "South";
    game.clients[2].ps.name = "Ref";
    gi.Write = capture_frame;
    gi.unicast = capture_recipient;
    level.framenum = 60000 / FRAMETIME;
    watch_command(0, "stats");
    T_ASSERT(!strstr(output, "3121"));
    watch_command(2, "stats");
    T_ASSERT(recipient == &g_edicts[2]);
    T_ASSERT(strstr(output, "North") && strstr(output, "South"));
    T_ASSERT(strstr(output, "3120|") && strstr(output, "3121|") && !strstr(output, "3122|"));
    T_ASSERT(strstr(output, "01:00") && strstr(output, "APM"));
    G_ClientCommand(&g_edicts[2], 3, (cstring_t[]){ "tournament", "vision", "0" });
    T_ASSERT(G_FowPlayersShareVision(2, 0) && !G_FowPlayersShareVision(2, 1));
    G_ClientCommand(&g_edicts[2], 3, (cstring_t[]){ "tournament", "vision", "2" });
    T_ASSERT(!G_FowPlayersShareVision(2, 1));
    watch_command(2, "all");
    T_ASSERT(G_FowPlayersShareVision(2, 1) && !G_FowPlayersShareVision(0, 1));
    output[0] = 0;
    deliveries = 0;
    G_UpdateClientUnitShortcuts();
    T_EQ(deliveries, 0);
    game.clients[1].ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 9426;
    level.framenum += 1000 / FRAMETIME;
    G_UpdateClientUnitShortcuts();
    T_ASSERT(recipient == &g_edicts[2] && strstr(output, "9426|"));
    watch_command(2, "trends");
    T_ASSERT(strstr(output, "Gathered"));
    watch_command(2, "army");
    T_ASSERT(strstr(output, "0 workers"));
    FOR_LOOP(i, 2) {
        edict_t *unit = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 100, 100);
        unit->s.player = 1;
        unit->svflags |= SVF_MONSTER;
    }
    G_ClientCommand(&g_edicts[2], 3, (cstring_t[]){ "tournament", "roster", "1" });
    G_UpdateClientUnitShortcuts();
    T_ASSERT(strstr(output, "2 x ") && strstr(output, "All armies"));
    watch_command(2, "production");
    T_ASSERT(strstr(output, "No activity"));
    edict_t *hall = alloc_test_unit(MAKEFOURCC('h','t','o','w'), 0, 0);
    hall->svflags |= SVF_MONSTER;
    hall->build = alloc_test_unit(MAKEFOURCC('h','p','e','a'), 0, 0);
    hall->build->health.value = 0.5f * hall->build->health.max_value;
    watch_command(2, "production");
    T_ASSERT(strstr(output, "Build 50%"));
    edict_t *hero = alloc_test_unit(MAKEFOURCC('H','p','a','l'), 0, 0);
    hero->svflags |= SVF_MONSTER;
    hero->unit_state->hero.level = 3;
    watch_command(2, "heroes");
    T_ASSERT(strstr(output, "Free camera") && strstr(output, "Lv 3"));
    char number[16];
    snprintf(number, sizeof(number), "%u", (unsigned)(hero - g_edicts));
    G_ClientCommand(&g_edicts[2], 3, (cstring_t[]){ "tournament", "follow", number });
    T_ASSERT(game.clients[2].camera.target_controller == hero);
    watch_command(2, "free");
    T_ASSERT(!game.clients[2].camera.target_controller);
    G_ClientCommand(&g_edicts[2], 6, (cstring_t[]){ "tournament", "series", "5", "2", "1", "Club final" });
    G_ClientCommand(&g_edicts[2], 6, (cstring_t[]){ "tournament", "series", "3", "2", "2", "Invalid" });
    watch_command(2, "cinema");
    T_ASSERT(strstr(output, "Club final    BO5    2 - 1"));
    T_ASSERT((game.clients[2].ps.uiflags & TV_HIDE_HUD) == TV_HIDE_HUD);
    watch_command(2, "close");
    T_ASSERT(strstr(output, "tournament stats") && !strstr(output, "9426"));
    T_ASSERT(!(game.clients[2].ps.uiflags & TV_HIDE_HUD));
    gi.Write = write;
    gi.unicast = send;
    FOR_LOOP(i, 3) {
        game.clients[i].ps.name = NULL;
        game.clients[i].ps.stats[PLAYERSTATE_OBSERVER] = 0;
        game.clients[i].connected = false;
    }
    UI_ResetHud();
}

/* A projector must leave a quiet base for a real fight, stay on the shot
 * between hits, and return to the tour without any more input. */
TEST(wc3_tournament, cinema_directs_only_the_observer) {
    reset_entities();
    setup_test_world();
    UI_ResetHud();
    gameClient_t *viewer = &game.clients[8];
    viewer->ps.stats[PLAYERSTATE_OBSERVER] = 1;
    viewer->connected = true;
    viewer->ps.client_ui_state = CLIENT_UI_GAME;
    level.framenum = 1;
    level.camera_bounds = (box2_t){ .min = { -8000, -8000 }, .max = { 8000, 8000 } };
    FOR_LOOP(i, 8) {
        game.clients[i].connected = true;
        game.clients[i].ps.stats[PLAYERSTATE_OBSERVER] = 0;
        edict_t *unit = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 500 * i, 100);
        unit->s.player = i;
        unit->svflags |= SVF_MONSTER;
    }
    G_ClientCommand(&g_edicts[0], 2, (cstring_t[]){ "tournament", "cinema" });
    G_ClientCommand(&g_edicts[8], 2, (cstring_t[]){ "tournament", "cinema" });
    vec2_t point;
    T_ASSERT(!G_TournamentShot(&game.clients[0], &point));
    T_ASSERT(G_TournamentShot(viewer, &point));
    T_EQ((int)point.x, 0);
    level.framenum += 9000 / FRAMETIME;
    T_ASSERT(G_TournamentShot(viewer, &point));
    T_EQ((int)point.x, 500);
    edict_t *target = &g_edicts[globals.num_edicts - 1];
    level.framenum += 5000 / FRAMETIME;
    G_TournamentHit(target, target - 1, 25);
    T_ASSERT(G_TournamentShot(viewer, &point));
    T_ASSERT(point.x >= 3000 && point.x <= 3500);
    level.framenum++;
    T_ASSERT(G_TournamentShot(viewer, &point) && point.x >= 3000);
    level.framenum += 10000 / FRAMETIME;
    T_ASSERT(G_TournamentShot(viewer, &point) && point.x == 1000);
    for (uint32_t seat = 3; seat < 8; seat++) {
        level.framenum += 8000 / FRAMETIME;
        T_ASSERT(G_TournamentShot(viewer, &point) && point.x == 500 * seat);
    }
    /* With simultaneous waves, the two highest damage lanes mustn't alternate forever. */
    edict_t *runner = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 0, 0);
    runner->s.player = PLAYER_NEUTRAL_AGGRESSIVE;
    uint32_t seen = 0;
    FOR_LOOP(shot, 8) {
        level.framenum += 8000 / FRAMETIME;
        FOR_LOOP(i, 8) G_TournamentHit(runner, target - i, 100 + i);
        T_ASSERT(G_TournamentShot(viewer, &point));
        seen |= 1u << (tournament.views[8].focus - 1);
    }
    T_EQ(seen, 255);
    G_ClientCommand(&g_edicts[8], 2, (cstring_t[]){ "tournament", "close" });
    T_ASSERT(!G_TournamentShot(viewer, &point));
    viewer->ps.stats[PLAYERSTATE_OBSERVER] = 0;
    FOR_LOOP(i, 9) game.clients[i].connected = false;
    level.camera_bounds = (box2_t){0};
    UI_ResetHud();
}

/* A hero-free map with two lanes. Neutral runners move through tower range
 * without ever acquiring an attack target. Both defenses have to get airtime. */
TEST(wc3_tournament, incoming_creeps_and_tower_fire_pick_the_defending_lane) {
    reset_entities();
    setup_test_world();
    UI_ResetHud();
    gameClient_t *viewer = &game.clients[2];
    viewer->ps.stats[PLAYERSTATE_OBSERVER] = 1;
    viewer->ps.client_ui_state = CLIENT_UI_GAME;
    viewer->connected = true;
    level.framenum = 1;
    level.camera_bounds = (box2_t){ .min = {-6000,-6000}, .max = {6000,6000} };
    edict_t *towers[2], *wave[4];
    FOR_LOOP(i, 2) {
        game.clients[i].connected = true;
        game.clients[i].ps.stats[PLAYERSTATE_OBSERVER] = 0;
        towers[i] = alloc_test_unit(MAKEFOURCC('h','t','o','w'), i * 4000, 0);
        towers[i]->s.player = i;
        towers[i]->s.flags |= EF_BUILDING;
        towers[i]->svflags |= SVF_MONSTER;
    }
    FOR_LOOP(i, 4) {
        wave[i] = alloc_test_unit(MAKEFOURCC('h','f','o','o'), i ? 4200 : 200, i * 20);
        wave[i]->s.player = PLAYER_NEUTRAL_AGGRESSIVE;
        wave[i]->svflags |= SVF_MONSTER;
        wave[i]->movement = G_AllocMovement();
        gi.LinkEntity(wave[i]);
    }
    G_ClientCommand(&g_edicts[2], 2, (cstring_t[]){ "tournament", "cinema" });
    vec2_t point;
    T_ASSERT(G_TournamentShot(viewer, &point) && point.x >= 4000);
    level.framenum += 8000 / FRAMETIME;
    G_TournamentHit(wave[1], towers[1], 500);
    G_TournamentHit(wave[0], towers[0], 10);
    T_ASSERT(G_TournamentShot(viewer, &point) && point.x <= 200);
    level.framenum += 8000 / FRAMETIME;
    G_TournamentHit(towers[1], wave[2], 50);
    T_ASSERT(G_TournamentShot(viewer, &point) && point.x >= 4000);
    viewer->ps.stats[PLAYERSTATE_OBSERVER] = 0;
    FOR_LOOP(i, 3) game.clients[i].connected = false;
    level.camera_bounds = (box2_t){0};
    UI_ResetHud();
}
#endif
