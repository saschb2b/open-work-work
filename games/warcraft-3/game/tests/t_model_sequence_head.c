#ifdef BZ_TESTS
#include "test.h"
#include "../g_local.h"

/* GetModel reads an MDX only as far as its SEQS chunk (#2167). These serve synthetic models through gi.AccessAsset
 * and pin both what the server derives (every sequence's name and interval) and how many bytes it asked for. */

#define MSH_SEQ_SIZE 132 // bytes; one on-disk MDX sequence record (name[80], interval[2], ...)
#define MSH_MODL_SIZE 372 // bytes; the MODL chunk's payload
#define MSH_GEOS_SIZE 20000 // bytes; a geoset chunk far larger than the first head read
#define MSH_FILE_MAX (4 + 12 + 8 + MSH_MODL_SIZE + 8 + 60 * MSH_SEQ_SIZE + 8 + MSH_GEOS_SIZE) // bytes; largest model here

static __typeof__(gi.AccessAsset) msh_access;
static uint8_t msh_file[MSH_FILE_MAX];
static uint32_t msh_size, msh_reads, msh_heads, msh_served, msh_last_want;
static char msh_path[64];

/* Serves msh_file at msh_path for whole and head reads, counting each and the bytes it gave. */
static bool msh_access_asset(cstring_t path, gameAssetMode_t mode, gameAssetIO_t *io) {
    uint32_t size;
    if (strcmp(path, msh_path) || (mode != GAME_ASSET_READ && mode != GAME_ASSET_READ_HEAD))
        return msh_access(path, mode, io);
    size = mode == GAME_ASSET_READ ? msh_size : MIN(io->size, msh_size);
    mode == GAME_ASSET_READ ? msh_reads++ : (msh_heads++, msh_last_want = io->size);
    io->bytes = gi.MemAlloc(size + 1);
    memcpy(io->bytes, msh_file, size);
    io->size = size, msh_served += size;
    return true;
}

static void msh_chunk(uint32_t tag, uint32_t size) {
    memcpy(msh_file + msh_size, &tag, 4), memcpy(msh_file + msh_size + 4, &size, 4);
    msh_size += 8;
}

/* MDLX, VERS, MODL, then SEQS of seqs records (claimed seqs + extra long) before or after a big GEOS. */
static void msh_build(uint32_t seqs, uint32_t extra, bool geos_first, bool geos) {
    uint32_t const version = 800;
    memset(msh_file, 0, sizeof(msh_file)), msh_size = 0;
    memcpy(msh_file, "MDLX", 4), msh_size = 4;
    msh_chunk(MAKEFOURCC('V','E','R','S'), 4), memcpy(msh_file + msh_size, &version, 4), msh_size += 4;
    msh_chunk(MAKEFOURCC('M','O','D','L'), MSH_MODL_SIZE), msh_size += MSH_MODL_SIZE;
    if (geos && geos_first) msh_chunk(MAKEFOURCC('G','E','O','S'), MSH_GEOS_SIZE), msh_size += MSH_GEOS_SIZE;
    if (seqs) {
        msh_chunk(MAKEFOURCC('S','E','Q','S'), (seqs + extra) * MSH_SEQ_SIZE);
        FOR_LOOP(i, seqs) {
            uint32_t const interval[2] = { 1000 * i, 1000 * i + 667 };
            snprintf((char *)msh_file + msh_size, 80, "Stand %c%c", 'A' + (char)(i / 26), 'a' + (char)(i % 26));
            memcpy(msh_file + msh_size + 80, interval, sizeof(interval));
            msh_size += MSH_SEQ_SIZE;
        }
    }
    if (geos && !geos_first) msh_chunk(MAKEFOURCC('G','E','O','S'), MSH_GEOS_SIZE), msh_size += MSH_GEOS_SIZE;
}

/* Registers the model under a fresh name (GetModel caches per index) and counts what its first use read. */
static int msh_load(cstring_t name) {
    int index;
    snprintf(msh_path, sizeof(msh_path), "Units\\Test\\%s.mdx", name);
    msh_reads = msh_heads = msh_served = msh_last_want = 0;
    msh_access = gi.AccessAsset, gi.AccessAsset = msh_access_asset;
    index = G_RegisterModel(msh_path);
    G_GetAnimation(index, "stand");
    gi.AccessAsset = msh_access;
    return index;
}

