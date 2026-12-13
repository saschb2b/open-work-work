/* #1197. A camp disc remembered after its creeps went (#1096) is the player's knowledge, not something the units
 * rebuild: a load lost every such disc, so the minimap showed those camps cleared though nobody had seen them go. */
TEST(wc3_minimap_camps, a_remembered_camp_disc_survives_a_load_for_the_players_who_had_not_seen_it_go) {
    static UnitBalance_t b4 = { .level = 4 }, b6 = { .level = 6 }, b7 = { .level = 7 };
    cstring_t const filename = Test_TempPath("wc3-minimap-camp-memory.bin");
    mmcFixture_t f;
    edict_t *scout, *creeps[4], *middle, *tough;
    color32_t tint;

    mmc_begin(&f);
    scout = mmc_scout(0);
    creeps[0] = mmc_creep(&b4, 600.0f, 500.0f);  /* middle: 4 + 4 = 8, from 7 */
    creeps[1] = mmc_creep(&b4, 600.0f, 700.0f);
    creeps[2] = mmc_creep(&b6, -600.0f, 600.0f); /* tough: 6 + 7 = 13, from 12 */
    creeps[3] = mmc_creep(&b7, -500.0f, 600.0f);
    mmc_frame();
    FOR_LOOP(i, 4) G_FreeEdict(creeps[i]);
    mmc_frame();
    /* Player 0 sees the middle camp's spot empty; player 1 sees nothing. */
    scout->runtime.sight_radius.day = scout->runtime.sight_radius.night = 150.0f;
    scout->s.origin.x = scout->s.origin.y = 600.0f;
    mmc_frame();
    mmc_frame();
    scout->s.origin.x = scout->s.origin.y = -900.0f;
    mmc_frame();
    T_NULL(mmc_contact_at(0, 600.0f, 600.0f, WC3_MINIMAP_CONTACT_CREEP_CAMP));
    T_NOT_NULL(mmc_contact_at(1, 600.0f, 600.0f, WC3_MINIMAP_CONTACT_CREEP_CAMP));

    T_ASSERT(WriteGame(filename));
    T_ASSERT(ReadGame(filename));
    mmc_frame();
    middle = mmc_contact_at(1, 600.0f, 600.0f, WC3_MINIMAP_CONTACT_CREEP_CAMP);
    tough = mmc_contact_at(1, -550.0f, 600.0f, WC3_MINIMAP_CONTACT_CREEP_CAMP);
    T_NOT_NULL(middle);
    T_NOT_NULL(tough);
    T_ASSERT(G_MinimapMarkerTint(middle, &tint) && mmc_color_is(tint, 250, 120, 3));
    T_EQ(middle->s.model, MMC_SMALL_MODEL);
    T_FEQ(middle->s.scale, 1.5f, 0.0001f);
    T_ASSERT(G_MinimapMarkerTint(tough, &tint) && mmc_color_is(tint, 210, 4, 5));
    T_EQ(tough->s.model, MMC_TOUGH_MODEL);
    T_ASSERT(tough->s.renderfx & RF_HIDDEN);
    T_ASSERT(tough->s.flags & EF_NOT_SELECTABLE);
    /* Player 0 saw the middle camp go before the save and still has only the tough one. */
    T_NULL(mmc_contact_at(0, 600.0f, 600.0f, WC3_MINIMAP_CONTACT_CREEP_CAMP));
    T_NOT_NULL(mmc_contact_at(0, -550.0f, 600.0f, WC3_MINIMAP_CONTACT_CREEP_CAMP));

    /* After the load, seeing the spot still clears it, for that player only. */
    scout = NULL;
    FOR_LOOP(i, globals.num_edicts) if (g_edicts[i].inuse && g_edicts[i].class_id == MAKEFOURCC('h','f','o','o'))
        scout = g_edicts + i;
    T_NOT_NULL(scout);
    scout->s.origin.x = -550.0f, scout->s.origin.y = 600.0f;
    mmc_frame();
    mmc_frame();
    T_NULL(mmc_contact_at(0, -550.0f, 600.0f, WC3_MINIMAP_CONTACT_CREEP_CAMP));
    T_NOT_NULL(mmc_contact_at(1, -550.0f, 600.0f, WC3_MINIMAP_CONTACT_CREEP_CAMP));
    mmc_end(&f);
}

/* A save made in the frame that cleared a camp, before the marker pass saw it go, still remembers its disc. */
TEST(wc3_minimap_camps, a_camp_cleared_in_the_saved_frame_is_remembered_after_the_load) {
    static UnitBalance_t b3 = { .level = 3 };
    cstring_t const filename = Test_TempPath("wc3-minimap-camp-memory-frame.bin");
    mmcFixture_t f;
    edict_t *creep;

    mmc_begin(&f);
    mmc_scout(0);
    creep = mmc_creep(&b3, 600.0f, 600.0f);
    mmc_frame();
    mmc_kill(creep);
    T_ASSERT(WriteGame(filename));
    T_ASSERT(ReadGame(filename));
    mmc_frame();
    T_NOT_NULL(mmc_contact_at(0, 600.0f, 600.0f, WC3_MINIMAP_CONTACT_CREEP_CAMP));
    T_NOT_NULL(mmc_contact_at(1, 600.0f, 600.0f, WC3_MINIMAP_CONTACT_CREEP_CAMP));
    mmc_end(&f);
}
