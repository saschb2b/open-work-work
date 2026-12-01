/*
 * cl_http.h — the updater's HTTPS GET (client/cl_http.c, docs/updates.md): libcurl on Linux, WinHTTP on Windows,
 * every redirect checked against UPD_UrlAllowed. Used from the update thread only.
 */
#ifndef cl_http_h
#define cl_http_h

#include <SDL2/SDL_atomic.h>
#include <stdio.h>

#include "common/update.h"

/* A GET: the body goes to file when set, else into buf (cap bytes, kept NUL-terminated). */
typedef struct {
    FILE *file;
    char *buf;
    size_t len, cap;
    uint64_t total;          /* the body's announced size, 0 until known */
    uint32_t connect_s;      /* seconds to reach the host */
    uint32_t total_s;        /* seconds for the whole request; 0 for none (a download) */
    uint32_t stall_s;        /* seconds without a byte before giving up */
    SDL_atomic_t *cancel;    /* set: give up (the game is ending) */
    void (*progress)(uint64_t got, uint64_t total, void *user);
    void *user;
} httpRequest_t;

bool HTTP_Available(void);
bool HTTP_Get(cstring_t url, httpRequest_t *req, string_t err, size_t errsz);

#endif
