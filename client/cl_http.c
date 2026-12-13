/*
 * cl_http.c — HTTPS for the updater, map browser and optional statistics: libcurl on
 * Linux, loaded by name at the first request (no build needs its headers and a system without it simply has no
 * updates or online maps), WinHTTP on Windows.
 *
 * Neither client follows a redirect by itself: every hop's address is checked with the request's allowed hosts
 * first (the updater's: github.com and GitHub's release storage; the browser's: epicwar.com and its storage), over
 * HTTPS with the system's certificates. Called on the update and map-browser threads, which may run at once: no
 * state outside the request is written after libcurl is loaded.
 */
#include "client/cl_http.h"

#include <SDL2/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef __APPLE__
#include <TargetConditionals.h>
#endif

#define HTTP_MAX_HOPS 5 // redirects; github.com/latest/download -> /download/<tag> -> release storage is two

#ifdef _WIN32
#include <winsock2.h> /* before windows.h, as cl_main.c and common/net.c in the same unity build need it */
#include <winhttp.h>
/* These SDK aliases would rename renderer/menu API members in the unity build. */
#undef DrawText
#undef PlaySound
#elif defined(UPD_PLATFORM) || (defined(__APPLE__) && !TARGET_OS_IPHONE && !TARGET_IPHONE_SIMULATOR)
#define HTTP_CURL 1
/* curl.h's numbers, unchanged since libcurl 7.32 (2013): the library is loaded, its header is not needed. */
typedef void CURL;
typedef long long curl_off_t;
enum {
    CURLE_OK = 0,
    CURLOPT_TIMEOUT = 13,
    CURLOPT_LOW_SPEED_LIMIT = 19,
    CURLOPT_LOW_SPEED_TIME = 20,
    CURLOPT_NOPROGRESS = 43,
    CURLOPT_FOLLOWLOCATION = 52,
    CURLOPT_CONNECTTIMEOUT = 78,
    CURLOPT_NOSIGNAL = 99,
    CURLOPT_PROTOCOLS = 181,
    CURLOPT_REDIR_PROTOCOLS = 182,
    CURLOPT_WRITEDATA = 10001,
    CURLOPT_URL = 10002,
    CURLOPT_POSTFIELDS = 10015,
    CURLOPT_USERAGENT = 10018,
    CURLOPT_HTTPHEADER = 10023,
    CURLOPT_XFERINFODATA = 10057,
    CURLOPT_WRITEFUNCTION = 20011,
    CURLOPT_XFERINFOFUNCTION = 20219,
    CURLINFO_REDIRECT_URL = 0x100000 + 31,
    CURLINFO_RESPONSE_CODE = 0x200000 + 2,
};
#define CURLPROTO_HTTPS (1 << 1) // curl.h's protocol bit for https
#define CURL_GLOBAL_DEFAULT 3 // curl.h's SSL | WIN32 init flags

/* libcurl's functions, once loaded */
static struct {
    void *lib;
    int (*global_init)(long);
    CURL *(*easy_init)(void);
    int (*easy_setopt)(CURL *, int, ...);
    int (*easy_perform)(CURL *);
    int (*easy_getinfo)(CURL *, int, ...);
    void (*easy_cleanup)(CURL *);
    char const *(*easy_strerror)(int);
    void *(*slist_append)(void *, char const *);
    void (*slist_free_all)(void *);
} curl;
#endif

/* Where a response's body goes and how far it is. */
typedef struct {
    httpRequest_t *req;
    uint64_t got;
    bool overflow;
    long code;
    void *handle;
} httpSink_t;

/* Only a 200's body is kept; a redirect's or an error page's is dropped. */
static bool HTTP_Write(httpSink_t *sink, void const *data, size_t size) {
    httpRequest_t *req = sink->req;
    if (sink->code != 200 || req->json) return true;
    if (req->file) {
        if (fwrite(data, 1, size, req->file) != size) return false;
    } else if (req->len + size >= req->cap) {
        sink->overflow = true;
        return false;
    } else {
        memcpy(req->buf + req->len, data, size), req->len += size, req->buf[req->len] = '\0';
    }
    sink->got += size;
    if (req->progress) req->progress(sink->got, req->total, req->user);
    return true;
}

