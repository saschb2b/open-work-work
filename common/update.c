/*
 * update.c — release versions, update.json, the hosts a download may touch, and SHA-256 (docs/updates.md).
 *
 * Pure functions: tests/test_update.c runs them on made-up manifests and known SHA-256 answers.
 */
#include "update.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#define UPD_JSON_TEXT_MAX 128 // bytes; the longest string update.json holds is a file name

/* A run of update.json's text: one JSON value. */
typedef struct {
    char const *p;
    size_t n;
} updSpan_t;

/* The hosts a request or one of its redirects may reach: GitHub's release pages and the storage its downloads
 * redirect to (objects.githubusercontent.com until 2025, release-assets.githubusercontent.com since). */
static cstring_t const upd_hosts[] = {
    "github.com",
    "objects.githubusercontent.com",
    "release-assets.githubusercontent.com",
};

static uint32_t const upd_k[64] = {
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
    0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
    0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
    0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
    0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
    0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
    0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
    0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2,
};

/* X.Y.Z and nothing else: a dev build's "dev" or a git describe's "0.1.0-4-gabc" is no release. */
bool UPD_ParseVersion(cstring_t text, updVersion_t *out) {
    unsigned a, b, c;
    int stop = 0;
    if (!text || !isdigit((unsigned char)*text) || strlen(text) > 31) return false;
    for (cstring_t p = text; *p; p++)
        if (!isdigit((unsigned char)*p) && *p != '.') return false;
    if (sscanf(text, "%u.%u.%u%n", &a, &b, &c, &stop) != 3 || text[stop]) return false;
    *out = (updVersion_t){ a, b, c };
    return true;
}

int UPD_CompareVersions(updVersion_t a, updVersion_t b) {
    if (a.major != b.major) return a.major < b.major ? -1 : 1;
    if (a.minor != b.minor) return a.minor < b.minor ? -1 : 1;
    return a.patch < b.patch ? -1 : a.patch > b.patch;
}

/* HTTPS to one of hosts[0..count), on its default port, without user info: every hop of a request is checked,
 * since the HTTP clients follow no redirect by themselves. The map browser (common/mapsite.c) checks its own hosts
 * with it. */
bool UPD_UrlHostIn(cstring_t url, cstring_t const *hosts, uint32_t count) {
    char host[256];
    int stop = 0;
    if (!url || strncmp(url, "https://", 8) || sscanf(url + 8, "%255[^/?#]%n", host, &stop) != 1) return false;
    if (!strchr("/?#", url[8 + stop]) || strchr(host, '@') || strchr(host, ':')) return false;
    for (cstring_t p = url; *p; p++)
        if ((unsigned char)*p <= ' ' || *p == 0x7f) return false;
    FOR_LOOP(i, count)
        if (!strcasecmp(host, hosts[i])) return true;
    return false;
}

bool UPD_UrlAllowed(cstring_t url) { return UPD_UrlHostIn(url, upd_hosts, sizeof(upd_hosts) / sizeof(*upd_hosts)); }

static char const *upd_json_ws(char const *p, char const *e) {
    while (p < e && isspace((unsigned char)*p)) p++;
    return p;
}

/* The end of the JSON value at p (a string, object, array or bare literal); NULL when it runs off the text. */
static char const *upd_json_skip(char const *p, char const *e) {
    int depth = 0;
    if (p >= e) return NULL;
    if (*p == '"') {
        for (p++; p < e; p++)
            if (*p == '\\') p++;
            else if (*p == '"') return p + 1;
        return NULL;
    }
    if (*p != '{' && *p != '[') {
        while (p < e && *p != ',' && *p != '}' && *p != ']' && !isspace((unsigned char)*p)) p++;
        return p;
    }
    for (; p < e; p++) {
        if (*p == '"') {
            if (!(p = upd_json_skip(p, e))) return NULL;
            p--;
        } else if (*p == '{' || *p == '[') depth++;
        else if ((*p == '}' || *p == ']') && --depth == 0) return p + 1;
    }
    return NULL;
}

