/* test_server_scenery_frame.c — the animation frame SV_BuildClientFrame sends for static scenery the server ranks
 * off screen (#434). The frame is the model's animation time and the renderer derives the sequence from it, so a
 * frozen frame has to stay inside the sequence the scenery was last shown in: frame 0 lies outside every sequence
 * and drew the bind pose with static geoset alpha (the fishing-village huts' portrait-only quad). */
#include <string.h>

#include "test.h"
#include "common/shared.h"
#include "../../../common/net.h"
#include "server/server.h"

void SV_EmitPacketEntities(clientFrame_t const *from, clientFrame_t const *to, sizeBuf_t *msg);
void snt_setup(uint32_t num_edicts);
void snt_teardown(void);
extern edict_t snt_edicts[64];
extern gameClient_t snt_player;

/* A non-stock Stand interval of the hut's model, in model milliseconds; frame 0 lies outside it. */
#define SSF_STAND_START 3333 // ms; start of the Stand sequence the hut plays
#define SSF_STAND_END 6667   // ms; exclusive end of that sequence (R_FindSequenceAtTime)
#define SSF_TICK 100         // ms; one server tick's animation advance

static vec3_t const ssf_on_screen = { 100.0f, 100.0f, 0.0f };
static vec3_t const ssf_off_screen = { 6000.0f, 6000.0f, 0.0f };

/* The frame the newest snapshot built for client 0 carries for entity `number`, or UINT32_MAX when it is absent. */
static uint32_t ssf_sent_frame(uint32_t number) {
    clientFrame_t const *f = &svs.clients[0].frames[(svs.clients[0].built_frames - 1) & UPDATE_MASK];
    FOR_LOOP(i, f->num_entities) {
        entityState_t const *s = &svs.client_entities[(f->first_entity + i) % svs.num_client_entities];
        if (s->number == number) return s->frame;
    }
    return UINT32_MAX;
}

static void ssf_hut(uint32_t number, vec3_t origin, uint32_t frame) {
    snt_edicts[number] = (edict_t){ .inuse = true, .svflags = SVF_STATIC_SCENERY,
                                    .s = { .number = number, .model = 1, .origin = origin, .frame = frame } };
}

/* A hut shown on screen, then ranked off screen while its Stand clock runs on: every snapshot keeps the frame it was
 * last shown with, inside Stand, and the frozen frame costs no delta. Back on screen it takes its live frame. */
TEST(server_net, offscreen_scenery_keeps_last_shown_frame_inside_its_sequence) {
    struct game_export *saved_ge = ge;
    uint8_t buf[1024];
    sizeBuf_t msg;
    uint32_t bits = 0;

    snt_setup(2);
    ssf_hut(1, ssf_on_screen, SSF_STAND_START + 67);
    SV_BuildClientFrame(&svs.clients[0]);
    T_EQ(ssf_sent_frame(1), SSF_STAND_START + 67u);

    snt_player.ps.vieworigin = ssf_off_screen;
    FOR_LOOP(tick, 5) {
        clientFrame_t const *old = &svs.clients[0].frames[(svs.clients[0].built_frames - 1) & UPDATE_MASK];
        snt_edicts[1].s.frame += SSF_TICK;
        SV_BuildClientFrame(&svs.clients[0]);
        uint32_t const sent = ssf_sent_frame(1);
        T_EQ(sent, SSF_STAND_START + 67u);
        T_ASSERT(sent >= SSF_STAND_START && sent < SSF_STAND_END);
        SZ_Init(&msg, buf, sizeof(buf));
        SV_EmitPacketEntities(old, &svs.clients[0].frames[(svs.clients[0].built_frames - 1) & UPDATE_MASK], &msg);
        msg.readcount = 0;
        T_EQ(MSG_ReadByte(&msg), svc_packetentities);
        T_EQ(MSG_ReadEntityBits(&msg, &bits), 0); /* no delta for the frozen hut */
    }

    snt_player.ps.vieworigin = ssf_on_screen;
    SV_BuildClientFrame(&svs.clients[0]);
    T_EQ(ssf_sent_frame(1), SSF_STAND_START + 67u + 5u * SSF_TICK);

    snt_teardown();
    ge = saved_ge;
}

/* Scenery this client has never been sent, first seen off screen, carries the frame the game authored for it. */
TEST(server_net, offscreen_scenery_new_to_the_client_carries_its_authored_frame) {
    struct game_export *saved_ge = ge;

    snt_setup(2);
    snt_player.ps.vieworigin = ssf_on_screen;
    ssf_hut(1, ssf_off_screen, SSF_STAND_START + 400);
    SV_BuildClientFrame(&svs.clients[0]);
    T_EQ(ssf_sent_frame(1), SSF_STAND_START + 400u);

    snt_edicts[1].s.frame += SSF_TICK;
    SV_BuildClientFrame(&svs.clients[0]);
    T_EQ(ssf_sent_frame(1), SSF_STAND_START + 400u);

    snt_teardown();
    ge = saved_ge;
}

/* An entity slot reused by another model takes that model's own frame: the old one may lie outside its sequences.
 * So does scenery the previous snapshot left out, and scenery whose previous snapshot the shared ring has since
 * overwritten with other clients' frames. */
TEST(server_net, offscreen_scenery_takes_its_authored_frame_without_a_matching_previous_entry) {
    struct game_export *saved_ge = ge;

    snt_setup(3);
    snt_player.ps.vieworigin = ssf_on_screen;
    ssf_hut(1, ssf_off_screen, SSF_STAND_START + 400);
    ssf_hut(2, ssf_off_screen, SSF_STAND_START + 500);
    snt_edicts[2].svflags |= SVF_NOCLIENT;
    SV_BuildClientFrame(&svs.clients[0]);
    T_EQ(ssf_sent_frame(1), SSF_STAND_START + 400u);
    T_EQ(ssf_sent_frame(2), UINT32_MAX);

    snt_edicts[1].s.model = 2; snt_edicts[1].s.frame = 9000;
    snt_edicts[2].svflags &= ~SVF_NOCLIENT; snt_edicts[2].s.frame += SSF_TICK;
    SV_BuildClientFrame(&svs.clients[0]);
    T_EQ(ssf_sent_frame(1), 9000u);
    T_EQ(ssf_sent_frame(2), SSF_STAND_START + 500u + SSF_TICK);

    svs.next_client_entities += svs.num_client_entities; /* other clients' snapshots wrapped the ring */
    snt_edicts[1].s.frame += SSF_TICK; snt_edicts[2].s.frame += SSF_TICK;
    SV_BuildClientFrame(&svs.clients[0]);
    T_EQ(ssf_sent_frame(1), 9000u + SSF_TICK);
    T_EQ(ssf_sent_frame(2), SSF_STAND_START + 500u + 2u * SSF_TICK);

    snt_teardown();
    ge = saved_ge;
}
