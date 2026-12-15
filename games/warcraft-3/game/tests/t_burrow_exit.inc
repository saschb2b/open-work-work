/* #2273. Reverse admission without changing creation order. The first
 * passenger gets the first free cell on the south row in either case. */
TEST(wc3_burrow_script_orders, standdown_places_peons_in_admission_order) {
    bsoWorld_t w = bso_begin();
    uint8_t cells[32 * 32] = {0};
    for (int y = 13; y < 19; y++)
        for (int x = 13; x < 19; x++)
            cells[x + y * 32] = 2;
    CM_SetupTestPathmap(32, 32, cells);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = {-512, -512}, .max = {512, 512}));
    w.burrow->collision = 96;
    gi.LinkEntity(w.burrow);
    FOR_LOOP(i, 2) {
        FOR_LOOP(j, 2) {
            edict_t *peon = w.peons[i ^ j];
            peon->collision = 16;
            peon->s.model = 1;
            peon->s.origin2 = (vec2_t){ 0, -128 };
            gi.LinkEntity(peon);
            T_ASSERT(S_CargoTryLoad(w.burrow, peon));
        }
        T_ASSERT(unit_issueimmediateorder(w.burrow, "standdown"));
        T_FEQ(w.peons[i]->s.origin2.x, -80, 0.01f);
        T_FEQ(w.peons[i ^ 1]->s.origin2.x, -16, 0.01f);
    }
    bso_end(&w);
}
