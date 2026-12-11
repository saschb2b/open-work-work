/*
 * update.h — the game's own updater, its parts without network or UI (docs/updates.md).
 *
 * common/update.c reads release versions and the release's update.json, picks this platform's file, hashes it with
 * SHA-256 and says which hosts a download may touch. common/update_apply.c unpacks a downloaded release into the
 * install's .oww-update/staged folder and, at the next start, moves it over the install. client/cl_update.c drives
 * them on a thread through client/cl_http.c; common/main.c applies a staged release before anything is loaded.
 */
#ifndef update_h
#define update_h

#include "shared.h"
#include "sha.h"

#ifndef BZ_VERSION
#define BZ_VERSION "dev" /* the Makefile's OWW_VERSION: X.Y.Z at a release tag, else dev */
#endif

#define UPD_REPO "saschb2b/open-work-work"
#define UPD_RELEASES "https://github.com/" UPD_REPO "/releases"
/* /latest/download/ is GitHub's redirect to the newest non-draft, non-prerelease release's file: no API call,
 * so no 60-requests-an-hour limit. */
#define UPD_MANIFEST_URL UPD_RELEASES "/latest/download/update.json"
#define UPD_DIR ".oww-update" /* in the install root: the download, staged/, old/ and the cached update.json */
#define UPD_URL_MAX 4096 // bytes; GitHub's signed release-asset redirects run past 1500 characters
#define UPD_MANIFEST_MAX 65536 // bytes; update.json is about 600 bytes, so a larger answer is not ours
#define UPD_ASSET_MAX (1024ull * 1024 * 1024) // bytes; a release archive is ~60 MB, 1 GiB rejects garbage sizes
#define UPD_NEWS_ENTRIES 16 // entries kept from update.json; 0.2.0's notes have 11, the launcher shows what fits
#define UPD_NEWS_TEXT 192 // bytes of UTF-8 per title or entry; 0.2.0's longest line, its title, has 55

/* The release file this build downloads and the executable's place inside it (and so inside the install). The
 * Linux archive is what the Steam Deck runs; platforms without a key here never look for updates. */
#if defined(_WIN32) && (defined(__x86_64__) || defined(_M_X64))
#define UPD_PLATFORM "windows-x64"
#define UPD_EXE_REL "openwarcraft3.exe"
#elif defined(__linux__) && defined(__x86_64__) && !defined(__ANDROID__)
#define UPD_PLATFORM "linux-x86_64"
#define UPD_EXE_REL "bin/openwarcraft3"
/* A copy run from the AppImage downloads the next AppImage and puts it in the old one's place: its own folder is the
 * AppImage's read-only mount. The tarball's key above stays for copies unpacked from it. */
#define UPD_PLATFORM_APPIMAGE "linux-x86_64-appimage"
#endif
#ifdef UPD_PLATFORM
#define UPD_PLATFORM_KEY UPD_PLATFORM
#else
#define UPD_PLATFORM_KEY NULL /* UPD_ParseManifest then says this platform has no release file */
#endif

/* A release version, X.Y.Z from the tag vX.Y.Z; dev builds have none. */
typedef struct {
    uint32_t major, minor, patch;
} updVersion_t;

/* update.json as client/cl_update.c uses it: the newest release and this platform's file in it. Written by
 * tools/update_manifest.py in the release workflow. */
typedef struct {
    updVersion_t version;
    char tag[32];       /* vX.Y.Z, the release's tag; the download address is built from it */
    uint32_t protocol;  /* the release's BZ_PROTOCOL_VERSION: LAN games need it equal */
    char name[128];     /* this platform's file on the release */
    uint64_t size;      /* its size in bytes */
    uint8_t sha256[32]; /* its SHA-256 */
} updManifest_t;

/* The newest release's news as the launcher's What's New shows it (client/cl_launcher.c): update.json's title and
 * entries, which tools/update_manifest.py takes from the release's players' notes (docs/releases/<tag>.md). Plain
 * UTF-8 text. */
typedef struct {
    char tag[32];                                  /* vX.Y.Z; the release notes' address is built from it */
    char title[UPD_NEWS_TEXT];                     /* the release's one-line summary; may be empty */
    char entries[UPD_NEWS_ENTRIES][UPD_NEWS_TEXT]; /* its entries' headings, in the notes' order */
    uint32_t num_entries;
    uint32_t total_entries;                        /* full non-empty entry count, including those past UPD_NEWS_ENTRIES */
} updNews_t;

/* Incremental SHA-256 (FIPS 180-4), fed as a download comes in: the SHA family's shared stream (common/sha.h). */
typedef shaState_t updSha256_t;

/* What UPD_ApplyStaged found at the start. */
typedef enum {
    UPD_APPLY_NONE,      /* nothing staged */
    UPD_APPLY_DONE,      /* the staged release replaced the install: start it */
    UPD_APPLY_DISCARDED, /* staged but not newer than this build: removed */
    UPD_APPLY_FAILED,    /* moved back as it was; err says why */
} updApply_t;

bool UPD_ParseVersion(cstring_t text, updVersion_t *out);
int UPD_CompareVersions(updVersion_t a, updVersion_t b);
bool UPD_UrlHostIn(cstring_t url, cstring_t const *hosts, uint32_t count);
bool UPD_UrlAllowed(cstring_t url);
bool UPD_ParseManifest(char const *json, size_t len, cstring_t platform, updManifest_t *out, string_t err, size_t errsz);
cstring_t UPD_PlatformKey(cstring_t appimage);
void UPD_AssetUrl(updManifest_t const *manifest, string_t out, size_t size);
bool UPD_ParseNews(char const *json, size_t len, updNews_t *out);
void UPD_NotesUrl(cstring_t tag, string_t out, size_t size);
bool UPD_LauncherManaged(void);
void UPD_Sha256Init(updSha256_t *s);
void UPD_Sha256Update(updSha256_t *s, void const *data, size_t size);
void UPD_Sha256Final(updSha256_t *s, uint8_t out[32]);
bool UPD_Sha256File(cstring_t path, uint8_t out[32], uint64_t *size);
bool UPD_VerifyFile(cstring_t path, updManifest_t const *manifest, string_t err, size_t errsz);

bool UPD_SafeEntry(cstring_t name, string_t out, size_t size);
bool UPD_Extract(cstring_t archive, cstring_t dest, string_t err, size_t errsz);
bool UPD_Stage(cstring_t root, cstring_t archive, cstring_t version, string_t err, size_t errsz);
updApply_t UPD_ApplyStaged(cstring_t root, cstring_t running, string_t err, size_t errsz);
bool UPD_ReplaceFile(cstring_t part, cstring_t target, string_t err, size_t errsz);
void UPD_RemoveTree(cstring_t path);

#endif
