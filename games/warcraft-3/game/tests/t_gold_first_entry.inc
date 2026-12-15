/* Separate arrival and the first, unpaced delivery from later trips (#2024).
 * A Peasant just outside reach walks once, stays put inside, then deposits once. */
TEST(wc3_gold_trip_pace, first_entry_stops_the_walk_until_the_load_is_ready) {
    slkTestData_t *rows, *old;
    gtpWorker_t w;
    gtp_install(&rows, &old);
    edict_t *mine = gtp_world(430);
    gtp_worker(&w, mine, 0);
    gameClient_t *client = &game.clients[0];
    client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 0;
    w.ent->facing = DEG2RAD(180);
    level.time += FRAMETIME;
    G_RunEntities();
    T_ASSERT(!S_GoldMineWorkerIsInside(w.ent));
    vec2_t const at = w.ent->s.origin2;
    T_ASSERT(at.x < GTP_MINE_X + 100);
    for (int i = 0; i < 10; i++) {
        level.time += FRAMETIME;
        G_RunEntities();
        T_ASSERT(S_GoldMineWorkerIsInside(w.ent));
        T_FEQ(w.ent->s.origin2.x, at.x, 0.001f);
        T_FEQ(w.ent->s.origin2.y, at.y, 0.001f);
        T_EQ(client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 0);
    }
    for (int i = 0; i < 40 && !client->ps.stats[PLAYERSTATE_RESOURCE_GOLD]; i++) {
        level.time += FRAMETIME;
        G_RunEntities();
        T_EQ(S_GoldTripPace(w.ent), 1.0f);
    }
    T_EQ(client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 10);
    T_EQ(mine->resources, 12490u);
    T_ASSERT(!S_GoldMineWorkerIsInside(w.ent));
    gtp_restore(rows, old);
}
