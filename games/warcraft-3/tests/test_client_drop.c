/*
 * test_client_drop.c - a server message the client refuses drops the connection (Com_Error(ERR_DROP), which unwinds to
 * Main_Frame: docs/architecture/runtime.md#errors). It used to report and return, and CL_ParseServerMessage read the
 * rest of the refused message as further commands. Part of test-core; test_client_stubs.c's Com_Error unwinds to the
 * frame Test_ParseServerMessage arms.
 */
#include "../../client/client.h"
#include "shared/test.h"

void test_client_stubs_init(void);

/* CL_ParseServerMessage under an abort frame, as Main_Frame runs it: Com_Error's code + 1 when the client refused the
 * message (an ERR_DROP disconnects), 0 when it was read to the end. Also used by tests/test_net.c. */
int Test_ParseServerMessage(sizeBuf_t *msg) {
    jmp_buf frame;
    int volatile caught;
    com_abortframe = &frame;
    if (!(caught = setjmp(frame)))
        CL_ParseServerMessage(msg);
    com_abortframe = NULL;
    return caught;
}

/* A configstring index out of range, then a layout command that must never be read: the drop ends the message. */
TEST(client_drop, bad_configstring_index_ends_the_message) {
    uint8_t data[16];
    sizeBuf_t msg = { .data = data, .maxsize = sizeof(data) };
    test_client_stubs_init();
    MSG_WriteByte(&msg, svc_configstring);
    MSG_WriteShort(&msg, -1);
    MSG_WriteByte(&msg, svc_layout);
    T_EQ(Test_ParseServerMessage(&msg), ERR_DROP + 1);
    T_STREQ(com_errormsg, "configstring -1 > MAX_CONFIGSTRINGS");
    T_EQ(msg.readcount, 3);
}

/* svc_disconnect (sent when a host kicks a lobby guest via SV_DropClient) disconnects cleanly and discards trailing bytes. */
TEST(client_drop, svc_disconnect_disconnects_client_and_stops_parsing) {
    uint8_t data[32];
    sizeBuf_t msg = { .data = data, .maxsize = sizeof(data) };

    test_client_stubs_init();
    cls.state = ca_connected;
    MSG_WriteByte(&msg, svc_nop);
    MSG_WriteByte(&msg, svc_disconnect);
    MSG_WriteByte(&msg, svc_configstring);
    MSG_WriteShort(&msg, -1); /* trailing bad command after disconnect must never be parsed */
    T_EQ(Test_ParseServerMessage(&msg), 0);
    T_EQ(cls.state, ca_disconnected);
    T_EQ(msg.readcount, msg.cursize);
}
