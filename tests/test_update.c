/*
 * test_update.c — the updater's pure parts (docs/updates.md): versions, the host allowlist, update.json as
 * tools/update_manifest.py writes it, this platform's file, the launcher's news from it, SHA-256's known answers,
 * archive entries a release may
 * hold, the tar.gz and zip readers, and a staged release put over a made-up install without touching its
 * Warcraft III files.
 */
#include "test.h"
#include "update.h"

#include <stdlib.h>
#include <sys/stat.h>
#include <zlib.h>

#define TEST_UPDATE_DIR "build/tests/update" // scratch folder below the repository's build tree

/* update.json as tools/update_manifest.py writes it (tests/test_update_manifest.py checks the tool's side). The news
 * keys, title and entries, came with 0.3.0; the download's parser skips them like any unknown key. */
static char const manifest_json[] =
    "{\n"
    "  \"version\": \"0.2.0\",\n"
    "  \"tag\": \"v0.2.0\",\n"
    "  \"protocol\": 28,\n"
    "  \"notes\": \"https://github.com/saschb2b/open-work-work/releases/tag/v0.2.0\",\n"
    "  \"title\": \"One file to start, on Windows, Linux and the Steam Deck\",\n"
    "  \"entries\": [\n"
    "    \"One download that starts the game, on Windows and Linux\",\n"
    "    \"Windows finds Battle.net\\u2019s Warcraft III (Legacy) by itself\"\n"
    "  ],\n"
    "  \"files\": {\n"
    "    \"linux-x86_64\": {\n"
    "      \"name\": \"open-work-work-0.2.0-linux-x86_64.tar.gz\",\n"
    "      \"size\": 61234567,\n"
    "      \"sha256\": \"ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad\"\n"
    "    },\n"
    "    \"linux-x86_64-appimage\": {\n"
    "      \"name\": \"Open-Work-Work-0.2.0-x86_64.AppImage\",\n"
    "      \"size\": 65000000,\n"
    "      \"sha256\": \"2cf24dba5fb0a30e26e83b2ac5b9e29e1b161e5c1fa7425e73043362938b9824\"\n"
    "    },\n"
    "    \"windows-x64\": {\n"
    "      \"name\": \"open-work-work-0.2.0-windows-x64.zip\",\n"
    "      \"size\": 70000000,\n"
    "      \"sha256\": \"e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855\"\n"
    "    }\n"
    "  }\n"
    "}\n";

static void put_file(cstring_t path, cstring_t text) {
    FILE *f;
    char dir[MAX_PATHLEN];
    strlcpy(dir, path, sizeof(dir));
    for (char *p = dir + 1; *p; p++)
        if (*p == '/') *p = '\0', mkdir(dir, 0755), *p = '/';
    f = fopen(path, "wb");
    T_NOT_NULL(f);
    if (f) fputs(text, f), fclose(f);
}

static bool file_is(cstring_t path, cstring_t text) {
    char buf[256] = "";
    FILE *f = fopen(path, "rb");
    if (!f) return false;
    size_t const n = fread(buf, 1, sizeof(buf) - 1, f);
    fclose(f);
    buf[n] = '\0';
    return !strcmp(buf, text);
}

static bool exists(cstring_t path) { struct stat st; return !stat(path, &st); }

static void hex(uint8_t const digest[32], char out[65]) { FOR_LOOP(i, 32) sprintf(out + 2 * i, "%02x", digest[i]); }

static void tar_entry(gzFile gz, cstring_t name, char type, cstring_t data, unsigned mode) {
    uint8_t hdr[512] = { 0 };
    size_t const n = data ? strlen(data) : 0;
    unsigned sum = 0;
    static uint8_t const pad[512];
    snprintf((char *)hdr, 100, "%s", name);
    snprintf((char *)hdr + 100, 8, "%07o", mode);
    snprintf((char *)hdr + 124, 12, "%011o", (unsigned)n);
    memset(hdr + 148, ' ', 8);
    hdr[156] = (uint8_t)type;
    memcpy(hdr + 257, "ustar\0" "00", 8);
    FOR_LOOP(i, sizeof(hdr)) sum += hdr[i];
    snprintf((char *)hdr + 148, 8, "%06o", sum);
    gzwrite(gz, hdr, sizeof(hdr));
    if (n) gzwrite(gz, data, (unsigned)n), gzwrite(gz, pad, (unsigned)((512 - n % 512) % 512));
}

static void tar_end(gzFile gz) {
    static uint8_t const zero[1024];
    gzwrite(gz, zero, sizeof(zero));
    gzclose(gz);
}

static void put16(FILE *f, uint32_t v) { fputc((int)(v & 0xff), f), fputc((int)(v >> 8 & 0xff), f); }
static void put32(FILE *f, uint32_t v) { put16(f, v & 0xffff), put16(f, v >> 16); }

/* A zip with each entry stored or deflated as asked, `corrupt` flipping one entry's CRC-32. */
typedef struct {
    cstring_t name;
    cstring_t data;
    bool deflate;
    uint8_t const *stream; /* optional raw DEFLATE data for exact buffer boundaries */
    uint32_t length;
} zipEntry_t;