/* Every sequence comes back with its own name and interval, as the whole-file read gave them. */
static void msh_expect_sequences(int index, uint32_t seqs) {
    FOR_LOOP(i, seqs) {
        char name[16];
        animation_t const *anim;
        snprintf(name, sizeof(name), "Stand %c%c", 'A' + (char)(i / 26), 'a' + (char)(i % 26));
        anim = G_GetAnimation(index, name);
        T_NOT_NULL(anim);
        if (!anim) return;
        T_STREQ(anim->name, name);
        T_EQ(anim->interval[0], 1000 * i);
        T_EQ(anim->interval[1], 1000 * i + 667);
    }
}

TEST(wc3_model_head, sequences_before_the_geometry_cost_one_head_read) {
    int index;
    msh_build(3, 0, false, true);
    index = msh_load("HeadSmall");
    T_ASSERT(index > 0);
    T_EQ(msh_reads, 0u);
    T_EQ(msh_heads, 1u);
    T_EQ(msh_served, 4096u);
    msh_expect_sequences(index, 3);
}

TEST(wc3_model_head, a_long_sequence_table_reads_a_longer_head) {
    int index;
    msh_build(60, 0, false, true);
    index = msh_load("HeadLong");
    T_ASSERT(index > 0);
    T_EQ(msh_reads, 0u);
    T_EQ(msh_heads, 3u);
    T_EQ(msh_last_want, 16384u); /* the chunk ends at 4+12+380+8+60*132 = 8324 bytes, past 8192 */
    msh_expect_sequences(index, 60);
}

TEST(wc3_model_head, sequences_behind_the_geometry_and_none_read_on_to_them) {
    int index;
    msh_build(2, 0, true, true);
    index = msh_load("HeadBehind");
    T_ASSERT(index > 0);
    T_EQ(msh_heads, 4u); /* 4096, 8192, 16384, then 32768 holds the 20,676-byte file */
    msh_expect_sequences(index, 2);
    msh_build(0, 0, false, true);
    index = msh_load("HeadNone");
    T_ASSERT(index > 0);
    T_EQ(msh_reads, 0u);
    T_EQ(msh_heads, 4u); /* doubling until the 20,404-byte file came whole */
    T_NULL(G_GetAnimation(index, "Stand Aa"));
}

/* The engine's head read (sv_game.c, FS_ReadFileHead) answers an archive member's first bytes, all of a short one,
 * and nothing for a file that is not there. */
TEST(wc3_model_head, the_engine_reads_a_files_head_from_the_archive) {
    cstring_t const path = "TestUI\\Models\\delayed_stand.mdx";
    uint32_t whole_size = 0, size = 0;
    uint8_t *whole = Game_ReadFile(path, &whole_size), *head;
    T_NOT_NULL(whole);
    T_ASSERT(whole_size > 100);
    head = Game_ReadFileHead(path, 100, &size);
    T_NOT_NULL(head);
    T_EQ(size, 100u);
    if (head && whole) T_ASSERT(!memcmp(head, whole, 100));
    if (head) gi.MemFree(head);
    head = Game_ReadFileHead(path, whole_size + 4096, &size);
    T_EQ(size, whole_size);
    if (head && whole) T_ASSERT(!memcmp(head, whole, whole_size));
    if (head) gi.MemFree(head);
    if (whole) gi.MemFree(whole);
    T_NULL(Game_ReadFileHead("TestUI\\Models\\no_such_model.mdx", 4096, &size));
    T_EQ(size, 0u);
}

/* A SEQS chunk that claims more records than the file holds keeps the ones it has, as the whole read did. */
TEST(wc3_model_head, a_sequence_chunk_cut_short_by_the_file_keeps_its_whole_records) {
    int index;
    msh_build(40, 5, false, false);
    index = msh_load("HeadCut");
    T_ASSERT(index > 0);
    T_EQ(msh_last_want, 8192u);
    msh_expect_sequences(index, 40);
    T_NULL(G_GetAnimation(index, "Stand Bo")); /* the 41st, claimed but absent */
}
#endif
