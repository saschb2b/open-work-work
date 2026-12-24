/* Receive a one-piece recording and use real window clicks against the guest's private files. */
#include "test.h"
#include "../client/client.h"
#include "common/replay_chooser.h"
#include "common/game_storage.h"
#include <zlib.h>

void test_client_stubs_init(void);
void test_client_stubs_set_fs_root(cstring_t root);
void Test_WindowChooser(uint32_t id, cstring_t rows, cstring_t fetch);
cstring_t Test_WindowChooserClick(float y);

/* The core test's FS_ListUserFiles supplies one local row, "Named Game". */
bool FS_ReplayDirectory(cstring_t dir, string_t rel, uint32_t size) {
    return snprintf(rel, size, "replays/%s", dir) < (int)size;
}

static void IgnoreRequest(NETSOURCE src, int size, void const *bytes, netadr_t to) {
    (void)src; (void)size; (void)bytes; (void)to;
}

static void ReceiveRecording(void) {
    uint8_t bytes[128], packed[64];
    uLongf size = sizeof(packed);
    uint32_t const crc = (uint32_t)crc32(0, (void const *)"game", 4);
    sizeBuf_t msg;
    PATHSTR dir;
    cstring_t root = Test_TempPath("local-replay");
    T_EQ(compress(packed, &size, (void const *)"game", 4), Z_OK);
    T_EQ(Test_FreshDir(root), 0);
    T_ASSERT(snprintf(dir, sizeof(dir), "%s/replays", root) < (int)sizeof(dir));
    T_EQ(Test_FreshDir(dir), 0);
    test_client_stubs_set_fs_root(root);
    cls.netchan.remote_address = (netadr_t){ .type = NA_IP, .ip = { 192, 168, 1, 10 } };
    SZ_Init(&cls.netchan.message, cls.netchan.message_buf, MAX_MSGLEN);
    SZ_Init(&msg, bytes, sizeof(bytes));
    MSG_WriteByte(&msg, GAME_STORAGE_REPLAY);
    MSG_WriteString(&msg, "LastReplay");
    MSG_WriteLong(&msg, (int)size); MSG_WriteLong(&msg, 4); MSG_WriteLong(&msg, (int)crc);
    NET_SetPacketHook(IgnoreRequest);
    CL_ParseSaveOffer(&msg, true);
    NET_SetPacketHook(NULL);
    SZ_Clear(&msg);
    MSG_WriteLong(&msg, -1);
    MSG_Write(&msg, BZ_SAVEXFER_TAG, BZ_MAPXFER_TAG_SIZE);
    MSG_WriteLong(&msg, (int)size); MSG_WriteLong(&msg, (int)crc);
    MSG_WriteLong(&msg, 0);
    MSG_WriteShort(&msg, (int)size);
    MSG_Write(&msg, packed, (uint32_t)size);
    T_ASSERT(CL_MapTransferPacket(&cls.netchan.remote_address, &msg));
    T_ASSERT(CL_ReceivedReplay());
}

TEST(net, window_guest_replay_keeps_names_and_confirmed_edits_local) {
    PATHSTR path;
    char data[8] = { 0 };
    test_client_stubs_init();
    CL_WindowClear();
    ReceiveRecording();
    FS_ReplayPath("Named Game", true, path, sizeof(path));
    FILE *file = fopen(path, "wb");
    T_NOT_NULL(file);
    if (file) fputs("old", file), fclose(file);
    Test_WindowChooser(78, "1 2 3 Up", UI_REPLAY_LOCAL "reply");
    Test_WindowChooser(79, "", UI_REPLAY_CONFIRM);
    T_STREQ(Test_WindowChooserClick(0.07f), "");
    T_STREQ(Test_WindowChooserClick(0.245f), "");
    T_STREQ(Test_WindowChooserClick(0.12f), "reply delete");
    Test_WindowChooser(79, "", UI_REPLAY_CONFIRM);
    CL_WindowClose(79); /* No clears the pending deletion. A stale Yes has no authority. */
    Test_WindowChooser(79, "", UI_REPLAY_CONFIRM);
    T_STREQ(Test_WindowChooserClick(0.07f), "");
    T_STREQ(Test_WindowChooserClick(0.07f), "reply overwrite");
    T_NOT_NULL(file = fopen(path, "rb"));
    if (file) {
        T_EQ(fread(data, 1, sizeof(data), file), 3u);
        T_STREQ(data, "old");
        fclose(file);
    }
    Test_WindowChooser(79, "", UI_REPLAY_CONFIRM);
    T_STREQ(Test_WindowChooserClick(0.07f), "reply saved");
    T_NOT_NULL(file = fopen(path, "rb"));
    if (file) {
        T_EQ(fread(data, 1, sizeof(data), file), 4u);
        T_STREQ(data, "game");
        fclose(file);
    }
    T_STREQ(Test_WindowChooserClick(0.12f), "reply delete");
    Test_WindowChooser(79, "", UI_REPLAY_CONFIRM);
    T_STREQ(Test_WindowChooserClick(0.07f), "");
    file = fopen(path, "rb");
    T_NULL(file);
    if (file) fclose(file);
    Test_WindowChooser(78, "1 2 3 Up", UI_REPLAY_LOCAL "reply");
    T_ASSERT(CL_WindowTextInput("../Away"));
    T_STREQ(Test_WindowChooserClick(0.07f), "");
    Test_WindowChooser(78, "1 2 3 Up", UI_REPLAY_LOCAL "reply");
    T_ASSERT(CL_WindowTextInput("Private"));
    T_STREQ(Test_WindowChooserClick(0.07f), "reply saved");
    FS_ReplayPath("Private", false, path, sizeof(path));
    T_NOT_NULL(file = fopen(path, "rb"));
    if (file) {
        T_EQ(fread(data, 1, sizeof(data), file), 4u);
        T_STREQ(data, "game");
        fclose(file);
    }
    CL_WindowClear();
    CL_MapTransferReset();
    test_client_stubs_set_fs_root(NULL);
}
