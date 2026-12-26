/* Who a client listens to (docs/architecture/network.md). The server of a host, of a single player and of the menu runs
 * in the client's own process, on loopback, while the UDP socket the LAN list opened stays open: all that arrived there
 * was read as that server's word, whoever sent it. */
static netadr_t const cps_stranger = { .type = NA_IP, .ip = { 192, 168, 1, 66 }, .port = 6112 };

/* Bytes the client queues for its server when `from` asks it to send a command back (svc_mirror). */
static uint32_t cps_mirrored(netadr_t const *from) {
    uint8_t bytes[32];
    sizeBuf_t msg = { .data = bytes, .maxsize = sizeof(bytes) };
    MSG_WriteByte(&msg, svc_mirror);
    MSG_WriteString(&msg, "say hi");
    SZ_Clear(&cls.netchan.message);
    CL_ReadPacketMessage(from, &msg, msg.cursize);
    return cls.netchan.message.cursize;
}

TEST(client_session, a_client_on_loopback_hears_its_own_server_alone) {
    struct client_static old_cls = cls;
    netadr_t const own = { .type = NA_LOOPBACK };
    cls.netchan.remote_address = own;
    SZ_Init(&cls.netchan.message, cls.netchan.message_buf, MAX_MSGLEN);
    FOR_LOOP(state, ca_active + 1) {
        cls.state = state;
        T_EQ(cps_mirrored(&cps_stranger), 0u);
        T_ASSERT(cps_mirrored(&own) > 0);
    }
    cls = old_cls;
}

/* "client_connect" starts a client's session over: what it holds of its game goes, and it asks for the signon again. */
TEST(client_session, a_stranger_cannot_restart_a_client_on_loopback) {
    struct client_state *old_cl = MemAlloc(sizeof(cl));
    struct client_static old_cls = cls;
    void (*old_register_map)(cstring_t) = re.RegisterMap;
    netadr_t const own = { .type = NA_LOOPBACK };
    memcpy(old_cl, &cl, sizeof(cl)); memset(&cl, 0, sizeof(cl));
    re.RegisterMap = CL_TestRegisterMap;
    cls.netchan.remote_address = own, cls.state = ca_active;
    SZ_Init(&cls.netchan.message, cls.netchan.message_buf, MAX_MSGLEN);
    strlcpy(cl.configstrings[CS_WORLD], "Maps/Own.w3m", sizeof(PATHSTR));
    CL_TestLanInfo(&cps_stranger, "client_connect " BZ_XSTR(BZ_PROTOCOL_VERSION));
    T_STREQ(cl.configstrings[CS_WORLD], "Maps/Own.w3m");
    T_EQ(cls.netchan.message.cursize, 0u);
    CL_TestLanInfo(&own, "client_connect " BZ_XSTR(BZ_PROTOCOL_VERSION));
    T_STREQ(cl.configstrings[CS_WORLD], "");
    T_ASSERT(cls.netchan.message.cursize > 0);
    re.RegisterMap = old_register_map;
    memcpy(&cl, old_cl, sizeof(cl)); MemFree(old_cl); cls = old_cls;
}

/* A guest gives up a host it has not heard for CL_TIMEOUT_MSEC. Any other machine's packet counted as the host's. */
TEST(client_session, another_machine_does_not_stand_in_for_a_silent_host) {
    struct client_static old_cls = cls;
    uint32_t const old_time = cl_last_packet_time, old_real = cl_realtime;
    netadr_t const host = { .type = NA_IP, .ip = { 192, 168, 1, 10 }, .port = 6112 };
    uint8_t bytes[1];
    sizeBuf_t msg = { .data = bytes, .maxsize = sizeof(bytes) };
    MSG_WriteByte(&msg, svc_nop);
    cls.netchan.remote_address = host, cls.state = ca_active, cls.disable_screen = 0;
    cl_last_packet_time = 1000, cl_realtime = cl_last_packet_time + CL_TIMEOUT_MSEC + 1;
    CL_ReadPacketMessage(&cps_stranger, &msg, msg.cursize);
    T_ASSERT(CL_HostTimedOut());
    CL_ReadPacketMessage(&host, &msg, msg.cursize);
    T_ASSERT(!CL_HostTimedOut());
    cls = old_cls, cl_last_packet_time = old_time, cl_realtime = old_real;
}