#ifdef HTTP_CURL
static bool HTTP_LoadCurlLocked(void) {
#ifdef __APPLE__
    /* macOS ships libcurl in the OS dyld shared cache; no bundled library needed. */
    static cstring_t const names[] = { "/usr/lib/libcurl.4.dylib", "libcurl.4.dylib" };
#else
    /* Debian's and SteamOS's soname, then the GnuTLS build some distributions ship instead */
    static cstring_t const names[] = { "libcurl.so.4", "libcurl-gnutls.so.4" };
#endif
    static bool tried;
    if (tried) return curl.lib != NULL;
    tried = true;
    FOR_LOOP(i, sizeof(names) / sizeof(*names))
        if (!curl.lib) curl.lib = SDL_LoadObject(names[i]);
    if (!curl.lib) return false;
#define HTTP_FN(field, name) curl.field = (__typeof__(curl.field))SDL_LoadFunction(curl.lib, name)
    HTTP_FN(global_init, "curl_global_init");
    HTTP_FN(easy_init, "curl_easy_init");
    HTTP_FN(easy_setopt, "curl_easy_setopt");
    HTTP_FN(easy_perform, "curl_easy_perform");
    HTTP_FN(easy_getinfo, "curl_easy_getinfo");
    HTTP_FN(easy_cleanup, "curl_easy_cleanup");
    HTTP_FN(easy_strerror, "curl_easy_strerror");
    HTTP_FN(slist_append, "curl_slist_append");
    HTTP_FN(slist_free_all, "curl_slist_free_all");
#undef HTTP_FN
    if (curl.global_init && curl.easy_init && curl.easy_setopt && curl.easy_perform && curl.easy_getinfo &&
        curl.easy_cleanup && curl.easy_strerror && curl.slist_append && curl.slist_free_all &&
        curl.global_init(CURL_GLOBAL_DEFAULT) == CURLE_OK)
        return true;
    SDL_UnloadObject(curl.lib);
    curl.lib = NULL;
    return false;
}

/* Once, under a lock: the update and map-browser threads may both make their first request at the same time. */
static bool HTTP_LoadCurl(void) {
    static SDL_SpinLock lock;
    SDL_AtomicLock(&lock);
    bool const ok = HTTP_LoadCurlLocked();
    SDL_AtomicUnlock(&lock);
    return ok;
}

static size_t HTTP_CurlWrite(char *data, size_t size, size_t count, void *user) {
    httpSink_t *sink = user;
    curl.easy_getinfo(sink->handle, CURLINFO_RESPONSE_CODE, &sink->code);
    return HTTP_Write(sink, data, size * count) ? size * count : 0;
}

/* libcurl asks at least once a second: the total for the progress line, and whether the game is ending. */
static int HTTP_CurlProgress(void *user, curl_off_t total, curl_off_t now, curl_off_t up_total, curl_off_t up_now) {
    httpSink_t *sink = user;
    (void)now, (void)up_total, (void)up_now;
    if (sink->code == 200 && total > 0) sink->req->total = (uint64_t)total;
    return sink->req->cancel && SDL_AtomicGet(sink->req->cancel) ? 1 : 0;
}

/* One hop on a shared CURL handle: 200 fills the request, a redirect leaves its target in next. Reusing the handle
 * across redirect hops keeps the TCP/TLS connection pool alive when consecutive hops hit the same host (github.com). */
