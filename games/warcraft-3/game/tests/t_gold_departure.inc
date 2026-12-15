/* #2024. The Peasant ordered at 1.00 is still at its start at 1.05.
 * Even facing its destination it cannot spend the frame before the order. */
TEST(wc3_gold_trip_pace, order_frame_has_no_travel_budget) {
    slkTestData_t *rows, *old;
    gtpWorker_t w;
    gtp_install(&rows, &old);
    edict_t *mine = gtp_world(430);
    level.time = 1000;
    gtp_worker(&w, mine, 0);
    w.ent->facing = DEG2RAD(180);
    w.ent->unitinfo.TurnSpeed = 0.2f;
    w.ent->unitinfo.PropWindow = DEG2RAD(60);
    float const x = w.ent->s.origin2.x;
    G_RunEntities();
    T_FEQ(w.ent->s.origin2.x, x, 0.001f);
    level.time += FRAMETIME;
    G_RunEntities();
    T_ASSERT(w.ent->s.origin2.x < x);
    T_ASSERT(x - w.ent->s.origin2.x <= 190 * 0.08f + 0.01f);
    gtp_restore(rows, old);
}
