/* #1096. 1.29.2 ranks a creep camp by the creeps standing when main() ends and keeps that rank (2026-12-14, probes on a
 * 64-tile map): three Doom Guards made in main() were red, the same from a 0 s timer green, a Gnoll made in main() with
 * two Doom Guards from a 1 s timer green. Ours summed the levels of whatever creeps stood there, DotA's script-made
 * camps included, which 1.29.2 draws green. */

static edict_t *mmcr_unit_at(float x, float y) {
    FOR_LOOP(i, globals.num_edicts) {
        edict_t *ent = g_edicts + i;
        if (ent->inuse && (ent->svflags & SVF_MONSTER) && fabsf(ent->s.origin.x - x) <= 1.0f &&
            fabsf(ent->s.origin.y - y) <= 1.0f)
            return ent;
    }
    return NULL;
}

static bool mmcr_camp_is(float x, float y, uint8_t r, uint8_t g, uint8_t b) {
    color32_t tint;
    edict_t const *marker = mmc_contact_at(0, x, y, WC3_MINIMAP_CONTACT_CREEP_CAMP);
    return marker && G_MinimapMarkerTint(marker, &tint) && mmc_color_is(tint, r, g, b);
}

TEST(wc3_minimap_camps, a_camp_made_after_main_is_weak_and_later_creeps_add_no_level) {
    static UnitBalance_t b1 = { .level = 1 }, b7 = { .level = 7 };
    mmcFixture_t f;

    mmc_begin(&f);
    mmc_scout(0);
    mmc_creep(&b1, -600.0f, 600.0f); /* made before main() ends: weak, 1 */
    mmc_frame();
    mmc_creep(&b7, 600.0f, 600.0f);  /* a later camp, 7 + 7 */
    mmc_creep(&b7, 700.0f, 600.0f);
    mmc_creep(&b7, -500.0f, 600.0f); /* later creeps in the first camp, 1 + 7 + 7 */
    mmc_creep(&b7, -600.0f, 700.0f);
    mmc_frame();
    T_EQ(mmc_count(0, WC3_MINIMAP_CONTACT_CREEP_CAMP), 2);
    T_ASSERT(mmcr_camp_is(650.0f, 600.0f, 1, 201, 2));
    T_EQ(mmc_contact_at(0, 650.0f, 600.0f, WC3_MINIMAP_CONTACT_CREEP_CAMP)->s.model, MMC_SMALL_MODEL);
    T_ASSERT(mmcr_camp_is(-1700.0f / 3.0f, 1900.0f / 3.0f, 1, 201, 2));
    mmc_end(&f);
}

/* The boundary is main()'s return, not the first frame: a 0 s timer started in main() fires in the same frame
 * (G_RunTimers after G_StartScripts), and 1.29.2 ranked its creeps as later ones. */
TEST(wc3_minimap_camps, a_zero_second_timer_creep_is_later_than_main) {
    mmcFixture_t f;
    edict_t *made_in_main, *made_by_timer;

    mmc_begin(&f);
    mmc_scout(0);
    /* run_test_jass calls main() itself; the frame's G_StartScripts calls it again, as the game does once. */
    T_ASSERT(run_test_jass(
        "globals\n    integer calls = 0\nendglobals\n"
        "function Late takes nothing returns nothing\n"
        "    call CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'nzep', 640, -640, 0)\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "    set calls = calls + 1\n"
        "    if calls == 2 then\n"
        "        call CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'nzep', -640, 640, 0)\n"
        "        call TimerStart(CreateTimer(), 0, false, function Late)\n"
        "    endif\n"
        "endfunction\n"));
    level.scriptsStarted = false;
    mmc_frame();
    made_in_main = mmcr_unit_at(-640.0f, 640.0f);
    made_by_timer = mmcr_unit_at(640.0f, -640.0f);
    T_NOT_NULL(made_in_main);
    T_NOT_NULL(made_by_timer);
    T_EQ(made_in_main->camp_tier, 1);  /* stamped: weak, the fixture's creep has no level */
    T_EQ(made_by_timer->camp_tier, 0); /* not stamped */
    mmc_end(&f);
}

/* The rank rides the creeps (edict_t.camp_tier) through a save, keeps through deaths after the load, and a new map
 * ranks its own creeps afresh. */
TEST(wc3_minimap_camps, a_camp_rank_survives_a_load_and_a_new_map_ranks_again) {
    static UnitBalance_t b6 = { .level = 6 }, b7 = { .level = 7 };
    cstring_t const filename = Test_TempPath("wc3-minimap-camp-rank.bin");
    mmcFixture_t f;
    edict_t *member;

    mmc_begin(&f);
    mmc_scout(0);
    mmc_creep(&b6, 600.0f, 600.0f); /* tough: 6 + 7 = 13 */
    mmc_creep(&b7, 700.0f, 600.0f);
    mmc_frame();
    T_ASSERT(mmcr_camp_is(650.0f, 600.0f, 210, 4, 5));
    T_ASSERT(WriteGame(filename));
    T_ASSERT(ReadGame(filename));
    mmc_frame();
    T_ASSERT(mmcr_camp_is(650.0f, 600.0f, 210, 4, 5));
    member = mmcr_unit_at(700.0f, 600.0f);
    T_NOT_NULL(member);
    mmc_kill(member);
    mmc_creep(&b7, 600.0f, 700.0f); /* a later creep joins: no level, no rank of its own */
    mmc_frame();
    T_ASSERT(mmcr_camp_is(600.0f, 650.0f, 210, 4, 5)); /* the living creeps at 600,600 and 600,700 */
    mmc_end(&f);

    mmc_begin(&f);
    mmc_scout(0);
    mmc_creep(&b6, 600.0f, 600.0f); /* the next map's camp, alone: weak */
    mmc_frame();
    T_ASSERT(mmcr_camp_is(600.0f, 600.0f, 1, 201, 2));
    mmc_end(&f);
}

/* Creeps made and removed one after another inside main() still make one camp of all of them: 1.29.2 drew three Doom
 * Guards made and removed in turn as one red disc (tools/parity/probes/camp-tier-spot.j); a removed unit waits for its
 * free to the frame's end (G_DeferFreeEdict). Ours ranked each alone and drew a green disc. */
TEST(wc3_minimap_camps, creeps_removed_in_turn_inside_main_rank_one_camp) {
    static UnitBalance_t b7 = { .level = 7 };
    mmcFixture_t f;

    mmc_begin(&f);
    mmc_scout(0);
    G_DeferFreeEdict(mmc_creep(&b7, 600.0f, 600.0f)); /* tough: 7 + 7 */
    G_DeferFreeEdict(mmc_creep(&b7, 700.0f, 600.0f));
    mmc_frame();
    mmc_frame();
    T_EQ(mmc_count(0, WC3_MINIMAP_CONTACT_CREEP_CAMP), 1);
    T_ASSERT(mmcr_camp_is(600.0f, 600.0f, 210, 4, 5) || mmcr_camp_is(650.0f, 600.0f, 210, 4, 5));
    mmc_end(&f);
}
