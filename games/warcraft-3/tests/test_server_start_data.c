/* test_server_start_data.c — the configstrings and baselines of a game, which a client on another machine fetches as one
 * packed block before it loads the map (#3029, docs/architecture/start-data.md). They came in pages, each asked for on
 * its own: 197 of them and 4 s on Lost Temple, from one program to another on the same machine. */
#include <math.h>
#include <setjmp.h>
#include <stdlib.h>

#include "test_xfer_link.h"

void test_client_stubs_init(void);
void SV_New_f(client_t *cl, int argc, cstring_t *argv); /* server/sv_user.c, the "new" and "begin" commands */
void SV_Begin_f(client_t *cl, int argc, cstring_t *argv);

#define SSD_EDICTS 400 // edicts of the test world: the players, SSD_UNIT, SSD_HIDDEN and trees
#define SSD_UNIT 5      // a unit, whose baseline tells nothing of it
#define SSD_HIDDEN 6    // an edict no client is told of
#define SSD_STRINGS 400 // models with paths of 90 to 239 letters: more than one LAN window of packed bytes
#define SSD_NEWER (CS_MODELS + 7) // the model that another one replaces while the block is on its way

static edict_t ssd_edicts[SSD_EDICTS];
static struct game_export ssd_ge;
static uint32_t ssd_pages; // messages to the host's own client that end with the request for the first page

static cstring_t ssd_theme(cstring_t s) { return s; }
static void ssd_ent(edict_t *ent) { (void)ent; }
static edict_t *ssd_client_ent(uint32_t player) { return &ssd_edicts[player]; }

/* A running game and a guest that has just connected to it. */
static void ssd_begin(void) {
    test_client_stubs_init();
    test_link_begin();
    memset(ssd_edicts, 0, sizeof(ssd_edicts));
    ssd_ge = (struct game_export){ .max_clients = 2, .max_edicts = SSD_EDICTS, .num_edicts = SSD_EDICTS,
                                   .edict_size = sizeof(edict_t), .edicts = ssd_edicts, .GetThemeValue = ssd_theme,
                                   .ClientEntity = ssd_client_ent, .ClientBegin = ssd_ent, .ClientDisconnect = ssd_ent };
    ge = &ssd_ge;
    FOR_LOOP(i, SSD_EDICTS) {
        ssd_edicts[i] = (edict_t){ .inuse = true, .svflags = SVF_STATIC_SCENERY,
                                   .s = { .number = i, .class_id = MAKEFOURCC('L','T','l','t'), .model = 1 + i % SSD_STRINGS,
                                          .origin = { i * 16.0f, test_link_byte(i) * 8.0f, 0 }, .scale = 1 } };
    }
    ssd_edicts[SSD_UNIT].svflags = SVF_MONSTER, ssd_edicts[SSD_HIDDEN].svflags |= SVF_NOCLIENT;
    SV_CreateBaseline();
    strlcpy(sv.configstrings[CS_WORLD], "Maps/Start.w3m", sizeof(PATHSTR));
    snprintf(sv.configstrings[CS_GENERAL], sizeof(PATHSTR), "Uther%cJaina", ENT_NAME_SEPARATOR);
    FOR_LOOP(i, sizeof(PATHSTR)) sv.configstrings[CS_STATUSBAR][i] = (char)(test_link_byte(i) | 1);
    FOR_LOOP(i, SSD_STRINGS)
        FOR_LOOP(n, 90 + test_link_byte(i) % 150)
            sv.configstrings[CS_MODELS + 1 + i][n] = (char)('a' + test_link_byte(i * sizeof(PATHSTR) + n) % 26);
    memset(sv.syncstrings, 1, sizeof(sv.syncstrings)); /* as strings set while the map loads */
    svs.clients[TEST_LINK_GUEST].state = cs_connected, cls.state = ca_connected;
}

static void ssd_end(void) {
    SAFE_DELETE(sv.baselines, MemFree);
    test_link_end();
    ge = NULL;
}

/* What the guest says once it is connected, and again when its connection starts anew. */
static void ssd_new(void) {
    MSG_WriteByte(&cls.netchan.message, clc_stringcmd);
    MSG_WriteString(&cls.netchan.message, "new");
    Netchan_MessageToReliable(&cls.netchan);
    Netchan_Transmit(NS_CLIENT, &cls.netchan);
}