static void zip_write(cstring_t path, zipEntry_t const *entries, uint32_t count, bool corrupt) {
    FILE *f = fopen(path, "wb");
    uint32_t offsets[8], crcs[8], packed[8], dir_at, dir_end;
    uint8_t out[1024];
    T_NOT_NULL(f);
    if (!f || count > 8) return;
    FOR_LOOP(i, count) {
        zipEntry_t const *e = &entries[i];
        uint32_t const n = (uint32_t)strlen(e->data);
        z_stream z = { 0 };
        crcs[i] = (uint32_t)crc32(0, (Bytef const *)e->data, n) ^ (corrupt && i == count - 1);
        packed[i] = n;
        if (e->stream) packed[i] = e->length;
        else if (e->deflate) {
            deflateInit2(&z, 9, Z_DEFLATED, -MAX_WBITS, 8, Z_DEFAULT_STRATEGY);
            z.next_in = (Bytef *)e->data, z.avail_in = n, z.next_out = out, z.avail_out = sizeof(out);
            deflate(&z, Z_FINISH);
            packed[i] = (uint32_t)z.total_out;
            deflateEnd(&z);
        }
        offsets[i] = (uint32_t)ftell(f);
        put32(f, 0x04034b50), put16(f, 20), put16(f, 0), put16(f, e->deflate ? 8 : 0), put32(f, 0);
        put32(f, crcs[i]), put32(f, packed[i]), put32(f, n), put16(f, (uint32_t)strlen(e->name)), put16(f, 0);
        fputs(e->name, f);
        fwrite(e->stream ? e->stream : e->deflate ? out : (uint8_t const *)e->data, 1, packed[i], f);
    }
    dir_at = (uint32_t)ftell(f);
    FOR_LOOP(i, count) {
        zipEntry_t const *e = &entries[i];
        put32(f, 0x02014b50), put16(f, 20), put16(f, 20), put16(f, 0), put16(f, e->deflate ? 8 : 0), put32(f, 0);
        put32(f, crcs[i]), put32(f, packed[i]), put32(f, (uint32_t)strlen(e->data)), put16(f, (uint32_t)strlen(e->name));
        put16(f, 0), put16(f, 0), put16(f, 0), put16(f, 0), put32(f, 0), put32(f, offsets[i]);
        fputs(e->name, f);
    }
    dir_end = (uint32_t)ftell(f);
    put32(f, 0x06054b50), put16(f, 0), put16(f, 0), put16(f, count), put16(f, count);
    put32(f, dir_end - dir_at), put32(f, dir_at), put16(f, 0);
    fclose(f);
}

TEST(update, release_versions_parse_and_order) {
    updVersion_t v, w;
    T_ASSERT(UPD_ParseVersion("0.2.10", &v));
    T_EQ(v.major, 0u); T_EQ(v.minor, 2u); T_EQ(v.patch, 10u);
    T_ASSERT(UPD_ParseVersion("0.10.0", &w));
    T_EQ(UPD_CompareVersions(v, w), -1); /* numbers, not text: 0.10.0 is newer than 0.2.10 */
    T_EQ(UPD_CompareVersions(w, v), 1);
    T_EQ(UPD_CompareVersions(v, v), 0);
    T_ASSERT(UPD_ParseVersion("1.0.0", &v) && UPD_CompareVersions(v, w) == 1);
    T_ASSERT(UPD_ParseVersion("0.2.10", &v) && UPD_ParseVersion("0.2.11", &w) && UPD_CompareVersions(v, w) == -1);
    cstring_t const bad[] = { "dev", "", "0.1", "v0.1.0", "0.1.0-4-gabc1234", "0.1.0.", "1..2", " 1.2.3", "+1.2.3",
                              "1.-2.3", "1.2.3.4", NULL };
    for (cstring_t const *b = bad; *b; b++) T_ASSERT(!UPD_ParseVersion(*b, &v));
    T_ASSERT(!UPD_ParseVersion(NULL, &v));
}

TEST(update, only_https_to_github_hosts) {
    T_ASSERT(UPD_UrlAllowed(UPD_MANIFEST_URL));
    T_ASSERT(UPD_UrlAllowed("https://github.com/saschb2b/open-work-work/releases/download/v0.2.0/a.zip"));
    T_ASSERT(UPD_UrlAllowed("https://release-assets.githubusercontent.com/github-production-release-asset/1/2?sp=r"));
    T_ASSERT(UPD_UrlAllowed("https://objects.githubusercontent.com/x"));
    T_ASSERT(UPD_UrlAllowed("https://GitHub.com/x"));
    cstring_t const bad[] = { "http://github.com/x", "https://github.com.evil.example/x", "https://evil.example/github.com",
                              "https://user@github.com/x", "https://github.com:8443/x", "https://github.com/a b",
                              "https://raw.githubusercontent.com/x", "ftp://github.com/x", "github.com/x", "", NULL };
    for (cstring_t const *b = bad; *b; b++) T_ASSERT(!UPD_UrlAllowed(*b));
}

