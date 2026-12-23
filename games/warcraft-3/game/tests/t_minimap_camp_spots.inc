/* #3254. 1.29.2 (2026-12-23, camp-disc-rows.j, camp-disc-leaders.j, camp-disc-sight.j) draws one disc for each camp that
 * creeps fight in (units/creep_camp.c), exactly where the creep that began it was made. Ours chained creeps by their
 * distance and drew the disc at the mean of the living. */

static bool mmcs_disc(float x, float y) { return mmc_contact_at(0, x, y, WC3_MINIMAP_CONTACT_CREEP_CAMP) != NULL; }

/* A row of creeps has the same discs in whichever order its later ones are made: the first leads. */
TEST(wc3_minimap_camps, a_row_of_creeps_has_a_disc_at_each_leaders_place) {
    static UnitBalance_t b1 = { .level = 1 };
    mmcFixture_t f;

    mmc_begin(&f);
    mmc_scout(0);
    FOR_LOOP(i, 5) mmc_creep(&b1, 800.0f - 300.0f * (float)i, 700.0f); /* 320 is the reach: 800 and 500, 200 and -100, -400 */
    mmc_creep(&b1, 800.0f, -300.0f);
    mmc_creep(&b1, 200.0f, -300.0f); /* made before the one between them, which is as near to both: the older camp's */
    mmc_creep(&b1, 500.0f, -300.0f);
    mmc_frame();
    T_EQ(mmc_count(0, WC3_MINIMAP_CONTACT_CREEP_CAMP), 5);
    T_ASSERT(mmcs_disc(800.0f, 700.0f) && mmcs_disc(200.0f, 700.0f) && mmcs_disc(-400.0f, 700.0f));
    T_ASSERT(mmcs_disc(800.0f, -300.0f) && mmcs_disc(200.0f, -300.0f));
    mmc_end(&f);
}

/* Killed, removed, put elsewhere or given to a player: the disc stays where the creep that began the camp was made. */
TEST(wc3_minimap_camps, a_camps_disc_stays_where_its_first_creep_was_made) {
    static UnitBalance_t b3 = { .level = 3 };
    mmcFixture_t f;
    edict_t *first[4];

    mmc_begin(&f);
    mmc_scout(0);
    FOR_LOOP(i, 4) {
        first[i] = mmc_creep(&b3, 800.0f, 800.0f - 400.0f * (float)i);
        mmc_creep(&b3, 500.0f, 800.0f - 400.0f * (float)i);
    }
    mmc_frame();
    T_EQ(mmc_count(0, WC3_MINIMAP_CONTACT_CREEP_CAMP), 4);
    mmc_kill(first[0]);
    G_FreeEdict(first[1]);
    first[2]->s.origin.x = -300.0f;
    first[3]->s.player = 1;
    mmc_frame();
    T_EQ(mmc_count(0, WC3_MINIMAP_CONTACT_CREEP_CAMP), 4);
    FOR_LOOP(i, 4) T_ASSERT(mmcs_disc(800.0f, 800.0f - 400.0f * (float)i));
    mmc_end(&f);
}

/* A creeps' building is of a camp like a creep, first or alone; a ward is of none; the thirteenth creep is one too many
 * and begins the next camp. */
TEST(wc3_minimap_camps, buildings_have_discs_wards_none_and_a_camp_holds_twelve) {
    static UnitBalance_t b0 = { .level = 0 }, b1 = { .level = 1 };
    mmcFixture_t f;
    edict_t *hut[2], *ward;

    mmc_begin(&f);
    mmc_scout(0);
    FOR_LOOP(i, 2) {
        hut[i] = mmc_creep(&b0, 800.0f, 800.0f - 500.0f * (float)i);
        hut[i]->runtime.flags |= UNIT_BALANCE_BUILDING;
        hut[i]->s.flags |= EF_BUILDING;
    }
    mmc_creep(&b1, 500.0f, 800.0f); /* a Gnoll beside the first hut */
    ward = mmc_creep(&b0, -800.0f, 800.0f);
    ward->targtype = TARG_WARD;
    G_CreepCampJoin(ward);
    mmc_frame();
    T_EQ(mmc_count(0, WC3_MINIMAP_CONTACT_CREEP_CAMP), 2);
    T_ASSERT(mmcs_disc(800.0f, 800.0f) && mmcs_disc(800.0f, 300.0f));

    FOR_LOOP(i, 12) mmc_creep(&b1, 0.0f, 10.0f * (float)i);
    mmc_frame();
    T_EQ(mmc_count(0, WC3_MINIMAP_CONTACT_CREEP_CAMP), 3);
    mmc_creep(&b1, 200.0f, 0.0f);
    mmc_frame();
    T_EQ(mmc_count(0, WC3_MINIMAP_CONTACT_CREEP_CAMP), 4);
    T_ASSERT(mmcs_disc(0.0f, 0.0f) && mmcs_disc(200.0f, 0.0f));
    mmc_end(&f);
}

/* The creep that began the camp may be long gone when the game is saved: the others still know the place
 * (edict_t.camp_spot). A creep that changes its form keeps its camp's place too. */
TEST(wc3_minimap_camps, a_camps_place_outlives_its_first_creep_and_a_load) {
    static UnitBalance_t b3 = { .level = 3 };
    cstring_t const filename = Test_TempPath("wc3-minimap-camp-spot.bin");
    mmcFixture_t f;
    edict_t *first;

    mmc_begin(&f);
    mmc_scout(0);
    first = mmc_creep(&b3, 600.0f, 600.0f);
    mmc_creep(&b3, 700.0f, 500.0f);
    mmc_frame();
    G_FreeEdict(first);
    mmc_frame();
    T_ASSERT(WriteGame(filename));
    T_ASSERT(ReadGame(filename));
    mmc_frame();
    T_EQ(mmc_count(0, WC3_MINIMAP_CONTACT_CREEP_CAMP), 1);
    T_ASSERT(mmcs_disc(600.0f, 600.0f));
    mmc_end(&f);
}

/* A Hero of the creeps that a script revives is back in its camp, so the disc its players still remember is that camp's
 * again, not a second one, after a load too (campMemory_t.camp). */
TEST(wc3_minimap_camps, a_creep_that_lives_again_takes_its_remembered_disc) {
    static UnitBalance_t b3 = { .level = 3 };
    cstring_t const filename = Test_TempPath("wc3-minimap-camp-revived.bin");
    mmcFixture_t f;
    edict_t *creep;

    mmc_begin(&f);
    mmc_scout(0);
    creep = mmc_creep(&b3, 600.0f, 600.0f);
    mmc_frame();
    mmc_kill(creep);
    mmc_frame();
    T_EQ(mmc_count(0, WC3_MINIMAP_CONTACT_CREEP_CAMP), 1);
    T_ASSERT(WriteGame(filename));
    T_ASSERT(ReadGame(filename));
    mmc_frame();
    creep = mmcr_unit_at(600.0f, 600.0f);
    T_NOT_NULL(creep);
    creep->health.value = 100.0f;
    creep->svflags &= ~SVF_DEADMONSTER;
    mmc_frame();
    T_EQ(mmc_count(0, WC3_MINIMAP_CONTACT_CREEP_CAMP), 1);
    mmc_end(&f);
}