static bool HTTP_Hop(CURL *h, cstring_t url, httpRequest_t *req, uint32_t rem_ms, char *next, string_t err, size_t errsz, long *code) {
    httpSink_t sink = { .req = req, .handle = h };
    char const *location = NULL;
    int rc;
    curl.easy_setopt(h, CURLOPT_URL, url);
    curl.easy_setopt(h, CURLOPT_TIMEOUT, rem_ms ? (long)((rem_ms + 999u) / 1000u) : (long)req->total_s);
    curl.easy_setopt(h, CURLOPT_WRITEDATA, &sink);
    curl.easy_setopt(h, CURLOPT_XFERINFODATA, &sink);
    rc = curl.easy_perform(h);
    curl.easy_getinfo(h, CURLINFO_RESPONSE_CODE, code);
    if (rc == CURLE_OK && *code >= 300 && *code < 400 && curl.easy_getinfo(h, CURLINFO_REDIRECT_URL, &location) == CURLE_OK && location)
        strlcpy(next, location, UPD_URL_MAX);
    if (rc != CURLE_OK)
        snprintf(err, errsz, "%s", sink.overflow ? "the answer is too large" : curl.easy_strerror(rc));
    return rc == CURLE_OK;
}
#endif

#ifdef _WIN32
/* One hop through a shared WinHTTP session, its redirects off; timeouts are clamped to the remaining total budget
 * (rem_ms) so redirect chains on slow networks still respect req->total_s. Reusing session keeps github.com's
 * TCP/TLS connection alive across the latest/download -> download/<tag> hops. */
static bool HTTP_Hop(HINTERNET session, cstring_t url, httpRequest_t *req, uint32_t rem_ms, char *next, string_t err, size_t errsz, long *code) {
    enum { HTTP_READ_CHUNK = 65536 };
    /* the hop's own buffers: the update and map-browser threads may both be in a request */
    wchar_t *wide = malloc(sizeof(wchar_t) * UPD_URL_MAX * 2), *location = wide ? wide + UPD_URL_MAX : NULL;
    uint8_t *buf = malloc(HTTP_READ_CHUNK);
    wchar_t host[256], clen[32];
    URL_COMPONENTS parts = { .dwStructSize = sizeof(parts), .lpszHostName = host, .dwHostNameLength = 256,
                             .dwUrlPathLength = (DWORD)-1, .dwExtraInfoLength = (DWORD)-1 };
    HINTERNET connect = NULL, request = NULL;
    DWORD status = 0, size = sizeof(status), off = WINHTTP_DISABLE_REDIRECTS;
    char length[32] = "";
    httpSink_t sink = { .req = req };
    uint32_t const hop_start = SDL_GetTicks();
    uint32_t conn_ms = req->connect_s * 1000u, stall_ms = req->stall_s * 1000u;
    bool ok = false;
    *code = 0;
    if (!wide || !buf) return free(wide), free(buf), snprintf(err, errsz, "out of memory"), false;
    if (!MultiByteToWideChar(CP_UTF8, 0, url, -1, wide, UPD_URL_MAX) || !WinHttpCrackUrl(wide, 0, 0, &parts))
        return free(wide), free(buf), snprintf(err, errsz, "cannot read the address %.200s", url), false;
    if (rem_ms) {
        if (!conn_ms || conn_ms > rem_ms) conn_ms = rem_ms;
        if (!stall_ms || stall_ms > rem_ms) stall_ms = rem_ms;
    }
    WinHttpSetTimeouts(session, (int)conn_ms, (int)conn_ms, (int)stall_ms, (int)stall_ms);
    connect = WinHttpConnect(session, host, INTERNET_DEFAULT_HTTPS_PORT, 0);
    if (connect) request = WinHttpOpenRequest(connect, req->json ? L"POST" : L"GET", parts.lpszUrlPath, NULL,
                                              WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE);
    DWORD const len = req->json ? (DWORD)strlen(req->json) : 0;
    LPCWSTR headers = req->json ? L"Content-Type: application/json\r\n" : WINHTTP_NO_ADDITIONAL_HEADERS;
    if (request && WinHttpSetOption(request, WINHTTP_OPTION_DISABLE_FEATURE, &off, sizeof(off)) &&
        WinHttpSendRequest(request, headers, headers ? (DWORD)-1 : 0, (void *)req->json, len, len, 0) &&
        WinHttpReceiveResponse(request, NULL) &&
        WinHttpQueryHeaders(request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &status, &size, WINHTTP_NO_HEADER_INDEX)) {
        sink.code = *code = (long)status;
        size = sizeof(wchar_t) * UPD_URL_MAX;
        if (status >= 300 && status < 400 && WinHttpQueryHeaders(request, WINHTTP_QUERY_LOCATION, WINHTTP_HEADER_NAME_BY_INDEX, location, &size, WINHTTP_NO_HEADER_INDEX))
            WideCharToMultiByte(CP_UTF8, 0, location, -1, next, UPD_URL_MAX, NULL, NULL);
        size = sizeof(clen);
        if (status == 200 && WinHttpQueryHeaders(request, WINHTTP_QUERY_CONTENT_LENGTH, WINHTTP_HEADER_NAME_BY_INDEX, clen, &size, WINHTTP_NO_HEADER_INDEX))
            WideCharToMultiByte(CP_UTF8, 0, clen, -1, length, sizeof(length), NULL, NULL), req->total = strtoull(length, NULL, 10);
        ok = true;
        for (DWORD got = 0; ok && status == 200; ) {
            if (req->cancel && SDL_AtomicGet(req->cancel)) { snprintf(err, errsz, "cancelled"); ok = false; break; }
            if (rem_ms && SDL_GetTicks() - hop_start >= rem_ms) { snprintf(err, errsz, "request timed out"); ok = false; break; }
            if (!WinHttpReadData(request, buf, HTTP_READ_CHUNK, &got)) { snprintf(err, errsz, "the download stopped (error %lu)", GetLastError()); ok = false; break; }
            if (!got) break;
            if (!HTTP_Write(&sink, buf, got)) { snprintf(err, errsz, "%s", sink.overflow ? "the answer is too large" : "cannot write the download"); ok = false; }
        }
    } else {
        snprintf(err, errsz, "no connection to the server (error %lu)", GetLastError());
    }
    if (request) WinHttpCloseHandle(request);
    if (connect) WinHttpCloseHandle(connect);
    free(wide), free(buf);
    return ok;
}
#endif