TEST(update, manifest_picks_this_platforms_file) {
    updManifest_t m;
    char err[256] = "", url[UPD_URL_MAX];
    T_ASSERT(UPD_ParseManifest(manifest_json, strlen(manifest_json), "linux-x86_64", &m, err, sizeof(err)));
    T_EQ(m.version.minor, 2u);
    T_STREQ(m.tag, "v0.2.0");
    T_EQ(m.protocol, 28u);
    T_STREQ(m.name, "open-work-work-0.2.0-linux-x86_64.tar.gz");
    T_EQ(m.size, 61234567ull);
    T_EQ(m.sha256[0], 0xba); T_EQ(m.sha256[31], 0xad);
    UPD_AssetUrl(&m, url, sizeof(url));
    T_STREQ(url, "https://github.com/saschb2b/open-work-work/releases/download/v0.2.0/open-work-work-0.2.0-linux-x86_64.tar.gz");
    T_ASSERT(UPD_UrlAllowed(url));
    T_ASSERT(UPD_ParseManifest(manifest_json, strlen(manifest_json), "windows-x64", &m, err, sizeof(err)));
    T_STREQ(m.name, "open-work-work-0.2.0-windows-x64.zip");
    T_EQ(m.sha256[0], 0xe3);
    T_ASSERT(!UPD_ParseManifest(manifest_json, strlen(manifest_json), "macos-arm64", &m, err, sizeof(err)));
    T_ASSERT(strstr(err, "no file for macos-arm64") != NULL);
    T_ASSERT(!UPD_ParseManifest(manifest_json, strlen(manifest_json), NULL, &m, err, sizeof(err)));
#ifdef UPD_PLATFORM
    T_ASSERT(UPD_ParseManifest(manifest_json, strlen(manifest_json), UPD_PLATFORM, &m, err, sizeof(err)));
#endif
}

/* A copy run from the AppImage asks for the next AppImage; every other copy, a tarball one included, for its archive.
 * The keys share a prefix, so the archive's must not find the AppImage's. */
TEST(update, appimage_copy_asks_for_the_appimage) {
    updManifest_t m;
    char err[256] = "";
    T_ASSERT(UPD_ParseManifest(manifest_json, strlen(manifest_json), "linux-x86_64-appimage", &m, err, sizeof(err)));
    T_STREQ(m.name, "Open-Work-Work-0.2.0-x86_64.AppImage");
    T_EQ(m.sha256[0], 0x2c);
    T_ASSERT(UPD_ParseManifest(manifest_json, strlen(manifest_json), "linux-x86_64", &m, err, sizeof(err)));
    T_STREQ(m.name, "open-work-work-0.2.0-linux-x86_64.tar.gz");
#ifdef UPD_PLATFORM
    T_STREQ(UPD_PlatformKey(NULL), UPD_PLATFORM);
    T_STREQ(UPD_PlatformKey(""), UPD_PLATFORM);
#endif
#ifdef UPD_PLATFORM_APPIMAGE
    T_STREQ(UPD_PlatformKey("/home/deck/Games/Open-Work-Work-0.2.0-x86_64.AppImage"), "linux-x86_64-appimage");
#elif defined(UPD_PLATFORM)
    T_STREQ(UPD_PlatformKey("C:/Open-Work-Work-0.2.0-x86_64.AppImage"), UPD_PLATFORM); /* no AppImage outside Linux */
#endif
}

#ifndef _WIN32
/* The checked download takes the AppImage's place, executable; a failed rename leaves the old AppImage whole. */
TEST(update, appimage_download_takes_the_old_ones_place) {
    char err[256] = "";
    struct stat st;
    cstring_t const appimage = TEST_UPDATE_DIR "/Games/Open-Work-Work-0.2.0-x86_64.AppImage";
    cstring_t const part = TEST_UPDATE_DIR "/Games/Open-Work-Work-0.2.0-x86_64.AppImage.part";
    UPD_RemoveTree(TEST_UPDATE_DIR);
    put_file(appimage, "old AppImage");
    put_file(part, "new AppImage");
    chmod(part, 0644);
    T_ASSERT(UPD_ReplaceFile(part, appimage, err, sizeof(err)));
    T_ASSERT(file_is(appimage, "new AppImage"));
    T_ASSERT(!exists(part));
    T_ASSERT(!stat(appimage, &st) && (st.st_mode & 0111) == 0111);
    put_file(part, "newer AppImage");
    T_ASSERT(!UPD_ReplaceFile(part, TEST_UPDATE_DIR "/gone/Open-Work-Work-0.2.0-x86_64.AppImage", err, sizeof(err)));
    T_ASSERT(strstr(err, "cannot replace") != NULL);
    T_ASSERT(file_is(appimage, "new AppImage"));
    T_ASSERT(file_is(part, "newer AppImage"));
}
#endif