/* The value of `key` among the object's own members (not nested ones). */
static bool upd_json_member(updSpan_t obj, cstring_t key, updSpan_t *out) {
    char const *e = obj.p + obj.n, *p = upd_json_ws(obj.p, e);
    size_t const klen = strlen(key);
    if (p >= e || *p != '{') return false;
    for (p = upd_json_ws(p + 1, e); p < e && *p == '"';) {
        char const *k = p + 1, *kend = upd_json_skip(p, e), *v, *vend;
        if (!kend || (p = upd_json_ws(kend, e)) >= e || *p != ':') return false;
        v = upd_json_ws(p + 1, e);
        if (!(vend = upd_json_skip(v, e)) || vend == v) return false;
        if ((size_t)(kend - 1 - k) == klen && !memcmp(k, key, klen)) return *out = (updSpan_t){ v, (size_t)(vend - v) }, true;
        p = upd_json_ws(vend, e);
        if (p < e && *p == ',') p = upd_json_ws(p + 1, e);
    }
    return false;
}

/* A plain string member: update.json's strings are versions, tags, names and hex, so an escape is refused. */
static bool upd_json_text(updSpan_t obj, cstring_t key, string_t out, size_t size) {
    updSpan_t v;
    if (!upd_json_member(obj, key, &v) || v.n < 2 || v.p[0] != '"' || v.n - 2 >= size || memchr(v.p, '\\', v.n))
        return false;
    memcpy(out, v.p + 1, v.n - 2);
    out[v.n - 2] = '\0';
    return true;
}

static bool upd_json_number(updSpan_t obj, cstring_t key, uint64_t *out) {
    updSpan_t v;
    char text[24];
    if (!upd_json_member(obj, key, &v) || !v.n || v.n >= sizeof(text)) return false;
    memcpy(text, v.p, v.n);
    text[v.n] = '\0';
    FOR_LOOP(i, v.n)
        if (!isdigit((unsigned char)text[i])) return false;
    *out = strtoull(text, NULL, 10);
    return true;
}

/* A release file's name: letters, digits, '.', '-' and '_', so it is one path component and one URL segment. */
static bool upd_plain_name(cstring_t name) {
    if (!*name || *name == '.') return false;
    for (; *name; name++)
        if (!isalnum((unsigned char)*name) && !strchr(".-_", *name)) return false;
    return true;
}

static bool upd_hex(cstring_t text, uint8_t *out, size_t size) {
    if (strlen(text) != size * 2) return false;
    FOR_LOOP(i, size) {
        unsigned byte;
        if (!isxdigit((unsigned char)text[2 * i]) || !isxdigit((unsigned char)text[2 * i + 1]) ||
            sscanf(text + 2 * i, "%2x", &byte) != 1) return false;
        out[i] = (uint8_t)byte;
    }
    return true;
}

/* update.json's newest release and this platform's file (tools/update_manifest.py writes it):
 *   { "version": "0.2.0", "tag": "v0.2.0", "protocol": 27,
 *     "files": { "linux-x86_64": { "name": "...", "size": 123, "sha256": "<64 hex>" }, ... } }
 * Everything the download relies on is checked here; a manifest that fails says why in err. */