bool HTTP_Available(void) {
#ifdef HTTP_CURL
    return HTTP_LoadCurl();
#elif defined(_WIN32)
    return true;
#else
    return false;
#endif
}

/* Only GET may follow a redirect, and every destination must pass the request's allowlist. */
static bool HTTP_Run(cstring_t url, httpRequest_t *req, string_t err, size_t errsz) {
#if defined(HTTP_CURL) || defined(_WIN32)
    char at[UPD_URL_MAX], next[UPD_URL_MAX];
    bool (*allowed)(cstring_t) = req->allowed ? req->allowed : UPD_UrlAllowed;
    uint32_t const start_ms = SDL_GetTicks(), total_ms = req->total_s * 1000u;
    long code = 0;
    bool ok = false;
    cstring_t const ua = req->json ? "Mozilla/5.0 OpenWorkWork/" BZ_VERSION : HTTP_USER_AGENT;
    if (!HTTP_Available()) return snprintf(err, errsz, "no HTTPS client (libcurl) on this system"), false;
#ifdef HTTP_CURL
    CURL *sess = curl.easy_init();
    if (!sess) return snprintf(err, errsz, "libcurl could not start a request"), false;
    void *headers = NULL;
    if (req->json) {
        headers = curl.slist_append(NULL, "Content-Type: application/json");
        if (!headers || curl.easy_setopt(sess, CURLOPT_HTTPHEADER, headers) != CURLE_OK ||
            curl.easy_setopt(sess, CURLOPT_POSTFIELDS, req->json) != CURLE_OK) {
            curl.slist_free_all(headers);
            curl.easy_cleanup(sess);
            return snprintf(err, errsz, "cannot prepare JSON request"), false;
        }
    }
    curl.easy_setopt(sess, CURLOPT_USERAGENT, ua);
    curl.easy_setopt(sess, CURLOPT_PROTOCOLS, (long)CURLPROTO_HTTPS);
    curl.easy_setopt(sess, CURLOPT_REDIR_PROTOCOLS, (long)CURLPROTO_HTTPS);
    curl.easy_setopt(sess, CURLOPT_FOLLOWLOCATION, 0L);
    curl.easy_setopt(sess, CURLOPT_NOSIGNAL, 1L);
    curl.easy_setopt(sess, CURLOPT_CONNECTTIMEOUT, (long)req->connect_s);
    curl.easy_setopt(sess, CURLOPT_LOW_SPEED_LIMIT, 1L);
    curl.easy_setopt(sess, CURLOPT_LOW_SPEED_TIME, (long)req->stall_s);
    curl.easy_setopt(sess, CURLOPT_WRITEFUNCTION, HTTP_CurlWrite);
    curl.easy_setopt(sess, CURLOPT_NOPROGRESS, 0L);
    curl.easy_setopt(sess, CURLOPT_XFERINFOFUNCTION, HTTP_CurlProgress);
#else
    wchar_t agent[160];
    MultiByteToWideChar(CP_UTF8, 0, ua, -1, agent, 160);
    HINTERNET sess = WinHttpOpen(agent, WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!sess) return snprintf(err, errsz, "WinHTTP could not start a session (error %lu)", GetLastError()), false;
#endif
    strlcpy(at, url, sizeof(at));
    FOR_LOOP(hop, HTTP_MAX_HOPS) {
        uint32_t rem_ms = 0;
        next[0] = '\0';
        if (req->cancel && SDL_AtomicGet(req->cancel)) { snprintf(err, errsz, "cancelled"); break; }
        if (total_ms) {
            uint32_t const elapsed = SDL_GetTicks() - start_ms;
            if (elapsed >= total_ms) { snprintf(err, errsz, "request timed out"); break; }
            rem_ms = total_ms - elapsed;
        }
        if (!allowed(at)) { snprintf(err, errsz, "refused to reach %.200s", at); break; }
        req->len = 0, req->total = 0;
        if (req->file && (fflush(req->file) || fseek(req->file, 0, SEEK_SET))) { snprintf(err, errsz, "cannot rewind the download"); break; }
        if (!HTTP_Hop(sess, at, req, rem_ms, next, err, errsz, &code)) break;
        if (req->json) {
            ok = code >= 200 && code < 300;
            if (!ok) snprintf(err, errsz, "the server answered %ld", code);
            break;
        }
        if (code == 200) { ok = true; break; }
        if (code < 300 || code >= 400 || !next[0]) { snprintf(err, errsz, "the server answered %ld", code); break; }
        strlcpy(at, next, sizeof(at));
        if (hop + 1 == HTTP_MAX_HOPS) snprintf(err, errsz, "too many redirects");
    }
#ifdef HTTP_CURL
    curl.easy_cleanup(sess);
    curl.slist_free_all(headers);
#else
    WinHttpCloseHandle(sess);
#endif
    return ok;
#else
    (void)url, (void)req;
    return snprintf(err, errsz, "no HTTPS client on this platform"), false;
#endif
}

bool HTTP_Get(cstring_t url, httpRequest_t *req, string_t err, size_t errsz) {
    req->json = NULL;
    return HTTP_Run(url, req, err, errsz);
}

bool HTTP_PostJSON(cstring_t url, httpRequest_t *req, char err[256]) {
    if (!req->json || !req->allowed) return snprintf(err, 256, "missing JSON or destination policy"), false;
    return HTTP_Run(url, req, err, 256);
}