TEST(update, manifest_rejects_what_the_download_cannot_trust) {
    static struct { cstring_t json; cstring_t why; } const cases[] = {
        { "{\"tag\":\"v0.2.0\",\"protocol\":1,\"files\":{}}", "no release version" },
        { "{\"version\":\"0.2.0-rc1\",\"tag\":\"v0.2.0\",\"protocol\":1}", "no release version" },
        { "{\"version\":\"0.2.0\",\"tag\":\"v0.3.0\",\"protocol\":1}", "tag is not v0.2.0" },
        { "{\"version\":\"0.2.0\",\"tag\":\"v0.2.0\",\"files\":{}}", "no network protocol" },
        { "{\"version\":\"0.2.0\",\"tag\":\"v0.2.0\",\"protocol\":1,\"files\":{\"linux-x86_64\":"
          "{\"name\":\"../evil.tar.gz\",\"size\":1,\"sha256\":\"" "00000000000000000000000000000000"
          "00000000000000000000000000000000\"}}}", "no usable name" },
        { "{\"version\":\"0.2.0\",\"tag\":\"v0.2.0\",\"protocol\":1,\"files\":{\"linux-x86_64\":"
          "{\"name\":\"a.tar.gz\",\"size\":0,\"sha256\":\"00\"}}}", "no usable size" },
        { "{\"version\":\"0.2.0\",\"tag\":\"v0.2.0\",\"protocol\":1,\"files\":{\"linux-x86_64\":"
          "{\"name\":\"a.tar.gz\",\"size\":5,\"sha256\":\"xyz\"}}}", "no SHA-256" },
        /* a nested "version" is not the release's */
        { "{\"files\":{\"version\":\"9.9.9\"},\"tag\":\"v9.9.9\",\"protocol\":1}", "no release version" },
        { "{\"version\":\"0.2.0\"", "tag is not" },
        { "<html>Not Found</html>", "no release version" },
    };
    updManifest_t m;
    char err[256];
    FOR_LOOP(i, sizeof(cases) / sizeof(*cases)) {
        err[0] = '\0';
        T_ASSERT(!UPD_ParseManifest(cases[i].json, strlen(cases[i].json), "linux-x86_64", &m, err, sizeof(err)));
        T_ASSERT(strstr(err, cases[i].why) != NULL);
    }
    /* members in any order, unknown members skipped */
    cstring_t const shuffled = "{\"files\":{\"linux-x86_64\":{\"sha256\":\"e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca"
                               "495991b7852b855\",\"x\":[1,{\"y\":\"}\"}],\"size\":7,\"name\":\"a.tar.gz\"}},\"protocol\":3,"
                               "\"tag\":\"v1.0.0\",\"version\":\"1.0.0\"}";
    T_ASSERT(UPD_ParseManifest(shuffled, strlen(shuffled), "linux-x86_64", &m, err, sizeof(err)));
    T_EQ(m.size, 7ull);
    T_EQ(m.protocol, 3u);
}

/* The launcher's What's New: update.json's title and entries, with JSON's escapes decoded into UTF-8. */
TEST(update, news_reads_the_title_and_entries) {
    updNews_t news;
    char url[UPD_URL_MAX];
    T_ASSERT(UPD_ParseNews(manifest_json, strlen(manifest_json), &news));
    T_STREQ(news.tag, "v0.2.0");
    T_STREQ(news.title, "One file to start, on Windows, Linux and the Steam Deck");
    T_EQ(news.num_entries, 2u);
    T_STREQ(news.entries[0], "One download that starts the game, on Windows and Linux");
    T_STREQ(news.entries[1], "Windows finds Battle.net\xe2\x80\x99s Warcraft III (Legacy) by itself");
    UPD_NotesUrl(news.tag, url, sizeof(url));
    T_STREQ(url, "https://github.com/saschb2b/open-work-work/releases/tag/v0.2.0");

    cstring_t const escapes = "{\"tag\":\"v1.2.3\",\"title\":\"\\\"Quoted\\\" a\\\\b c\\/d\\ne\\tf \\u00e9 \\ud83d\\ude80\","
                              "\"entries\":[\"\",\"caf\xc3\xa9\" , \"x\"]}";
    T_ASSERT(UPD_ParseNews(escapes, strlen(escapes), &news));
    T_STREQ(news.title, "\"Quoted\" a\\b c/d e f \xc3\xa9 \xf0\x9f\x9a\x80");
    T_EQ(news.num_entries, 2u); /* an empty entry is not one */
    T_STREQ(news.entries[0], "caf\xc3\xa9");
    T_STREQ(news.entries[1], "x");

    /* a release before 0.3.0: its tag and no news text */
    cstring_t const old = "{\"version\":\"0.1.0\",\"tag\":\"v0.1.0\",\"protocol\":27,\"files\":{}}";
    T_ASSERT(UPD_ParseNews(old, strlen(old), &news));
    T_STREQ(news.tag, "v0.1.0");
    T_STREQ(news.title, "");
    T_EQ(news.num_entries, 0u);
}

/* More than fits: entries past UPD_NEWS_ENTRIES are dropped, and long text is cut between characters, never inside
 * one, whether the character came escaped or as raw UTF-8. */
TEST(update, news_keeps_what_fits_in_whole_characters) {
    static char json[8192];
    updNews_t news;
    size_t n = (size_t)snprintf(json, sizeof(json), "{\"tag\":\"v0.3.0\",\"title\":\"");
    FOR_LOOP(i, UPD_NEWS_TEXT) n += (size_t)snprintf(json + n, sizeof(json) - n, "\u00e9"); /* 2 bytes each */
    n += (size_t)snprintf(json + n, sizeof(json) - n, "\",\"entries\":[\"a");
    FOR_LOOP(i, UPD_NEWS_TEXT) n += (size_t)snprintf(json + n, sizeof(json) - n, "\xe2\x82\xac"); /* raw, 3 bytes */
    n += (size_t)snprintf(json + n, sizeof(json) - n, "\"");
    FOR_LOOP(i, UPD_NEWS_ENTRIES + 4) n += (size_t)snprintf(json + n, sizeof(json) - n, ",\"e%u\"", (unsigned)i);
    snprintf(json + n, sizeof(json) - n, "]}");
    T_ASSERT(UPD_ParseNews(json, strlen(json), &news));
    T_EQ(strlen(news.title), (size_t)(UPD_NEWS_TEXT - 2)); /* 95 whole characters of 2 bytes in 191 */
    T_EQ((uint8_t)news.title[0], 0xc3u);
    T_EQ(strlen(news.entries[0]), (size_t)(1 + (UPD_NEWS_TEXT - 2) / 3 * 3)); /* "a" and 63 whole characters */
    T_EQ((uint8_t)news.entries[0][strlen(news.entries[0]) - 1], 0xacu);
    T_EQ(news.num_entries, (uint32_t)UPD_NEWS_ENTRIES);
    T_EQ(news.total_entries, (uint32_t)(UPD_NEWS_ENTRIES + 5));
    T_STREQ(news.entries[UPD_NEWS_ENTRIES - 1], "e14");
}