/* A host's reply to the LAN list names its version and network protocol (issue #3457), so the list can mark a game of
 * another protocol, which this program cannot join. A host from before the two keys speaks an older one. */
TEST(client_session, a_lan_reply_says_whose_version_is_older) {
    static struct { cstring_t keys, version; menuGameNet_t net; } const hosts[] = {
        { "", "", MENU_GAME_NET_OLDER },
        { "\\version\\0.31.0\\protocol\\" BZ_XSTR(BZ_PROTOCOL_VERSION), "0.31.0", MENU_GAME_NET_SAME },
        { "\\version\\0.30.0\\protocol\\1", "0.30.0", MENU_GAME_NET_OLDER },
        { "\\version\\9.9.9\\protocol\\9999", "9.9.9", MENU_GAME_NET_NEWER },
    };
    struct client_static old_cls = cls;
    uint32_t const old_count = cl_num_lan_servers;
    menuLanGame_t *saved = MemAlloc(sizeof(cl_lan_servers));
    memcpy(saved, cl_lan_servers, sizeof(cl_lan_servers));
    cls.state = ca_disconnected;
    FOR_LOOP(i, sizeof(hosts) / sizeof(hosts[0])) {
        char info[160];
        snprintf(info, sizeof(info), "info\n\\hostname\\Test\\mapname\\Test.w3m\\host\\hosty%s", hosts[i].keys);
        cl_num_lan_servers = 0;
        CL_TestLanInfo(&cps_stranger, info);
        T_EQ(cl_num_lan_servers, 1);
        T_STREQ(cl_lan_servers[0].version, hosts[i].version);
        T_EQ(cl_lan_servers[0].net, hosts[i].net);
    }
    cls = old_cls, cl_num_lan_servers = old_count;
    memcpy(cl_lan_servers, saved, sizeof(cl_lan_servers)); MemFree(saved);
}

/* The server of one's own game runs on in this process, however long the whole process stood still because the computer
 * hung. The client gave it up before the first frame after that: its player stood in the menu while the game ran on. */
TEST(process_client_session, a_stall_does_not_end_ones_own_game) {
    struct client_static old_cls = cls;
    uint32_t const old_time = cl_last_packet_time, old_real = cl_realtime;
    uint8_t packet_data[MAX_MSGLEN];
    sizeBuf_t packet = { .data = packet_data, .maxsize = sizeof(packet_data) };
    netadr_t from;
    memset(&cls, 0, sizeof(cls));
    SZ_Init(&cls.netchan.message, cls.netchan.message_buf, MAX_MSGLEN);
    cls.netchan.remote_address.type = NA_LOOPBACK;
    Cmd_ExecuteString("lobby_start_local Maps/Transport.w3m"); /* the single-player lobby: no UDP port */
    T_ASSERT(SV_IsActive());
    cls.state = ca_active;
    cl_last_packet_time = 1000, cl_realtime = cl_last_packet_time + 60 * 60 * 1000;
    T_ASSERT(!CL_HostTimedOut());
    SV_Shutdown();
    T_ASSERT(!SV_IsActive());
    T_ASSERT(CL_HostTimedOut()); /* one that ended without a word is still given up */
    while (NET_GetLoopPacket(NS_SERVER, &from, &packet)) {}
    while (NET_GetLoopPacket(NS_CLIENT, &from, &packet)) {}
    Cvar_Set("map", "");
    cls = old_cls, cl_last_packet_time = old_time, cl_realtime = old_real;
}
