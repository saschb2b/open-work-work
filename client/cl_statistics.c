/* Two processes share one decision outside config.cfg, which either process can rewrite on exit.
 * The main thread queues only fixed events. The worker checks consent again before each HTTPS request. */
#include <SDL2/SDL.h>
#include "client/cl_http.h"
#include "client/cl_statistics.h"

#define BZ_STATS_URL "https://" BZ_STATS_HOST "/api/send"
#define BZ_STATS_SITE "1d2ce6ba-b6ea-41ec-9252-61b364d9dc30"
#define BZ_STATS_CAP 8 // events waiting for a slow connection, never saved to disk
#define BZ_STATS_SHUTDOWN_WAIT_MS 500 // milliseconds; bounded wait at exit so a stuck network call never freezes shutdown

static cstring_t const stats_names[] = {
    [STATS_LAUNCHER] = "launcher-open",
    [STATS_PLAY] = "play-start",
    [STATS_EDITOR] = "editor-start",
    [STATS_GAME] = "game-open",
    [STATS_LOCAL] = "local-session",
    [STATS_REMOTE] = "remote-session",
    [STATS_REPLAY] = "replay-start",
};

static struct {
    SDL_sem *ready;
    SDL_SpinLock lock;
    SDL_atomic_t stop, running;
    bool started;
    statsEvent_t queue[BZ_STATS_CAP];
    unsigned head, count;
    PATHSTR path;
} stats;

/* Accept only an exact, complete answer in the user's own directory, never a mounted asset or cvar. */
static statsChoice_t stats_read(cstring_t path) {
    FILE *f = fopen(path, "rb");
    if (!f) return STATS_UNASKED;
    int const ch = fgetc(f);
    bool const valid = fgetc(f) == EOF && !ferror(f);
    fclose(f);
    if (!valid) return STATS_UNASKED;
    return ch == '1' ? STATS_ON : ch == '0' ? STATS_OFF : STATS_UNASKED;
}

static bool stats_path(string_t path) {
    if (!*FS_HomePath() || strlen(FS_HomePath()) + sizeof("/statistics") > MAX_PATHLEN) return false;
    FS_ConfigPath("statistics", path, MAX_PATHLEN);
    return true;
}

statsChoice_t CL_StatisticsChoice(void) {
    PATHSTR path;
    return stats_path(path) ? stats_read(path) : STATS_UNASKED;
}

bool CL_StatisticsSave(bool allow) {
    PATHSTR path;
    FILE *f = stats_path(path) ? fopen(path, "wb") : NULL;
    if (f) {
        bool const wrote = fputc(allow ? '1' : '0', f) != EOF;
        if (!fclose(f) && wrote) return true;
    }
    fprintf(stderr, "Statistics: could not save the choice in the user folder\n");
    return false;
}

static bool stats_allowed(cstring_t url) { return !strcmp(url, BZ_STATS_URL); }

static void stats_send(statsEvent_t event) {
    char body[512], err[256];
    httpRequest_t req = { .allowed = stats_allowed, .json = body, .cancel = &stats.stop,
                          .connect_s = 2, .stall_s = 2, .total_s = 4 };
    int const len = snprintf(body, sizeof(body),
        "{\"type\":\"event\",\"payload\":{\"website\":\"" BZ_STATS_SITE "\",\"hostname\":\"open-work-work\","
        "\"url\":\"/%s\",\"name\":\"%s\",\"data\":{\"version\":\"" BZ_VERSION "\",\"platform\":\"%s\"}}}",
        event <= STATS_EDITOR ? "launcher" : "game", stats_names[event], SDL_GetPlatform());
    if (len < 0 || (size_t)len >= sizeof(body)) {
        fprintf(stderr, "Statistics: dropped an oversized event\n");
        return;
    }
    if (stats_read(stats.path) != STATS_ON) return;
    if (!HTTP_PostJSON(BZ_STATS_URL, &req, err) && !SDL_AtomicGet(&stats.stop))
        fprintf(stderr, "Statistics: %s\n", err);
}

static int SDLCALL stats_worker(void *unused) {
    (void)unused;
    while (!SDL_SemWait(stats.ready)) {
        if (SDL_AtomicGet(&stats.stop)) break;
        SDL_AtomicLock(&stats.lock);
        if (!stats.count) {
            SDL_AtomicUnlock(&stats.lock);
            continue;
        }
        statsEvent_t const event = stats.queue[stats.head];
        stats.head = (stats.head + 1) % BZ_STATS_CAP;
        stats.count--;
        SDL_AtomicUnlock(&stats.lock);
        stats_send(event);
    }
    SDL_AtomicSet(&stats.running, 0);
    return 0;
}

void CL_StatisticsEvent(statsEvent_t event) {
    if (CL_StatisticsChoice() != STATS_ON) return;
    if (!stats.started) {
        if (!stats_path(stats.path)) return;
        SDL_AtomicSet(&stats.stop, 0);
        stats.ready = SDL_CreateSemaphore(0);
        SDL_Thread *thread = NULL;
        if (stats.ready) {
            SDL_AtomicSet(&stats.running, 1);
            thread = SDL_CreateThread(stats_worker, "statistics", NULL);
        }
        if (!thread) {
            fprintf(stderr, "Statistics: cannot start worker (%s)\n", SDL_GetError());
            SDL_AtomicSet(&stats.running, 0);
            if (stats.ready) SDL_DestroySemaphore(stats.ready), stats.ready = NULL;
            return;
        }
        SDL_DetachThread(thread);
        stats.started = true;
    }
    SDL_AtomicLock(&stats.lock);
    if (stats.count == BZ_STATS_CAP) {
        SDL_AtomicUnlock(&stats.lock);
        fprintf(stderr, "Statistics: queue full, dropped event\n");
        return;
    }
    stats.queue[(stats.head + stats.count++) % BZ_STATS_CAP] = event;
    SDL_AtomicUnlock(&stats.lock);
    SDL_SemPost(stats.ready);
}

/* Stop the detached worker with a bounded wait: previously SDL_WaitThread blocked shutdown for the entire duration of
 * a stalled HTTP request. A worker still blocked in the OS keeps its state until process exit. */
void CL_StatisticsShutdown(void) {
    if (!stats.started) return;
    SDL_AtomicSet(&stats.stop, 1);
    SDL_SemPost(stats.ready);
    /* Bound by wall-clock ticks, not fixed delay counts: SDL_Delay(5) can overshoot 2-3x on loaded macOS runners. */
    uint32_t const start = SDL_GetTicks();
    while (SDL_AtomicGet(&stats.running) && (uint32_t)(SDL_GetTicks() - start) < BZ_STATS_SHUTDOWN_WAIT_MS)
        SDL_Delay(5);
    if (SDL_AtomicGet(&stats.running)) return;
    SDL_DestroySemaphore(stats.ready);
    memset(&stats, 0, sizeof(stats));
}