bool UPD_ParseManifest(char const *json, size_t len, cstring_t platform, updManifest_t *out, string_t err,
                       size_t errsz) {
    updSpan_t const root = { json, len };
    updSpan_t files, file;
    char text[UPD_JSON_TEXT_MAX], want[UPD_JSON_TEXT_MAX + 1];
    uint64_t number;
    *out = (updManifest_t){ 0 };
#define UPD_FAIL(...) return snprintf(err, errsz, __VA_ARGS__), false
    if (!upd_json_text(root, "version", text, sizeof(text)) || !UPD_ParseVersion(text, &out->version))
        UPD_FAIL("update.json has no release version");
    snprintf(want, sizeof(want), "v%s", text);
    if (!upd_json_text(root, "tag", out->tag, sizeof(out->tag)) || strcmp(out->tag, want))
        UPD_FAIL("update.json's tag is not %s", want);
    if (!upd_json_number(root, "protocol", &number) || !number || number > UINT32_MAX)
        UPD_FAIL("update.json has no network protocol");
    out->protocol = (uint32_t)number;
    if (!platform) UPD_FAIL("this platform has no release file");
    if (!upd_json_member(root, "files", &files) || !upd_json_member(files, platform, &file))
        UPD_FAIL("release %s has no file for %s", out->tag, platform);
    if (!upd_json_text(file, "name", out->name, sizeof(out->name)) || !upd_plain_name(out->name))
        UPD_FAIL("release %s's %s file has no usable name", out->tag, platform);
    if (!upd_json_number(file, "size", &out->size) || !out->size || out->size > UPD_ASSET_MAX)
        UPD_FAIL("%s has no usable size", out->name);
    if (!upd_json_text(file, "sha256", text, sizeof(text)) || !upd_hex(text, out->sha256, sizeof(out->sha256)))
        UPD_FAIL("%s has no SHA-256", out->name);
#undef UPD_FAIL
    return true;
}

/* The file's address at its release's tag; update.json carries no address, so it cannot point elsewhere. */
void UPD_AssetUrl(updManifest_t const *manifest, string_t out, size_t size) {
    snprintf(out, size, UPD_RELEASES "/download/%s/%s", manifest->tag, manifest->name);
}

/* The release's notes page, from its tag as the download's address is: update.json's "notes" is not followed. */
void UPD_NotesUrl(cstring_t tag, string_t out, size_t size) { snprintf(out, size, UPD_RELEASES "/tag/%s", tag); }

/* Four hex digits at p, or -1. */
static long upd_hex4(char const *p, char const *e) {
    char text[5] = "";
    if (e - p < 4) return -1;
    memcpy(text, p, 4);
    FOR_LOOP(i, 4)
        if (!isxdigit((unsigned char)text[i])) return -1;
    return strtol(text, NULL, 16);
}

/* A code point as UTF-8 into out; returns its length. */
static uint32_t upd_utf8(uint32_t c, char *out) {
    static uint8_t const lead[] = { 0, 0, 0xC0, 0xE0, 0xF0 };
    uint32_t const len = c < 0x80 ? 1 : c < 0x800 ? 2 : c < 0x10000 ? 3 : 4;
    for (uint32_t i = len - 1; i > 0; i--, c >>= 6) out[i] = (char)(0x80 | (c & 0x3F));
    out[0] = (char)(lead[len] | c);
    return len;
}

/* A JSON string with its escapes decoded into UTF-8 text, for news shown to the player. \b \f \n \r \t become
 * spaces (a line of news is one paragraph); a raw control character or a broken escape fails. Text longer than out
 * is cut at a character's boundary. */
