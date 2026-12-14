#ifdef BZ_TESTS
#include "test.h"
#include "../g_local.h"

static __typeof__(gi.AccessAsset) sreg_access;
static unsigned sreg_reads;

/* Count actual payload requests even when the fixture only supplies the catalog entry. */
static bool sreg_count_reads(cstring_t path, gameAssetMode_t mode, gameAssetIO_t *io) {
    if (mode == GAME_ASSET_READ) sreg_reads++;
    return sreg_access(path, mode, io);
}

TEST(wc3_sound_registration, precache_publishes_policy_without_reading_audio) {
    sreg_reads = 0;
    sreg_access = gi.AccessAsset;
    gi.AccessAsset = sreg_count_reads;
    int index = G_SoundLabelIndex("TestJobDone");
    int again = G_SoundLabelIndex("TestJobDone");
    unsigned reads = sreg_reads;
    G_SoundFileDuration("TestUI\\Sounds\\JobDone.wav");
    gi.AccessAsset = sreg_access;

    T_ASSERT(index > 0);
    T_EQ(again, index);
    T_NOT_NULL(G_SoundIndexPolicy(index));
    T_EQ(reads, 0);
    T_EQ(sreg_reads - reads, 1);
}
#endif