/* The guest holds what the host does and may load the map. The client keeps a string of names as its records. */
static void ssd_check(void) {
    uint32_t strings = 0, bases = 0;
    FOR_LOOP(i, MAX_CONFIGSTRINGS) {
        PATHSTR want;
        memcpy(want, sv.configstrings[i], sizeof(want));
        if (i == CS_GENERAL) entity_name_pool_decode(want);
        strings += !!memcmp(cl.configstrings[i], want, sizeof(want));
    }
    FOR_LOOP(i, SSD_EDICTS) {
        entityState_t const want = i == SSD_HIDDEN ? (entityState_t){ 0 } : sv.baselines[i], *got = &cl.ents[i].baseline;
        bases += got->model != want.model || got->class_id != want.class_id || fabsf(got->origin.x - want.origin.x) > 0.01f ||
                 fabsf(got->origin.y - want.origin.y) > 0.01f;
    }
    T_EQ(strings, 0u);
    T_EQ(bases, 0u);
    T_ASSERT(cl.precache_ready);
}

TEST(server_start_data, another_machine_gets_all_of_it_in_one_block) {
    ssd_begin();
    ssd_new();
    test_link_run(UINT32_MAX);
    ssd_check();
    T_EQ(test_link.asked, 3u); /* "new" and one "getstart" for each window; a page held 1400 bytes of the 80 KB */
    T_EQ(cl.ents[SSD_UNIT].baseline.model, 0u);
    test_link_wait();
    T_EQ(test_link.count, 0u);
    ssd_end();
}

/* Every datagram of the exchange lost, doubled or overtaken in turn: the guest has all of it in the end. */
TEST(server_start_data, any_datagram_may_go_astray) {
    ssd_begin();
    ssd_new();
    test_link_run(UINT32_MAX);
    uint32_t const datagrams = test_link.sent;
    T_ASSERT(datagrams > BZ_MAPXFER_BURST);
    ssd_end();
    for (linkFault_t fault = LINK_LOST; fault < LINK_DAMAGED; fault++) {
        FOR_LOOP(i, datagrams) {
            ssd_begin();
            test_link.fault = fault, test_link.number = 1 + i;
            ssd_new();
            test_link_run(UINT32_MAX);
            FOR_LOOP(n, 4) test_link_wait();
            ssd_check();
            ssd_end();
        }
    }
}

/* The frame that reads the offer takes half a second when it loads the art of the loading screen first. That time is no
 * silence of the host, so the guest does not ask for the first window twice. */
TEST(server_start_data, a_long_frame_is_no_silence) {
    ssd_begin();
    ssd_new();
    test_link_run(2);
    test_client_realtime += 500, CL_MapTransferFrame();
    test_link_run(UINT32_MAX);
    ssd_check();
    T_EQ(test_link.asked, 3u);
    ssd_end();
}

/* A wrong byte in a piece: nothing of the block is read, and the guest asks for it from its start. */
TEST(server_start_data, a_damaged_block_is_not_read) {
    ssd_begin();
    test_link.fault = LINK_DAMAGED, test_link.number = 20; /* a piece of the first window */
    ssd_new();
    test_link_run(BZ_MAPXFER_BURST);
    T_ASSERT(!cl.precache_ready);
    T_STREQ(cl.configstrings[CS_MODELS + 1], "");
    test_link_run(UINT32_MAX);
    FOR_LOOP(i, 4) test_link_wait();
    ssd_check();
    ssd_end();
}

/* A string changes while the block that holds the old one is on its way: the guest keeps the newer one. The change goes
 * out once, on the reliable stream, so the block's copy would have stayed for the whole game. */
TEST(server_start_data, a_string_that_changes_on_the_way_wins) {
    ssd_begin();
    ssd_new();
    test_link_run(2);
    Netchan_Transmit(NS_CLIENT, &cls.netchan); /* the offer has arrived, so the host's next reliable message may go */
    test_link_run(2);
    SV_SetConfigString(SSD_NEWER, "Newer.mdx", sizeof("Newer.mdx"));
    SV_QueuePendingConfigStrings();
    Netchan_Transmit(NS_SERVER, &svs.clients[TEST_LINK_GUEST].netchan);
    test_link_run(BZ_MAPXFER_BURST + 1); /* the first window, and the string behind it */
    T_STREQ(cl.configstrings[SSD_NEWER], "Newer.mdx");
    T_ASSERT(!cl.precache_ready);
    test_link_run(UINT32_MAX);
    ssd_check();
    T_STREQ(cl.configstrings[SSD_NEWER], "Newer.mdx");
    ssd_end();
}

/* The guest says "new" again halfway: it gets another block, and what is left of the first one is no part of it. */
TEST(server_start_data, a_second_offer_replaces_the_first) {
    ssd_begin();
    ssd_new();
    test_link_run(10);
    SV_SetConfigString(SSD_NEWER, "Newer.mdx", sizeof("Newer.mdx"));
    ssd_new();
    test_link_run(UINT32_MAX);
    FOR_LOOP(i, 2) test_link_wait();
    ssd_check();
    ssd_end();
}

