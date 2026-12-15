/* #2273. The Peon cutting across the approach holds its line until the
 * Peon coming straight up the same face has boarded. */
TEST(wc3_burrow_script_orders, crossing_peon_yields_the_entrance) {
    bsoWorld_t w = bso_begin();
    uint8_t cells[32 * 32] = {0};
    CM_SetupTestPathmap(32, 32, cells);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = {-512, -512}, .max = {512, 512}));
    w.burrow->collision = 96;
    gi.LinkEntity(w.burrow);
    edict_t *outer = w.peons[0], *inner = w.peons[1];
    outer->s.origin2 = (vec2_t){ -106, -231 };
    inner->s.origin2 = (vec2_t){ -54, -275 };
    FOR_LOOP(i, 2) {
        edict_t *peon = w.peons[i];
        peon->collision = 16;
        peon->unitinfo.MoveSpeed = 190;
        peon->s.model = 1;
        peon->facing = atan2f(-peon->s.origin2.y, -peon->s.origin2.x);
        gi.LinkEntity(peon);
        T_ASSERT(S_CargoOrderBoard(peon, w.burrow));
    }
    outer->currentmove->think(outer);
    T_FEQ(outer->s.origin2.y, -231, 0.01f);
    inner->currentmove->think(inner);
    T_ASSERT(inner->s.origin2.y > -275);
    inner->s.origin2 = (vec2_t){ 0, -128 };
    T_ASSERT(S_CargoTryLoad(w.burrow, inner));
    outer->currentmove->think(outer);
    T_ASSERT(outer->s.origin2.y > -231);
    bso_end(&w);
}
