/*
 * tickprof.c - the CPU-time sampler `tools/oww.py tick MAP --profile` preloads into the game (tools/oww_tickprof.py,
 * docs/diagnostic-tools.md#function-level-profile-of-the-server-tick). The reference machine has
 * kernel.perf_event_paranoid 4 and no Valgrind, so perf cannot sample there; a process can still sample itself.
 *
 * setitimer(ITIMER_PROF) raises SIGPROF every OWW_PROF_US microseconds of the process's CPU time, in the thread that
 * was running; the handler keeps that thread's stack (glibc's backtrace) in a buffer allocated before the timer
 * starts. At exit the samples go to OWW_PROF_OUT and the mappings (/proc/self/maps) to OWW_PROF_OUT.maps, which the
 * Python side resolves with addr2line. CPU time, not wall time: a loaded machine slows the game but does not move the
 * shares. Linux with glibc only (backtrace, LD_PRELOAD, /proc).
 *
 * OWW_PROF_OUT has a header (TP_MAGIC, then uint32 interval_us, samples, dropped) and one record per sample:
 * uint32 tid, uint32 depth, depth uint64 addresses, the interrupted instruction first and return addresses after it.
 */
#define _GNU_SOURCE
#include <execinfo.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/syscall.h>
#include <sys/time.h>
#include <unistd.h>

#define TP_DEPTH 64          // frames kept per sample; the deepest server tick stacks (pathing under G_RunEntities) are ~30
#define TP_SKIP 2            // frames of the handler itself and the kernel's signal trampoline before the interrupted one
#define TP_MAX 500000        // samples kept, 260 MB at most and only touched as filled: 1,000 s of CPU at the 2 ms default
#define TP_US 2000           // default interval in microseconds of process CPU time: 500 samples a CPU second
#define TP_MAGIC "OWWPROF1"  // the file's first 8 bytes, which oww_tickprof.py checks

/* One sample: the thread SIGPROF interrupted and its stack, leaf first. Written by the handler, read at exit. */
typedef struct {
    uint32_t tid, depth;
    uint64_t pc[TP_DEPTH];
} tpSample_t;

static tpSample_t *tp_buf;        /* TP_MAX samples, mmap'ed at load so the handler never allocates */
static uint32_t tp_next, tp_lost; /* samples taken (atomic: SIGPROF lands in any thread), samples past TP_MAX */
static uint32_t tp_us;            /* the interval the timer runs at */

/* SIGPROF: the interrupted thread's stack into the next free slot. Only async-signal-safe work: an atomic add,
 * backtrace (primed at load, so libgcc's unwinder is loaded and it does not allocate) and a syscall. */
static void TP_Signal(int sig, siginfo_t *info, void *uc) {
    void *pc[TP_DEPTH + TP_SKIP];
    (void)sig, (void)info, (void)uc;
    uint32_t const i = __atomic_fetch_add(&tp_next, 1, __ATOMIC_RELAXED);
    if (i >= TP_MAX) {
        __atomic_fetch_add(&tp_lost, 1, __ATOMIC_RELAXED);
        return;
    }
    int const n = backtrace(pc, TP_DEPTH + TP_SKIP);
    tpSample_t *s = &tp_buf[i];
    s->tid = (uint32_t)syscall(SYS_gettid), s->depth = n > TP_SKIP ? (uint32_t)(n - TP_SKIP) : 0;
    for (uint32_t k = 0; k < s->depth; k++) s->pc[k] = (uint64_t)(uintptr_t)pc[k + TP_SKIP];
}

/* /proc/self/maps into path, for the addresses' modules and load bases. */
static void TP_WriteMaps(char const *path) {
    char chunk[4096];
    size_t n;
    FILE *in = fopen("/proc/self/maps", "rb"), *out = fopen(path, "wb");
    while (in && out && (n = fread(chunk, 1, sizeof(chunk), in)) > 0) fwrite(chunk, 1, n, out);
    if (!in || !out) fprintf(stderr, "tickprof: cannot write %s\n", path);
    if (in) fclose(in);
    if (out) fclose(out);
}

__attribute__((constructor)) static void TP_Start(void) {
    char const *out = getenv("OWW_PROF_OUT"), *us = getenv("OWW_PROF_US");
    void *prime[4];
    if (!out || !*out) return; /* preloaded into a program the profile is not for (a child): stay idle */
    tp_us = us && atoi(us) > 0 ? (uint32_t)atoi(us) : TP_US;
    tp_buf = mmap(NULL, sizeof(tpSample_t) * TP_MAX, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
    if (tp_buf == MAP_FAILED) {
        fprintf(stderr, "tickprof: no memory for %d samples; not sampling\n", TP_MAX), tp_buf = NULL;
        return;
    }
    backtrace(prime, 4); /* loads libgcc_s now: its first call allocates, which a signal handler must not */
    struct sigaction sa = { .sa_sigaction = TP_Signal, .sa_flags = SA_SIGINFO | SA_RESTART };
    sigemptyset(&sa.sa_mask), sigaction(SIGPROF, &sa, NULL);
    struct timeval const every = { tp_us / 1000000, tp_us % 1000000 };
    setitimer(ITIMER_PROF, &(struct itimerval){ .it_interval = every, .it_value = every }, NULL);
}

__attribute__((destructor)) static void TP_Stop(void) {
    char const *out = getenv("OWW_PROF_OUT");
    char maps[4096];
    if (!tp_buf) return;
    struct itimerval off = { 0 };
    setitimer(ITIMER_PROF, &off, NULL), signal(SIGPROF, SIG_IGN);
    uint32_t const n = tp_next < TP_MAX ? tp_next : TP_MAX, head[3] = { tp_us, n, tp_lost };
    FILE *f = fopen(out, "wb");
    if (!f) {
        fprintf(stderr, "tickprof: cannot write %s\n", out);
        return;
    }
    fwrite(TP_MAGIC, 1, 8, f), fwrite(head, sizeof(head), 1, f);
    for (uint32_t i = 0; i < n; i++) fwrite(&tp_buf[i], 8 + 8 * (size_t)tp_buf[i].depth, 1, f);
    fclose(f);
    snprintf(maps, sizeof(maps), "%s.maps", out), TP_WriteMaps(maps);
}
