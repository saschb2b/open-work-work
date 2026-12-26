/* cl_disconnect_test.inc - what a client gives back when its game ends; included by cl_main.c.
 *
 * The loading picture holds the screen (cls.disable_screen) until the game's first snapshot. A load that fails, or whose
 * host leaves, never gets one: the menu was up again and took every key, unseen behind the picture for two minutes. */
TEST(client_session, a_load_that_fails_gives_the_screen_back) {
    struct client_state *old_cl = MemAlloc(sizeof(cl));
    struct client_static old_cls = cls;
    void (*old_register_map)(cstring_t) = re.RegisterMap;
    uint8_t bytes[MAX_MSGLEN];
    sizeBuf_t packet = { .data = bytes, .maxsize = sizeof(bytes) };
    netadr_t from;
    memcpy(old_cl, &cl, sizeof(cl)); memset(&cl, 0, sizeof(cl));
    re.RegisterMap = CL_TestRegisterMap;
    SZ_Init(&cls.netchan.message, cls.netchan.message_buf, MAX_MSGLEN);
    cls.netchan.remote_address = (netadr_t){ .type = NA_LOOPBACK }, cls.state = ca_connected;
    cls.disable_screen = 1; /* as SCR_BeginLoadingPlaque leaves it */
    CL_DisconnectInternal("CM_LoadMap: failed to read map", true, false);
    T_EQ(cls.state, ca_disconnected);
    T_EQ(cls.disable_screen, 0u);
    while (NET_GetLoopPacket(NS_SERVER, &from, &packet)) {}
    re.RegisterMap = old_register_map;
    memcpy(&cl, old_cl, sizeof(cl)); MemFree(old_cl); cls = old_cls;
}