static bool upd_json_string(updSpan_t v, string_t out, size_t size) {
    static char const simple[] = "\"\"\\\\//b f n r t "; /* the escape's letter, then the character it stands for */
    char const *p = v.p + 1, *e = v.p + v.n - 1, *esc;
    char utf[4];
    size_t n = 0;
    long c, lo;
    if (v.n < 2 || v.p[0] != '"' || !size) return false;
    while (p < e) {
        uint32_t len = 1;
        if ((c = (unsigned char)*p++) < 0x20) return false;
        if (c != '\\') utf[0] = (char)c;
        else if (p >= e) return false;
        else if (*p != 'u') {
            if (!*p || !(esc = strchr(simple, *p++)) || (esc - simple) % 2) return false;
            utf[0] = esc[1];
        } else {
            if ((c = upd_hex4(p + 1, e)) < 0 || (c >= 0xDC00 && c < 0xE000)) return false;
            p += 5;
            if (c >= 0xD800 && c < 0xDC00) { /* a surrogate pair: its low half follows as \uDCxx..\uDFxx */
                if (e - p < 6 || p[0] != '\\' || p[1] != 'u' || (lo = upd_hex4(p + 2, e)) < 0xDC00 || lo >= 0xE000)
                    return false;
                c = 0x10000 + ((c - 0xD800) << 10) + (lo - 0xDC00), p += 6;
            }
            if (!c) return false;
            len = upd_utf8((uint32_t)c, utf);
        }
        if (n + len < size) memcpy(out + n, utf, len), n += len;
        else size = n + 1; /* full: nothing after this character fits either */
    }
    /* a raw multi-byte character cut by the size: drop its first bytes */
    for (size_t k = n; k > 0 && n - k < 4; k--) {
        uint8_t const b = (uint8_t)out[k - 1];
        if ((b & 0xC0) == 0x80) continue;
        if (b >= 0xC0 && n - (k - 1) < (b >= 0xF0 ? 4u : b >= 0xE0 ? 3u : 2u)) n = k - 1;
        break;
    }
    out[n] = '\0';
    return true;
}

/* update.json's news (tools/update_manifest.py): its "tag" and, from 0.3.0's on, "title" (a string) and "entries"
 * (an array of strings), each optional. A title or entry update.json breaks fails the whole news, so the launcher
 * says it could not be read instead of showing part of it; entries past UPD_NEWS_ENTRIES are not kept. */
bool UPD_ParseNews(char const *json, size_t len, updNews_t *out) {
    updSpan_t const root = { json, len };
    updSpan_t v, list;
    updVersion_t version;
    char const *p, *e, *end;
    *out = (updNews_t){ 0 };
    if (!upd_json_text(root, "tag", out->tag, sizeof(out->tag)) || out->tag[0] != 'v' ||
        !UPD_ParseVersion(out->tag + 1, &version))
        return false;
    if (upd_json_member(root, "title", &v) && !upd_json_string(v, out->title, sizeof(out->title))) return false;
    if (!upd_json_member(root, "entries", &list)) return true;
    if (list.p[0] != '[') return false;
    e = list.p + list.n - 1;
    for (p = upd_json_ws(list.p + 1, e); p < e; p = upd_json_ws(p, e)) {
        if (!(end = upd_json_skip(p, e)) || out->num_entries == UPD_NEWS_ENTRIES) break;
        if (!upd_json_string((updSpan_t){ p, (size_t)(end - p) }, out->entries[out->num_entries], UPD_NEWS_TEXT))
            return false;
        out->num_entries += out->entries[out->num_entries][0] != '\0';
        if ((p = upd_json_ws(end, e)) < e && *p++ != ',') return false;
    }
    return true;
}

/* update.json's key for this copy: the AppImage's when it runs from one (appimage: its file, or NULL), else the
 * platform's archive. */
cstring_t UPD_PlatformKey(cstring_t appimage) {
#ifdef UPD_PLATFORM_APPIMAGE
    if (appimage && *appimage) return UPD_PLATFORM_APPIMAGE;
#else
    (void)appimage;
#endif
    return UPD_PLATFORM_KEY;
}

#define UPD_ROR(x, n) (((x) >> (n)) | ((x) << (32 - (n))))

