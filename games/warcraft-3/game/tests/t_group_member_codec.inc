/* Included by g_save.c to exercise the group codec alongside the public round trip. */
TEST(wc3_save, expired_group_slots_can_outnumber_live_edicts) {
    cstring_t file = Test_TempPath("wc3-many-expired-group-slots.bin");
    setup_test_world();
    ggroup_t *group = G_AllocJassGroup();
    T_NOT_NULL(group);
    if (!group) return;
    uint32_t const group_id = group->handle_id;
    uint32_t const expired = globals.max_edicts;
    /* A reused edict may leave another null position in the same group after each removal. */
    bool const allocated = G_EnsureJassGroupMembers(group, expired + 1);
    T_ASSERT(allocated);
    if (!allocated) return;
    memset(group->units, 0, (size_t)expired * sizeof(*group->units));
    group->num_units = expired;
    edict_t *unit = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 100.0f, 100.0f);
    T_ASSERT(group_add_entity(group, unit));
    bool const saved = WriteGame(file);
    T_ASSERT(saved);
    bool const loaded = saved && ReadGame(file);
    T_ASSERT(loaded);
    if (loaded) {
        group = G_JassGroupByIndex(group_id);
        T_NOT_NULL(group);
        if (group && group->num_units == expired + 1) {
            T_NULL(group->units[0]);
            T_NULL(group->units[expired - 1]);
            T_ASSERT(group->units[expired] == unit && unit->inuse);
        }
        T_EQ(group ? group->num_units : 0, expired + 1);
    }
    remove(file);
}

static void gmr_reject_group_record(bool inuse, uint32_t declared, int member) {
    FILE *f = tmpfile();
    T_NOT_NULL(f);
    if (!f) return;
    uint32_t const script_id = 0;
    bool const ready = SaveBytes(f, &inuse, sizeof(inuse)) &&
                       SaveBytes(f, &script_id, sizeof(script_id)) &&
                       SaveBytes(f, &declared, sizeof(declared)) &&
                       SaveBytes(f, &member, sizeof(member)) &&
                       WriteFooter(f) && fseek(f, 0, SEEK_SET) == 0;
    T_ASSERT(ready);
    if (ready) T_ASSERT(!ReadGroups(f, 1));
    fclose(f);
}

TEST(wc3_save, group_codec_rejects_missing_members_and_impossible_counts) {
    gmr_reject_group_record(true, 2, -1); /* One member, then the footer. */
    gmr_reject_group_record(true, UINT32_MAX, -1);
    gmr_reject_group_record(true, 1, globals.max_edicts);
    gmr_reject_group_record(false, 1, -1);
}
