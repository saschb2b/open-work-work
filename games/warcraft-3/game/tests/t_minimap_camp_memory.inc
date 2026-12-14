/* #1096. 1.29.2 (tools/parity/probes/camp-memory.j on BootyBay, nothing in sight): camps whose creeps were removed
 * or killed kept their discs for minutes; the one a fog modifier then showed lost its disc and did not get it back
 * under fog. We dropped a camp's disc with its last creep, for every player. */
TEST(wc3_minimap_camps, a_camp_gone_out_of_sight_keeps_its_disc_until_its_spot_is_seen) {
    static UnitBalance_t b3 = { .level = 3 };
    mmcFixture_t f;
    edict_t *scout, *removed, *killed;

    mmc_begin(&f);
    scout = mmc_scout(0);
    removed = mmc_creep(&b3, 600.0f, 600.0f);
    killed = mmc_creep(&b3, -600.0f, 600.0f);
    mmc_frame();
    T_EQ(mmc_count(0, WC3_MINIMAP_CONTACT_CREEP_CAMP), 2);
    G_FreeEdict(removed);
    mmc_kill(killed);
    mmc_frame();
    T_EQ(mmc_count(0, WC3_MINIMAP_CONTACT_CREEP_CAMP), 2);
    scout->runtime.sight_radius.day = scout->runtime.sight_radius.night = 150.0f;
    scout->s.origin.x = scout->s.origin.y = 600.0f; /* player 0 sees the removed camp's spot */
    mmc_frame();
    mmc_frame();
    T_NULL(mmc_contact_at(0, 600.0f, 600.0f, WC3_MINIMAP_CONTACT_CREEP_CAMP));
    T_NOT_NULL(mmc_contact_at(0, -600.0f, 600.0f, WC3_MINIMAP_CONTACT_CREEP_CAMP));
    T_NOT_NULL(mmc_contact_at(1, 600.0f, 600.0f, WC3_MINIMAP_CONTACT_CREEP_CAMP)); /* player 1 did not see it */
    scout->s.origin.x = scout->s.origin.y = -900.0f;
    mmc_frame();
    mmc_frame();
    T_NULL(mmc_contact_at(0, 600.0f, 600.0f, WC3_MINIMAP_CONTACT_CREEP_CAMP)); /* seen empty: not back under fog */
    mmc_end(&f);
}

/* DotA 6.83c's main() makes a creep at each camp and removes it at once: 1.29.2 drew those camps' discs before its
 * creeps came (#1096), though no frame ever saw the creep. */
TEST(wc3_minimap_camps, a_creep_made_and_removed_before_a_frame_leaves_its_disc) {
    static UnitBalance_t b3 = { .level = 3 };
    mmcFixture_t f;

    mmc_begin(&f);
    mmc_scout(0);
    G_FreeEdict(mmc_creep(&b3, 600.0f, 600.0f));
    G_FreeEdict(mmc_creep(&b3, -600.0f, 600.0f));
    mmc_frame();
    T_EQ(mmc_count(0, WC3_MINIMAP_CONTACT_CREEP_CAMP), 2);
    T_NOT_NULL(mmc_contact_at(0, 600.0f, 600.0f, WC3_MINIMAP_CONTACT_CREEP_CAMP));
    mmc_end(&f);
}

/* DotA 6.83c's main() in order: RemoveUnit on each camp's creep (hidden now, freed at the frame's end), then a
 * whole-map FOG_OF_WAR_VISIBLE modifier for each base owner, created and destroyed. 1.29.2 kept the discs: what a
 * modifier writes at creation is explored ground, nobody's sight. Ours dropped them as seen. */
TEST(wc3_minimap_camps, a_camp_removed_before_a_startup_reveal_keeps_its_disc) {
    static UnitBalance_t b3 = { .level = 3 };
    mmcFixture_t f;
    fogModifier_t *reveal;

    mmc_begin(&f);
    mmc_scout(0);
    G_DeferFreeEdict(mmc_creep(&b3, 600.0f, 600.0f));
    reveal = G_FogModifierCreate(0, WC3_FOG_STATE_VISIBLE, true);
    T_NOT_NULL(reveal);
    reveal->is_rect = true;
    reveal->rect = MAKE(box2_t, .min = { -1000.0f, -1000.0f }, .max = { 1000.0f, 1000.0f });
    G_FowApplyModifierImmediately(reveal);
    G_FogModifierDestroy(reveal);
    mmc_frame();
    mmc_frame();
    T_NOT_NULL(mmc_contact_at(0, 600.0f, 600.0f, WC3_MINIMAP_CONTACT_CREEP_CAMP));
    mmc_end(&f);
}

/* Creeps that come later to a remembered camp draw their own disc over it (1.29.2, #1096: three Doom Guards made and
 * removed in main(), three more there at 1 s, showed the red disc under a green one; ours let the live camp take over),
 * and a camp that loses its first creep keeps one disc. */
TEST(wc3_minimap_camps, a_later_camp_draws_beside_a_remembered_disc) {
    static UnitBalance_t b7 = { .level = 7 };
    mmcFixture_t f;
    edict_t *first, *second;
    color32_t tint;
    uint32_t tough = 0, weak = 0;

    mmc_begin(&f);
    mmc_scout(0);
    first = mmc_creep(&b7, 600.0f, 600.0f); /* made and removed before main() ended: tough, 7 + 7 */
    second = mmc_creep(&b7, 700.0f, 600.0f);
    G_FreeEdict(first);
    G_FreeEdict(second);
    mmc_frame();
    T_EQ(mmc_count(0, WC3_MINIMAP_CONTACT_CREEP_CAMP), 1);
    first = mmc_creep(&b7, 600.0f, 600.0f);
    mmc_creep(&b7, 700.0f, 600.0f);
    mmc_frame();
    T_EQ(mmc_count(0, WC3_MINIMAP_CONTACT_CREEP_CAMP), 2);
    FOR_LOOP(i, globals.num_edicts) {
        edict_t *ent = g_edicts + i;
        if (!ent->inuse || G_MinimapMarkerContact(ent) != WC3_MINIMAP_CONTACT_CREEP_CAMP) continue;
        T_ASSERT(G_MinimapMarkerTint(ent, &tint));
        tough += mmc_color_is(tint, 210, 4, 5) && ent->s.model == MMC_TOUGH_MODEL; /* the remembered disc */
        weak += mmc_color_is(tint, 1, 201, 2) && ent->s.model == MMC_SMALL_MODEL;  /* the later camp's */
    }
    T_EQ(tough, 1);
    T_EQ(weak, 1);
    mmc_kill(first);
    mmc_frame();
    T_EQ(mmc_count(0, WC3_MINIMAP_CONTACT_CREEP_CAMP), 2);
    mmc_end(&f);
}