/* News update.json breaks is not shown in part: the launcher says it could not be read. */
TEST(update, news_refuses_broken_text) {
    static cstring_t const cases[] = {
        "{\"title\":\"no tag\"}",
        "{\"tag\":\"0.3.0\"}",
        "{\"tag\":\"v0.3\"}",
        "{\"tag\":\"v0.3.0\",\"title\":3}",
        "{\"tag\":\"v0.3.0\",\"title\":\"bad \\x escape\"}",
        "{\"tag\":\"v0.3.0\",\"title\":\"raw\ttab\"}",
        "{\"tag\":\"v0.3.0\",\"title\":\"\\u00\"}",
        "{\"tag\":\"v0.3.0\",\"title\":\"\\u0000\"}",
        "{\"tag\":\"v0.3.0\",\"title\":\"lone \\udc00 half\"}",
        "{\"tag\":\"v0.3.0\",\"title\":\"high \\ud83d alone\"}",
        "{\"tag\":\"v0.3.0\",\"entries\":\"not a list\"}",
        "{\"tag\":\"v0.3.0\",\"entries\":[\"a\",2]}",
        "{\"tag\":\"v0.3.0\",\"entries\":[\"a\" \"b\"]}",
    };
    updNews_t news;
    FOR_LOOP(i, sizeof(cases) / sizeof(*cases)) {
        T_ASSERT(!UPD_ParseNews(cases[i], strlen(cases[i]), &news));
    }
}

TEST(update, sha256_known_answers) {
    static struct { cstring_t text; cstring_t digest; } const answers[] = {
        { "", "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855" },
        { "abc", "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad" },
        { "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq",
          "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1" },
    };
    updSha256_t s;
    uint8_t digest[32];
    char text[65];
    FOR_LOOP(i, sizeof(answers) / sizeof(*answers)) {
        UPD_Sha256Init(&s);
        UPD_Sha256Update(&s, answers[i].text, strlen(answers[i].text));
        UPD_Sha256Final(&s, digest);
        hex(digest, text);
        T_STREQ(text, answers[i].digest);
    }
    /* a million 'a's, fed in uneven pieces as a download arrives */
    static char chunk[997];
    memset(chunk, 'a', sizeof(chunk));
    UPD_Sha256Init(&s);
    for (uint32_t left = 1000000; left;) {
        uint32_t const n = left < sizeof(chunk) ? left : (uint32_t)sizeof(chunk);
        UPD_Sha256Update(&s, chunk, n), left -= n;
    }
    UPD_Sha256Final(&s, digest);
    hex(digest, text);
    T_STREQ(text, "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0");
}

TEST(update, downloaded_file_must_match_the_release) {
    updManifest_t m = { .size = 3 };
    char err[256];
    UPD_RemoveTree(TEST_UPDATE_DIR);
    put_file(TEST_UPDATE_DIR "/abc.tar.gz", "abc");
    strlcpy(m.name, "abc.tar.gz", sizeof(m.name));
    T_ASSERT(!UPD_VerifyFile(TEST_UPDATE_DIR "/abc.tar.gz", &m, err, sizeof(err)));
    T_ASSERT(strstr(err, "SHA-256") != NULL);
    char const hex[] = "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad";
    for (int i = 0; i < 32; i++) {
        unsigned byte;
        sscanf(hex + 2 * i, "%2x", &byte);
        m.sha256[i] = (uint8_t)byte;
    }
    T_ASSERT(UPD_VerifyFile(TEST_UPDATE_DIR "/abc.tar.gz", &m, err, sizeof(err)));
    m.size = 4;
    T_ASSERT(!UPD_VerifyFile(TEST_UPDATE_DIR "/abc.tar.gz", &m, err, sizeof(err)));
    T_ASSERT(strstr(err, "3 bytes, the release says 4") != NULL);
    T_ASSERT(!UPD_VerifyFile(TEST_UPDATE_DIR "/missing.tar.gz", &m, err, sizeof(err)));
}

