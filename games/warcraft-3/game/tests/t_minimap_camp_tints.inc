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

/* What allies show each other (docs/games/warcraft-3/ally-plans.md) lies behind the colours a frame carries. With the
 * camps' alone it has the room of all the others, which was still taken off: on a map with more tinted units than a
 * datagram holds nobody saw an ally's pointer. */
TEST(wc3_minimap_camps, allies_plans_follow_the_camp_colours) {
    static UnitBalance_t weak = { .level = 2 };
    uint16_t header, tints;
    uint8_t data[200] = { 0 }; /* 40 colours are 240 bytes */
    peersHeader_t plans;
    peerPointer_t pointer;
    mmcFixture_t f;
    mmc_begin(&f);
    FOR_LOOP(i, 40) {
        edict_t *unit = mmc_scout(0);
        G_SetUnitFlag(unit, UNIT_FLAG_VERTEX_COLOR_SET, true);
        unit->vertex_color = MAKE(color32_t, 0, 0, 200, 255);
    }
    mmc_creep(&weak, 500, 500);
    G_FowUpdate();
    G_ResetClientViews();
    level.alliances[0][1] = level.alliances[1][0] = 1u << ALLIANCE_PASSIVE | 1u << ALLIANCE_SHARED_VISION;
    FOR_LOOP(i, 2) game.clients[i].connected = true;
    G_ClientCommand(g_edicts, 3, (cstring_t[]){ "userinfo", "cl_ally_cursors", "1" });
    G_ClientCommand(g_edicts + 1, 3, (cstring_t[]){ "userinfo", "cl_share_plans", "1" });
    globals.ClientInput(g_edicts + 1, &(inputCmd_t){ .action = BZ_INPUT_POINTER, .pointer = { true, 10, 20 } });
    mmc_frame();
    T_EQ(G_WriteClientDatagram(g_edicts, data, sizeof(data)),
         sizeof(header) + sizeof(tints) + sizeof(uint16_t) + sizeof(color32_t) + sizeof(plans) + sizeof(pointer));
    memcpy(&header, data, sizeof(header)), memcpy(&tints, data + sizeof(header), sizeof(tints));
    memcpy(&plans, data + 10, sizeof(plans)), memcpy(&pointer, data + 10 + sizeof(plans), sizeof(pointer));
    T_EQ(header, BZ_GAME_DATAGRAM_ENTITY_TINTS | BZ_GAME_DATAGRAM_PEERS);
    T_EQ(tints, 1);
    T_EQ(plans.pointers, 1);
    T_EQ(pointer.id, 1); T_EQ(pointer.x, 10); T_EQ(pointer.y, 20);
    level.alliances[0][1] = level.alliances[1][0] = 0;
    FOR_LOOP(i, 2) game.clients[i].connected = false;
    G_ResetClientViews();
    mmc_end(&f);
}
