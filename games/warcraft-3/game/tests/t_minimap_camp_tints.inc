/* DotA 6.83c needs 13676 bytes for all the tints against an 8192 byte datagram. The camp colours
 * fit on their own. Exercise the same limit with room for one colour and two tinted entities. */
TEST(wc3_minimap_camps, camp_colours_survive_an_oversized_unit_tint_list) {
    static UnitBalance_t weak = { .level = 2 };
    mmcFixture_t f;
    mmc_begin(&f);
    edict_t *scout = mmc_scout(0);
    G_SetUnitFlag(scout, UNIT_FLAG_VERTEX_COLOR_SET, true);
    scout->vertex_color = MAKE(color32_t, 0, 0, 200, 255);
    mmc_creep(&weak, 500, 500);
    G_FowUpdate();
    mmc_frame();
    edict_t *camp = mmc_contact_at(0, 500, 500, WC3_MINIMAP_CONTACT_CREEP_CAMP);
    T_NOT_NULL(camp);
    uint16_t header, count, number;
    color32_t tint;
    uint8_t data[sizeof(header) + sizeof(count) + sizeof(number) + sizeof(tint)] = { 0 };
    T_EQ(G_WriteClientDatagram(&g_edicts[0], data, sizeof(data)), sizeof(data));
    memcpy(&header, data, sizeof(header));
    memcpy(&count, data + sizeof(header), sizeof(count));
    memcpy(&number, data + sizeof(header) + sizeof(count), sizeof(number));
    memcpy(&tint, data + sizeof(data) - sizeof(tint), sizeof(tint));
    T_ASSERT(header & BZ_GAME_DATAGRAM_ENTITY_TINTS);
    T_EQ(count, 1);
    T_EQ(number, camp->s.number);
    T_ASSERT(mmc_color_is(tint, 1, 201, 2));
    mmc_end(&f);
}