static void upd_sha256_block(uint32_t h[8], uint8_t const *p) {
    uint32_t w[64], a[8];
    FOR_LOOP(i, 16) w[i] = (uint32_t)p[4 * i] << 24 | (uint32_t)p[4 * i + 1] << 16 | (uint32_t)p[4 * i + 2] << 8 | p[4 * i + 3];
    for (int i = 16; i < 64; i++) {
        uint32_t const s0 = UPD_ROR(w[i - 15], 7) ^ UPD_ROR(w[i - 15], 18) ^ (w[i - 15] >> 3);
        uint32_t const s1 = UPD_ROR(w[i - 2], 17) ^ UPD_ROR(w[i - 2], 19) ^ (w[i - 2] >> 10);
        w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }
    memcpy(a, h, sizeof(a));
    FOR_LOOP(i, 64) {
        uint32_t const t1 = a[7] + (UPD_ROR(a[4], 6) ^ UPD_ROR(a[4], 11) ^ UPD_ROR(a[4], 25)) +
                            ((a[4] & a[5]) ^ (~a[4] & a[6])) + upd_k[i] + w[i];
        uint32_t const t2 = (UPD_ROR(a[0], 2) ^ UPD_ROR(a[0], 13) ^ UPD_ROR(a[0], 22)) +
                            ((a[0] & a[1]) ^ (a[0] & a[2]) ^ (a[1] & a[2]));
        /* h=g, g=f, f=e, e=d+t1, d=c, c=b, b=a, a=t1+t2 */
        memmove(a + 1, a, 7 * sizeof(*a));
        a[4] += t1;
        a[0] = t1 + t2;
    }
    FOR_LOOP(i, 8) h[i] += a[i];
}

void UPD_Sha256Init(updSha256_t *s) {
    *s = (updSha256_t){ .h = { 0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab,
                               0x5be0cd19 } };
}

void UPD_Sha256Update(updSha256_t *s, void const *data, size_t size) {
    uint8_t const *p = data;
    s->len += size;
    while (size) {
        size_t const take = size < 64 - s->fill ? size : 64 - s->fill;
        memcpy(s->buf + s->fill, p, take);
        s->fill += (uint32_t)take, p += take, size -= take;
        if (s->fill == 64) upd_sha256_block(s->h, s->buf), s->fill = 0;
    }
}

void UPD_Sha256Final(updSha256_t *s, uint8_t out[32]) {
    uint64_t const bits = s->len * 8;
    uint8_t const one = 0x80, zero = 0;
    uint8_t length[8];
    UPD_Sha256Update(s, &one, 1);
    while (s->fill != 56) UPD_Sha256Update(s, &zero, 1);
    FOR_LOOP(i, 8) length[i] = (uint8_t)(bits >> (56 - 8 * i));
    UPD_Sha256Update(s, length, sizeof(length));
    FOR_LOOP(i, 32) out[i] = (uint8_t)(s->h[i / 4] >> (24 - 8 * (i % 4)));
}

/* Its buffer is the call's own: the update thread and the map browser's thread (client/cl_mapsite.c) hash files at
 * the same time. */
bool UPD_Sha256File(cstring_t path, uint8_t out[32], uint64_t *size) {
    enum { UPD_HASH_CHUNK = 65536 };
    updSha256_t s;
    size_t n;
    uint8_t *buf = malloc(UPD_HASH_CHUNK);
    FILE *f = buf ? fopen(path, "rb") : NULL;
    if (!f) return free(buf), false;
    UPD_Sha256Init(&s);
    *size = 0;
    while ((n = fread(buf, 1, UPD_HASH_CHUNK, f)) > 0) UPD_Sha256Update(&s, buf, n), *size += n;
    bool const ok = !ferror(f);
    fclose(f);
    free(buf);
    UPD_Sha256Final(&s, out);
    return ok;
}

/* The downloaded file is the release's: its size and SHA-256 are update.json's. */
bool UPD_VerifyFile(cstring_t path, updManifest_t const *manifest, string_t err, size_t errsz) {
    uint8_t digest[32];
    uint64_t size;
    unsigned long long const want = manifest->size;
    if (!UPD_Sha256File(path, digest, &size)) return snprintf(err, errsz, "cannot read %s", path), false;
    if (size != want)
        return snprintf(err, errsz, "%s is %llu bytes, the release says %llu", manifest->name, (unsigned long long)size, want), false;
    if (memcmp(digest, manifest->sha256, sizeof(digest)))
        return snprintf(err, errsz, "%s does not match the release's SHA-256", manifest->name), false;
    return true;
}
