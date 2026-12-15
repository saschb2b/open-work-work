/* Keep the real replay stream locked across a keyframe. The server must get as far as close without disk
 * progress, then publish exactly what a synchronous recorder would have written. */
#include <SDL2/SDL_thread.h>
#include <SDL2/SDL_mutex.h>

#include "test.h"
#include "common/replay.h"

#define RWO_TIMEOUT 5000 // ms; release the file even when a synchronous write deadlocks the test

/* The producer owns both writers until it returns. The test owns the stdio lock and the progress signals. */
typedef struct {
    replayRecording_t rec;
    replayWriter_t other;
    SDL_sem *queued, *done;
} rwoRun_t;

/* Incompressible data forces output before the flush. Reuse the same input buffer for every record. */
static void rwo_records(replayWriter_t *w, uint32_t count) {
    uint8_t bytes[32768];
    uint32_t seed = 7;
    FOR_LOOP(i, count) {
        FOR_LOOP(j, sizeof(bytes)) {
            seed = seed * 1664525u + 1013904223u;
            bytes[j] = (uint8_t)(seed >> 24);
        }
        uint32_t tick[] = { i * 100, i };
        Replay_Write(w, REPLAY_REC_TICK, 0, 0, tick, sizeof(tick));
        Replay_Write(w, REPLAY_REC_KEYFRAME, 0, 0, bytes, sizeof(bytes));
        Replay_Flush(w);
    }
}

/* A stalled disk on one recording must not hold up the other writer's stop or publish either file early. */
static int SDLCALL rwo_produce(void *arg) {
    rwoRun_t *run = arg;
    replayHeader_t hdr = run->rec.header;
    rwo_records(&run->rec.writer, hdr.ticks);
    rwo_records(&run->other, hdr.ticks);
    hdr.flags |= REPLAY_FLAG_COMPLETE;
    bool const other = Replay_Close(&run->other, &hdr);
    SDL_SemPost(run->queued);
    bool const ok = Replay_End(&run->rec, false);
    SDL_SemPost(run->done);
    return ok && other;
}

/* Compare the complete files, including the rewritten header, compressed bytes and final deflate trailer. */
static void rwo_compare(cstring_t path, cstring_t reference) {
    FILE *a = fopen(path, "rb"), *b = fopen(reference, "rb");
    uint8_t got[8192], want[8192];
    T_ASSERT(a && b);
    while (a && b) {
        size_t const n = fread(want, 1, sizeof(want), b), actual = fread(got, 1, sizeof(got), a);
        T_EQ(actual, n);
        if (!n || actual != n) break;
        T_EQ(memcmp(got, want, n), 0);
    }
    if (a) T_ASSERT(feof(a) && !ferror(a));
    if (b) T_ASSERT(feof(b) && !ferror(b));
    if (a) fclose(a);
    if (b) fclose(b);
}

TEST(server_replay_output, blocked_file_allows_keyframes_but_holds_close) {
    rwoRun_t run = { .queued = SDL_CreateSemaphore(0), .done = SDL_CreateSemaphore(0) };
    replayHeader_t hdr = { .map = "Maps/Test", .ticks = 3 };
    cstring_t const other = Test_TempPath("other.owr");
    T_ASSERT(run.queued && run.done);
    T_ASSERT(Replay_Begin(&run.rec, &hdr));
    T_ASSERT(Replay_Create(&run.other, other, &run.rec.header));
    Replay_StartOutput(&run.other);
    T_ASSERT(run.rec.writer.output && run.other.output && run.rec.writer.output != run.other.output);
    FILE *file = run.rec.writer.file;
    remove(run.rec.path);
    flockfile(file);
    SDL_Thread *producer = SDL_CreateThread(rwo_produce, "replay-test", &run);
    T_NOT_NULL(producer);
    int const queued = SDL_SemWaitTimeout(run.queued, RWO_TIMEOUT);
    T_EQ(queued, 0);
    T_EQ(SDL_SemTryWait(run.done), SDL_MUTEX_TIMEDOUT);
    replayHeader_t early;
    if (!queued) T_ASSERT(Replay_ReadHeader(other, &early) && (early.flags & REPLAY_FLAG_COMPLETE));
    T_ASSERT(!Replay_ReadHeader(run.rec.path, &early));
    funlockfile(file);
    int saved = 0;
    SDL_WaitThread(producer, &saved);
    T_EQ(saved, 1);
    T_EQ(SDL_SemTryWait(run.done), 0);
    SDL_DestroySemaphore(run.queued);
    SDL_DestroySemaphore(run.done);
    rwo_compare(run.rec.path, other);
    replay_t rp;
    T_ASSERT(Replay_Load(&rp, run.rec.path));
    T_EQ(ARRAY_COUNT(rp.entries), 6u);
    T_ASSERT(rp.header.flags & REPLAY_FLAG_COMPLETE);
    Replay_Free(&rp);
}

