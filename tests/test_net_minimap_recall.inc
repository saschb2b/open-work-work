static void recall_packet(int flags) {
    uint8_t bytes[32];
    sizeBuf_t msg;
    SZ_Init(&msg, bytes, sizeof(bytes));
    MSG_WriteByte(&msg, svc_minimap_ping);
    MSG_WriteFloat(&msg, 100); MSG_WriteFloat(&msg, 200); MSG_WriteFloat(&msg, 1);
    MSG_WriteLong(&msg, -1);
    MSG_WriteByte(&msg, flags);
    msg.readcount = 0;
    CL_ParseServerMessage(&msg);
    T_EQ(msg.readcount, msg.cursize);
}

TEST(net, minimap_recall_reset_preserves_visible_pings_and_accepts_new_alerts) {
    int const alert = MINIMAP_PING_ALERT | MINIMAP_PING_REMEMBER;
    test_client_stubs_init();
    CL_ClearMinimap();
    recall_packet(MINIMAP_PING_RESET_RECALL);
    T_EQ(CL_MinimapPingCount(), 0);
    recall_packet(alert);
    recall_packet(0);
    recall_packet(MINIMAP_PING_EXTRA_EFFECTS);
    T_EQ(CL_MinimapRecentCount(), 1);
    T_EQ(CL_MinimapPingCount(), 3);
    recall_packet(MINIMAP_PING_RESET_RECALL);
    T_EQ(CL_MinimapRecentCount(), 0);
    T_EQ(CL_MinimapPingCount(), 3);
    recall_packet(alert);
    T_EQ(CL_MinimapRecentCount(), 1);
    T_EQ(CL_MinimapPingCount(), 4);
    CL_ClearMinimap();
}