TEST(update, archive_entries_stay_in_the_release_folders) {
    char out[MAX_PATHLEN];
    T_ASSERT(UPD_SafeEntry("bin/openwarcraft3", out, sizeof(out))); T_STREQ(out, "bin/openwarcraft3");
    T_ASSERT(UPD_SafeEntry("./share/warcraft-3/config.cfg", out, sizeof(out))); T_STREQ(out, "share/warcraft-3/config.cfg");
    T_ASSERT(UPD_SafeEntry("lib\\libgame.so", out, sizeof(out))); T_STREQ(out, "lib/libgame.so");
    T_ASSERT(UPD_SafeEntry("openwarcraft3.exe", out, sizeof(out)));
    T_ASSERT(UPD_SafeEntry("SDL2.DLL", out, sizeof(out)));
    T_ASSERT(UPD_SafeEntry("licenses/ffmpeg/libavcodec60/copyright", out, sizeof(out)));
    cstring_t const bad[] = { "../evil", "bin/../../evil", "/etc/passwd", "\\evil", "C:/Windows/evil.dll", "War3.mpq",
                              "War3x.mpq", "Maps/Download/x.w3x", "data/War3.mpq", "saves/a.w3z", "config.cfg", "bin",
                              ".oww-update/ready", "", "./", "share/a\nb",
                              ".wc3-sc2api-build-config", /* a build stamp the 0.1.0 Windows zip carried */ NULL };
    for (cstring_t const *b = bad; *b; b++) T_ASSERT(!UPD_SafeEntry(*b, out, sizeof(out)));
    T_ASSERT(!UPD_SafeEntry("bin/openwarcraft3", out, 8)); /* does not fit */
}

TEST(update, tar_gz_unpacks_files_and_modes) {
    char err[256] = "";
    struct stat st;
    UPD_RemoveTree(TEST_UPDATE_DIR);
    put_file(TEST_UPDATE_DIR "/keep", "");
    gzFile gz = gzopen(TEST_UPDATE_DIR "/r.tar.gz", "wb");
    tar_entry(gz, "./", '5', NULL, 0755);
    tar_entry(gz, "./bin/openwarcraft3", '0', "new exe", 0755);
    tar_entry(gz, "./share/warcraft-3/config.cfg", '0', "seta name Player\n", 0644);
    tar_end(gz);
    T_ASSERT(UPD_Extract(TEST_UPDATE_DIR "/r.tar.gz", TEST_UPDATE_DIR "/out", err, sizeof(err)));
    T_ASSERT(file_is(TEST_UPDATE_DIR "/out/bin/openwarcraft3", "new exe"));
    T_ASSERT(file_is(TEST_UPDATE_DIR "/out/share/warcraft-3/config.cfg", "seta name Player\n"));
    T_ASSERT(!stat(TEST_UPDATE_DIR "/out/bin/openwarcraft3", &st) && (st.st_mode & 0100));
    T_ASSERT(!stat(TEST_UPDATE_DIR "/out/share/warcraft-3/config.cfg", &st) && !(st.st_mode & 0100));

    gz = gzopen(TEST_UPDATE_DIR "/evil.tar.gz", "wb");
    tar_entry(gz, "bin/openwarcraft3", '0', "x", 0755);
    tar_entry(gz, "War3.mpq", '0', "not a game archive", 0644);
    tar_end(gz);
    T_ASSERT(!UPD_Extract(TEST_UPDATE_DIR "/evil.tar.gz", TEST_UPDATE_DIR "/evil", err, sizeof(err)));
    T_ASSERT(strstr(err, "War3.mpq, which no release has") != NULL);
    T_ASSERT(!exists(TEST_UPDATE_DIR "/evil/War3.mpq"));

    gz = gzopen(TEST_UPDATE_DIR "/link.tar.gz", "wb");
    tar_entry(gz, "lib/libz.so", '2', NULL, 0777);
    tar_end(gz);
    T_ASSERT(!UPD_Extract(TEST_UPDATE_DIR "/link.tar.gz", TEST_UPDATE_DIR "/link", err, sizeof(err)));
    T_ASSERT(strstr(err, "not a plain file") != NULL);
    put_file(TEST_UPDATE_DIR "/junk.tar.gz", "this is not gzip");
    T_ASSERT(!UPD_Extract(TEST_UPDATE_DIR "/junk.tar.gz", TEST_UPDATE_DIR "/junk", err, sizeof(err)));
    T_ASSERT(!UPD_Extract(TEST_UPDATE_DIR "/r.tar.bz2", TEST_UPDATE_DIR "/x", err, sizeof(err)));
}