/* Exercise many queue wraps against the same zlib calls with synchronous output. */
TEST(server_replay_output, long_stream_matches_synchronous_writer_byte_for_byte) {
    replayRecording_t rec = { 0 };
    replayWriter_t sync;
    cstring_t const reference = Test_TempPath("reference.owr");
    replayHeader_t hdr = { .map = "Maps/Test", .ticks = 80 };
    T_ASSERT(Replay_Begin(&rec, &hdr));
    T_ASSERT(Replay_Create(&sync, reference, &rec.header));
    T_NULL(sync.output);
    rwo_records(&rec.writer, hdr.ticks);
    rwo_records(&sync, hdr.ticks);
    T_ASSERT(Replay_End(&rec, false));
    T_ASSERT(Replay_Close(&sync, &rec.header));
    rwo_compare(rec.path, reference);
}

#ifdef __linux__
/* A small write fits the stdio buffer and fails only at the keyframe flush. Even restoring writable
 * storage before the final deflate cannot turn the incomplete file into a successful recording. */
TEST(server_replay_output, failed_keyframe_flush_is_remembered_at_close) {
    replayRecording_t rec = { 0 };
    replayHeader_t hdr = { .map = "Maps/Flush" };
    T_ASSERT(Replay_Begin(&rec, &hdr));
    T_NOT_NULL(freopen("/dev/full", "wb", rec.writer.file));
    Replay_Tick(&rec, 100, 1);
    Replay_Write(&rec.writer, REPLAY_REC_KEYFRAME, 0, 0, "test", 4);
    Replay_Flush(&rec.writer);
    Replay_DrainOutput(&rec.writer);
    T_ASSERT(rec.writer.failed);
    T_NOT_NULL(freopen(rec.part, "r+b", rec.writer.file));
    T_ASSERT(!Replay_End(&rec, false));
}

/* The output medium fails with a live recording. Its partial file must never replace a good one. */
TEST(server_replay_output, disk_full_fails_stop_and_preserves_last_replay) {
    replayRecording_t rec = { 0 };
    replayHeader_t hdr = { .map = "Maps/Previous" };
    T_ASSERT(Replay_Begin(&rec, &hdr));
    T_ASSERT(Replay_End(&rec, false));
    hdr = (replayHeader_t){ .map = "Maps/Failed" };
    T_ASSERT(Replay_Begin(&rec, &hdr));
    T_NOT_NULL(freopen("/dev/full", "wb", rec.writer.file));
    rwo_records(&rec.writer, 80);
    T_ASSERT(!Replay_End(&rec, false));
    T_ASSERT(!Replay_ReadHeader(rec.part, &hdr));
    T_ASSERT(Replay_ReadHeader(rec.path, &hdr));
    T_STREQ(hdr.map, "Maps/Previous");
    T_ASSERT(hdr.flags & REPLAY_FLAG_COMPLETE);
    hdr = (replayHeader_t){ .map = "Maps/Next" };
    T_ASSERT(Replay_Begin(&rec, &hdr));
    T_ASSERT(Replay_End(&rec, false));
    T_ASSERT(Replay_ReadHeader(rec.path, &hdr));
    T_STREQ(hdr.map, "Maps/Next");
}
#endif
