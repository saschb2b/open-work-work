/*
 * cl_send.c - what this client tells the server, and what of it goes out again when a packet is lost
 * (docs/architecture/network.md, "Two streams").
 *
 * A command is given once: an order, a selection, a lobby pick, a chat line. It went out once as well, so a LAN guest's
 * order was gone with its packet and nothing told the player (#3308). Every command now takes the netchan's reliable
 * stream, as Quake 2's do, and goes out until the server has it, in the order it was given.
 *
 * A pointer report or a step of a moving camera is out of date with the next one. Those go out once, behind the
 * commands and without waiting for the server's answer to them. Where the camera came to rest is told once more with
 * the commands: with that packet lost, a click on the minimap ended a quarter of a second later where it began, as the
 * prediction lapsed (BZ_INPUT_MAX_MSEC).
 *
 * Loopback and Internet games lose nothing. There everything stays in one message, in the order it was written.
 */
#include "cl_input_local.h"
#include "cl_replay.h"

#define CL_INPUTS_MAX 4096 // bytes of inputs in one client frame; one takes at most 18, and a 1000 Hz mouse dragged over
                           // the minimap for a frame of 100 ms sends 100

static uint8_t inputs_buf[CL_INPUTS_MAX];
static sizeBuf_t inputs = { .data = inputs_buf, .maxsize = sizeof(inputs_buf) };

/* The camera's place and view as last told, by inputAction. `due` counts the frames until it is told for certain: 2
 * with each one that goes out, so the frame that brings no further one tells it. */
static struct { inputCmd_t cmd; uint32_t due; } camera[BZ_INPUT_VIEW + 1];

static void CL_WriteInput(sizeBuf_t *msg, inputCmd_t const *cmd) {
    MSG_WriteByte(msg, clc_input);
    MSG_WriteInput(msg, cmd);
}

/* Commands share a typed controller contract; each game decides how its player can move. A preference is said once, and
 * in front of "begin", so it goes with the commands. */
void CL_SendInput(inputCmd_t const *cmd) {
    if (!Netchan_IsSequenced(&cls.netchan) || cmd->action == BZ_INPUT_CAMERA_PREFERENCE) {
        CL_WriteInput(&cls.netchan.message, cmd);
        return;
    }
    CL_WriteInput(&inputs, cmd);
    if (cmd->action <= BZ_INPUT_VIEW) camera[cmd->action].cmd = *cmd, camera[cmd->action].due = 2;
}

/* What was written since the last frame goes to the server. */
void CL_SendCmd(void) {
    struct netchan *chan = &cls.netchan;
    bool const replay = CL_ReplayActive();
    if (replay || cls.state == ca_disconnected || cls.state == ca_connecting) {
        SZ_Clear(&inputs); /* of the session that ended */
        memset(camera, 0, sizeof(camera));
        /* Watching is read-only: what the client would tell a server goes nowhere. */
        if (replay) SZ_Clear(&chan->message), SZ_Clear(Netchan_Reliable(chan));
        return;
    }
    FOR_LOOP(i, sizeof(camera) / sizeof(*camera))
        if (camera[i].due && !--camera[i].due) CL_WriteInput(&chan->message, &camera[i].cmd);
    Netchan_MessageToReliable(chan);
    SZ_Write(&chan->message, inputs.data, inputs.cursize);
    SZ_Clear(&inputs);
    Netchan_Transmit(NS_CLIENT, chan);
}

#ifdef BZ_TESTS
#include "shared/test.h"

static struct client_static cst_kept;
static struct netchan cst_server; /* the host's side of the link */
static uint8_t cst_data[1024];
static sizeBuf_t cst_packet = { .data = cst_data, .maxsize = sizeof(cst_data) }; /* the last one the client sent */

static void cst_hook(NETSOURCE netsrc, int length, void const *data, netadr_t to) {
    (void)netsrc, (void)to;
    SZ_Clear(&cst_packet);
    SZ_Write(&cst_packet, data, (uint32_t)length);
}

/* A client in a game over this transport, which has sent nothing yet. */
static void cst_begin(netadrtype_t type) {
    cst_kept = cls;
    cls.state = ca_disconnected;
    CL_SendCmd();
    memset(&cls.netchan, 0, sizeof(cls.netchan)), memset(&cst_server, 0, sizeof(cst_server));
    cls.netchan.remote_address.type = cst_server.remote_address.type = type;
    SZ_Init(&cls.netchan.message, cls.netchan.message_buf, sizeof(cls.netchan.message_buf));
    SZ_Init(&cst_server.message, cst_server.message_buf, sizeof(cst_server.message_buf));
    cls.state = ca_active;
    NET_SetPacketHook(cst_hook);
}

static void cst_end(void) {
    NET_SetPacketHook(NULL);
    cls.state = ca_disconnected;
    CL_SendCmd();
    cls = cst_kept;
}

static void cst_command(cstring_t text) {
    MSG_WriteByte(&cls.netchan.message, clc_stringcmd);
    MSG_WriteString(&cls.netchan.message, text);
}
static void cst_focus(float x) { CL_SendInput(&(inputCmd_t){ .action = BZ_INPUT_FOCUS, .focus = { x, 0 } }); }
static void cst_move(uint32_t msec) { CL_SendInput(&(inputCmd_t){ .action = BZ_INPUT_MOVE, .move = { 1, msec } }); }