/* What the host answers a "getstart" from this address: whether a piece came, and whether it holds anything. */
static void ssd_ask(netadr_t const *from, bool answered, bool filled) {
    uint32_t size;
    test_link.count = 0;
    SV_StartDataRequest(from, 0);
    test_link_next(&size);
    T_EQ(size > 0, answered);
    T_EQ(size > 4 + BZ_MAPXFER_HEADER, filled);
    test_link.count = 0;
}

/* The block is one client's, from its "new" until it begins or leaves: the next one at its index has none. */
TEST(server_start_data, a_block_is_one_clients) {
    netadr_t const other = { .type = NA_IP, .ip = { 192, 168, 1, 12 }, .port = htons(6114) };
    client_t *guest = &svs.clients[TEST_LINK_GUEST];
    FOR_LOOP(leaves, 2) {
        ssd_begin();
        ssd_new();
        test_link_run(10);
        ssd_ask(&test_link.guest_adr, true, true);
        ssd_ask(&other, false, false);
        if (leaves) {
            SV_DropClient(guest);
            guest->state = cs_connected, guest->netchan.remote_address = other;
        } else {
            SV_Begin_f(guest, 1, (cstring_t[]){ "begin" });
        }
        ssd_ask(leaves ? &other : &test_link.guest_adr, true, false);
        ssd_end();
    }
}

static void ssd_own_hook(NETSOURCE src, int length, void const *data, netadr_t to) {
    static char const page[] = "configstrings";
    T_ASSERT(src == NS_SERVER && to.type == NA_LOOPBACK);
    if (length > (int)sizeof(page) && !memcmp((char const *)data + length - sizeof(page), page, sizeof(page))) ssd_pages++;
}

/* The client on the host's own machine still asks for pages: loopback carries all of them in a few messages. */
TEST(server_start_data, the_hosts_own_client_asks_for_pages) {
    uint8_t loading[16] = { 1 };
    ssd_begin();
    SZ_Init(&sv.loading, loading, sizeof(loading)), sv.loading.cursize = sizeof(loading);
    svs.clients[0].state = cs_connected, ssd_pages = 0;
    NET_SetPacketHook(ssd_own_hook);
    SV_New_f(&svs.clients[0], 1, (cstring_t[]){ "new" });
    T_EQ(ssd_pages, 1u);
    ssd_end();
}

/* A host offers this and sends it: whether the client drops the connection (Com_Error, which unwinds to its frame). */
static bool ssd_refuses(xferPack_t const *pack) {
    uint8_t bytes[16];
    sizeBuf_t msg;
    jmp_buf frame;
    bool volatile refused = true;
    SZ_Init(&msg, bytes, sizeof(bytes));
    SV_XferOffer(&msg, pack);
    com_abortframe = &frame;
    if (!setjmp(frame)) {
        CL_ParseStartData(&msg, true);
        test_link.count = 0; /* the host of this test has no such block: its answer is made here */
        SV_XferAnswer(&test_link.guest_adr, BZ_STARTXFER_TAG, pack, 0);
        test_link_run(UINT32_MAX);
        refused = false;
    }
    com_abortframe = NULL;
    return refused;
}

/* A few packed bytes can make gigabytes: the client takes no more than any game has, nor more than was announced. */
TEST(server_start_data, a_block_no_game_has_is_refused) {
    static uint8_t const nothing[64] = { 0 }; /* svc_bad ends the message */
    uint8_t bytes[16];
    sizeBuf_t msg;
    xferPack_t pack;
    ssd_begin();
    T_ASSERT(SV_XferPack(&pack, nothing, sizeof(nothing)));
    T_ASSERT(!ssd_refuses(&pack));
    T_ASSERT(cl.precache_ready);
    pack.raw--;
    T_ASSERT(ssd_refuses(&pack));
    pack.raw = BZ_STARTXFER_MAX + 1;
    T_ASSERT(ssd_refuses(&pack));
    pack.raw = 0;
    T_ASSERT(ssd_refuses(&pack));
    /* a replay holds the offer too, and there is no host to fetch it from */
    CL_MapTransferReset();
    SZ_Init(&msg, bytes, sizeof(bytes));
    SV_XferOffer(&msg, &pack);
    CL_ParseStartData(&msg, false);
    T_EQ(msg.readcount, msg.cursize);
    T_EQ(test_link.count, 0u);
    free(pack.bytes);
    ssd_end();
}