TEST(update, zip_unpacks_stored_and_deflated_entries) {
    char err[256] = "";
    static char big[3000];
    FOR_LOOP(i, sizeof(big) - 1) big[i] = (char)('a' + i % 7);
    zipEntry_t const entries[] = {
        { "share/", "", false },
        { "openwarcraft3.exe", "MZ new exe", false },
        { "share/warcraft-3/config.cfg", big, true },
        { "SDL2.dll", "dll dll dll dll dll dll", true },
    };
    UPD_RemoveTree(TEST_UPDATE_DIR);
    put_file(TEST_UPDATE_DIR "/keep", "");
    zip_write(TEST_UPDATE_DIR "/w.zip", entries, 4, false);
    T_ASSERT(UPD_Extract(TEST_UPDATE_DIR "/w.zip", TEST_UPDATE_DIR "/out", err, sizeof(err)));
    T_ASSERT(file_is(TEST_UPDATE_DIR "/out/openwarcraft3.exe", "MZ new exe"));
    T_ASSERT(file_is(TEST_UPDATE_DIR "/out/SDL2.dll", "dll dll dll dll dll dll"));
    FILE *f = fopen(TEST_UPDATE_DIR "/out/share/warcraft-3/config.cfg", "rb");
    static char back[4000];
    size_t const n = f ? fread(back, 1, sizeof(back), f) : 0;
    if (f) fclose(f);
    T_EQ(n, strlen(big));
    T_ASSERT(!memcmp(back, big, strlen(big)));

    zip_write(TEST_UPDATE_DIR "/crc.zip", entries, 4, true);
    T_ASSERT(!UPD_Extract(TEST_UPDATE_DIR "/crc.zip", TEST_UPDATE_DIR "/crc", err, sizeof(err)));
    T_ASSERT(strstr(err, "cannot unpack SDL2.dll") != NULL);
    zipEntry_t const evil[] = { { "openwarcraft3.exe", "x", false }, { "..\\evil.dll", "x", false } };
    zip_write(TEST_UPDATE_DIR "/evil.zip", evil, 2, false);
    T_ASSERT(!UPD_Extract(TEST_UPDATE_DIR "/evil.zip", TEST_UPDATE_DIR "/evil", err, sizeof(err)));
    T_ASSERT(strstr(err, "which no release has") != NULL);
    put_file(TEST_UPDATE_DIR "/junk.zip", "PK but not really");
    T_ASSERT(!UPD_Extract(TEST_UPDATE_DIR "/junk.zip", TEST_UPDATE_DIR "/junk", err, sizeof(err)));
}

/* One fixed Huffman block of eight-bit 'a' literals. The three header bits leave the first read one byte
 * short of a full output buffer. The second read fills it exactly, before the end code in the third read. */
TEST(update, zip_refills_input_when_both_buffers_end_together) {
    enum { bytes = 2 * 65536 };
    static char data[bytes + 1], back[bytes + 1];
    static uint8_t stream[bytes + 2];
    zipEntry_t entry = { .name = "share/release.jpg", .data = data, .deflate = true,
                         .stream = stream, .length = sizeof(stream) };
    char err[256] = "";

    memset(data, 'a', bytes);
    stream[0] = 0x4b;
    memset(stream + 1, 0x4c, bytes - 1);
    stream[bytes] = 0x04; /* last three literal bits, then seven zero bits for end of block */
    UPD_RemoveTree(TEST_UPDATE_DIR);
    put_file(TEST_UPDATE_DIR "/keep", "");
    zip_write(TEST_UPDATE_DIR "/boundary.zip", &entry, 1, false);
    T_ASSERT(UPD_Extract(TEST_UPDATE_DIR "/boundary.zip", TEST_UPDATE_DIR "/out", err, sizeof(err)));
    FILE *f = fopen(TEST_UPDATE_DIR "/out/share/release.jpg", "rb");
    T_NOT_NULL(f);
    if (f) {
        T_EQ(fread(back, 1, sizeof(back), f), (size_t)bytes);
        T_ASSERT(!memcmp(back, data, bytes));
        fclose(f);
    }
    entry.length--; /* a truncated end code must still fail, even after producing all the expected bytes */
    zip_write(TEST_UPDATE_DIR "/truncated.zip", &entry, 1, false);
    T_ASSERT(!UPD_Extract(TEST_UPDATE_DIR "/truncated.zip", TEST_UPDATE_DIR "/out", err, sizeof(err)));
    T_ASSERT(strstr(err, "cannot unpack share/release.jpg") != NULL);
}

#ifdef UPD_EXE_REL
/* A made-up install: the release's own files plus Warcraft III's, a downloaded map and the user's config. */
static void make_install(cstring_t root) {
    char path[MAX_PATHLEN];
    static struct { cstring_t rel, text; } const files[] = {
        { "bin/openwarcraft3", "old exe" },
        { "lib/libgame.so", "old game" },
        { "share/warcraft-3/config.cfg", "old defaults" },
        { "War3.mpq", "the player's Warcraft III" },
        { "Maps/Download/(2)Friends.w3x", "a LAN map" },
        { "home/warcraft-3/config.cfg", "seta name Grunt" },
    };
    UPD_RemoveTree(root);
    FOR_LOOP(i, sizeof(files) / sizeof(*files)) {
        snprintf(path, sizeof(path), "%s/%s", root, files[i].rel);
        put_file(path, files[i].text);
    }
}

static void make_release(cstring_t archive, cstring_t extra) {
    gzFile gz = gzopen(archive, "wb");
    tar_entry(gz, "./bin/openwarcraft3", '0', "new exe", 0755);
    tar_entry(gz, "./lib/libgame.so", '0', "new game", 0644);
    tar_entry(gz, "./lib/libnew.so", '0', "new library", 0644);
    tar_entry(gz, "./share/warcraft-3/config.cfg", '0', "new defaults", 0644);
    if (extra) tar_entry(gz, extra, '0', "extra", 0644);
    tar_end(gz);
}

#define TEST_ROOT TEST_UPDATE_DIR "/install"