/* One client frame: what the host reads of its packet, each command by its text and each input by its first number. */
static cstring_t cst_frame(bool lost) {
    static char text[256];
    text[0] = '\0';
    SZ_Clear(&cst_packet), cst_packet.readcount = 0;
    CL_SendCmd();
    if (lost || !cst_packet.cursize) return text;
    if (Netchan_IsSequenced(&cst_server) && !Netchan_Process(&cst_server, &cst_packet)) return "refused";
    while (cst_packet.readcount < cst_packet.cursize) {
        size_t const used = strlen(text);
        inputCmd_t cmd;
        if (MSG_ReadByte(&cst_packet) == clc_stringcmd)
            snprintf(text + used, sizeof(text) - used, "%s;", MSG_ReadString2(&cst_packet));
        else if (!MSG_ReadInput(&cst_packet, &cmd)) return "malformed";
        else if (cmd.action == BZ_INPUT_MOVE) snprintf(text + used, sizeof(text) - used, "move %u;", cmd.move.msec);
        else snprintf(text + used, sizeof(text) - used, "at %.0f;", cmd.focus.x);
    }
    return text;
}

/* The host answers with all it has heard, as it does at once for a packet with commands. */
static void cst_answer(void) {
    uint8_t data[64];
    sizeBuf_t msg = { .data = data, .maxsize = sizeof(data) };
    MSG_WriteByte(&cst_server.message, svc_nop);
    msg.cursize = Netchan_BuildPacket(&cst_server, data, sizeof(data));
    T_ASSERT(Netchan_Process(&cls.netchan, &msg));
}

/* An order went out once and was gone with its packet (#3308). It goes out until the host has it, with those given
 * meanwhile behind it. A step of the camera in the same packets is not worth repeating: the next one says more. */
TEST(client_send, a_command_is_sent_until_the_server_has_it) {
    cst_begin(NA_IP);
    cst_move(16), cst_command("smartpoint 1 1"), cst_move(17);
    T_STREQ(cst_frame(true), "");
    cst_command("smartpoint 2 2"), cst_command("say hi");
    cst_move(18);
    T_STREQ(cst_frame(false), "move 18;"); /* the first may still be on its way, and the second must not overtake it */
    cst_answer();
    T_STREQ(cst_frame(false), "smartpoint 1 1;");
    cst_answer();
    T_STREQ(cst_frame(false), "smartpoint 2 2;say hi;");
    cst_answer();
    T_STREQ(cst_frame(false), "");
    T_EQ(cls.netchan.inflight_length, 0); T_EQ(cls.netchan.reliable.cursize, 0);
    cst_end();
}

/* The commands of a frame stand in front of its inputs, and with nothing lost all of it is one packet. */
TEST(client_send, a_frame_is_one_packet) {
    cst_begin(NA_IP);
    cst_move(16), cst_command("select 7");
    T_STREQ(cst_frame(false), "select 7;move 16;");
    T_EQ(cls.netchan.outgoing_sequence, 1);
    cst_end();
}

/* A click on the minimap says once where the camera goes. With that packet lost the view stood there for the 250 ms of its
 * prediction and sprang back. Scrolling says it in every frame, and only the last place is worth telling again. */
TEST(client_send, the_camera_ends_where_the_player_left_it) {
    cst_begin(NA_IP);
    cst_focus(10);
    T_STREQ(cst_frame(true), "");
    T_STREQ(cst_frame(false), "at 10;");
    cst_answer();
    T_STREQ(cst_frame(false), "");
    for (int x = 20; x < 23; x++) {
        char want[16];
        snprintf(want, sizeof(want), "at %d;", x);
        cst_focus((float)x);
        T_STREQ(cst_frame(false), want);
    }
    T_STREQ(cst_frame(true), ""); /* 22 again, and lost */
    cst_move(16);
    T_STREQ(cst_frame(false), "move 16;");
    cst_answer();
    T_STREQ(cst_frame(false), "at 22;");
    cst_answer();
    T_STREQ(cst_frame(false), "");
    cst_focus(30);
    cls.state = ca_disconnected; /* the next session's camera is another one */
    CL_SendCmd();
    cls.state = ca_active;
    T_STREQ(cst_frame(false), ""); T_STREQ(cst_frame(false), "");
    cst_end();
}

/* A transport that loses nothing: one message, in the order it was written, and nothing twice. */
TEST(client_send, loopback_keeps_the_order_and_repeats_nothing) {
    cst_begin(NA_LOOPBACK);
    cst_focus(10), cst_command("select 7"), cst_move(16);
    T_STREQ(cst_frame(false), "at 10;select 7;move 16;");
    T_STREQ(cst_frame(false), "");
    T_STREQ(cst_frame(false), "");
    cst_end();
}

/* Watching a replay is read-only. */
TEST(client_send, a_replay_sends_nothing) {
    bool const active = cl_replay.active;
    cst_begin(NA_IP);
    cl_replay.active = true;
    cst_focus(10), cst_command("smartpoint 1 1"), MSG_WriteByte(Netchan_Reliable(&cls.netchan), clc_stringcmd);
    T_STREQ(cst_frame(false), "");
    T_EQ(cls.netchan.outgoing_sequence, 0);
    cl_replay.active = active;
    T_STREQ(cst_frame(false), "");
    cst_end();
}
#endif