TEST(update, staged_release_replaces_only_the_releases_files) {
    char err[256] = "";
    make_install(TEST_ROOT);
    make_release(TEST_UPDATE_DIR "/r.tar.gz", NULL);
    T_EQ(UPD_ApplyStaged(TEST_ROOT, "0.1.0", err, sizeof(err)), UPD_APPLY_NONE); /* nothing staged yet */
    T_ASSERT(UPD_Stage(TEST_ROOT, TEST_UPDATE_DIR "/r.tar.gz", "0.2.0", err, sizeof(err)));
    T_ASSERT(file_is(TEST_ROOT "/.oww-update/ready", "0.2.0\n"));
    T_ASSERT(file_is(TEST_ROOT "/bin/openwarcraft3", "old exe")); /* staging changes nothing yet */
    T_EQ(UPD_ApplyStaged(TEST_ROOT, "dev", err, sizeof(err)), UPD_APPLY_NONE); /* a dev build never applies */
    T_EQ(UPD_ApplyStaged(TEST_ROOT, "0.1.0", err, sizeof(err)), UPD_APPLY_DONE);
    T_ASSERT(file_is(TEST_ROOT "/bin/openwarcraft3", "new exe"));
    T_ASSERT(file_is(TEST_ROOT "/lib/libgame.so", "new game"));
    T_ASSERT(file_is(TEST_ROOT "/lib/libnew.so", "new library"));
    T_ASSERT(file_is(TEST_ROOT "/share/warcraft-3/config.cfg", "new defaults"));
    T_ASSERT(file_is(TEST_ROOT "/War3.mpq", "the player's Warcraft III"));
    T_ASSERT(file_is(TEST_ROOT "/Maps/Download/(2)Friends.w3x", "a LAN map"));
    T_ASSERT(file_is(TEST_ROOT "/home/warcraft-3/config.cfg", "seta name Grunt"));
    T_ASSERT(file_is(TEST_ROOT "/.oww-update/old/bin/openwarcraft3", "old exe"));
    T_ASSERT(!exists(TEST_ROOT "/.oww-update/ready"));
    T_ASSERT(!exists(TEST_ROOT "/.oww-update/staged"));
    T_EQ(UPD_ApplyStaged(TEST_ROOT, "0.2.0", err, sizeof(err)), UPD_APPLY_NONE);
}

TEST(update, staged_release_not_newer_is_discarded) {
    char err[256] = "";
    make_install(TEST_ROOT);
    make_release(TEST_UPDATE_DIR "/r.tar.gz", NULL);
    T_ASSERT(UPD_Stage(TEST_ROOT, TEST_UPDATE_DIR "/r.tar.gz", "0.2.0", err, sizeof(err)));
    T_EQ(UPD_ApplyStaged(TEST_ROOT, "0.2.0", err, sizeof(err)), UPD_APPLY_DISCARDED);
    T_ASSERT(file_is(TEST_ROOT "/bin/openwarcraft3", "old exe"));
    T_ASSERT(!exists(TEST_ROOT "/.oww-update/staged"));
    T_ASSERT(!exists(TEST_ROOT "/.oww-update/ready"));
}

TEST(update, failed_apply_puts_everything_back) {
    char err[256] = "";
    make_install(TEST_ROOT);
    make_release(TEST_UPDATE_DIR "/r.tar.gz", "./share/warcraft-3/zz/blocked");
    T_ASSERT(UPD_Stage(TEST_ROOT, TEST_UPDATE_DIR "/r.tar.gz", "0.2.0", err, sizeof(err)));
    /* the release has a folder where the install has a file, so one move fails whichever files went in before it */
    put_file(TEST_ROOT "/share/warcraft-3/zz", "a file where the release has a folder");
    T_EQ(UPD_ApplyStaged(TEST_ROOT, "0.1.0", err, sizeof(err)), UPD_APPLY_FAILED);
    T_ASSERT(strstr(err, "cannot replace share/warcraft-3/zz/blocked") != NULL);
    T_ASSERT(file_is(TEST_ROOT "/bin/openwarcraft3", "old exe"));
    T_ASSERT(file_is(TEST_ROOT "/lib/libgame.so", "old game"));
    T_ASSERT(file_is(TEST_ROOT "/share/warcraft-3/config.cfg", "old defaults"));
    T_ASSERT(!exists(TEST_ROOT "/lib/libnew.so"));
    T_ASSERT(file_is(TEST_ROOT "/.oww-update/staged/bin/openwarcraft3", "new exe")); /* kept for the next start */
    T_ASSERT(exists(TEST_ROOT "/.oww-update/ready"));
}

TEST(update, stage_refuses_a_release_without_the_executable_or_with_foreign_files) {
    char err[256] = "";
    make_install(TEST_ROOT);
    gzFile gz = gzopen(TEST_UPDATE_DIR "/noexe.tar.gz", "wb");
    tar_entry(gz, "lib/libgame.so", '0', "x", 0644);
    tar_end(gz);
    T_ASSERT(!UPD_Stage(TEST_ROOT, TEST_UPDATE_DIR "/noexe.tar.gz", "0.2.0", err, sizeof(err)));
    T_ASSERT(strstr(err, "has no " UPD_EXE_REL) != NULL);
    T_ASSERT(!exists(TEST_ROOT "/.oww-update/ready"));
    make_release(TEST_UPDATE_DIR "/r.tar.gz", "War3.mpq");
    T_ASSERT(!UPD_Stage(TEST_ROOT, TEST_UPDATE_DIR "/r.tar.gz", "0.2.0", err, sizeof(err)));
    T_ASSERT(!exists(TEST_ROOT "/.oww-update/staged"));
    T_ASSERT(file_is(TEST_ROOT "/War3.mpq", "the player's Warcraft III"));
}
#endif
