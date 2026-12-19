/*
 * test_mapsite.c — the map browser (docs/map-browser.md): epicwar.com's search and map pages as recorded in
 * tests/resources/mapsite/ (no test reaches the network), the addresses and hosts it may use, the folder and file a
 * download is stored as, the download index with its duplicate checks, and a download through client/cl_mapsite.c
 * with the feed folder standing in for the site.
 */
#include "test.h"
#include "common.h"
#include "mapsite.h"
#include "update.h"
#include "client/cl_http.h"
#include "client/cl_mapsite.h"

#include <SDL2/SDL.h>
#include <stdlib.h>
#include <sys/stat.h>

#define TEST_MAPSITE_RES "tests/resources/mapsite/" // recorded pages, trimmed to the markup around each value
#define TEST_MAPSITE_DIR "build/tests/mapsite" // scratch folder below the repository's build tree
#define TEST_MAPSITE_BIG "130.00 MB" // the size the feed's pages state; past the old 128 MiB limit
#define TEST_MAPSITE_WAIT_MS 60000 // milliseconds the browser's thread gets for a search or a download

/* What client/cl_mapsite.c needs of the engine: its console commands, which the test runs by name; the user folder;
 * no network. */
static struct {
    struct {
        cstring_t name;
        xcommand_t func;
    } cmds[8];
    uint32_t ncmds;
    char line[256], args[256];
    cstring_t argv[16];
    int argc;
    PATHSTR home;
} engine;

/* A recorded page, NUL-terminated as the HTTP layer hands it over. */
static char *read_page(cstring_t name, size_t *len) {
    char path[MAX_PATHLEN];
    FILE *f;
    char *buf = NULL;
    snprintf(path, sizeof(path), TEST_MAPSITE_RES "%s", name);
    if (!(f = fopen(path, "rb"))) return NULL;
    fseek(f, 0, SEEK_END);
    long const size = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (size > 0 && (buf = malloc((size_t)size + 1))) {
        *len = fread(buf, 1, (size_t)size, f);
        buf[*len] = '\0';
    }
    fclose(f);
    return buf;
}

static void put_bytes(cstring_t path, cstring_t text) {
    FILE *f;
    mkdir("build/tests", 0755), mkdir(TEST_MAPSITE_DIR, 0755);
    T_NOT_NULL(f = fopen(path, "wb"));
    if (f) fputs(text, f), fclose(f);
}

static void sha_of(cstring_t text, uint8_t out[32]) {
    updSha256_t s;
    UPD_Sha256Init(&s), UPD_Sha256Update(&s, text, strlen(text)), UPD_Sha256Final(&s, out);
}

TEST(mapsite, search_page_rows_and_pager) {
    size_t len = 0;
    char *html = read_page("search-footmen.html", &len);
    mapSitePage_t *page = calloc(1, sizeof(*page));
    T_NOT_NULL(html);
    T_ASSERT(MS_ParseSearch(html, len, page));
    T_EQ(page->count, 3u);
    T_EQ(page->page, 1u);
    T_EQ(page->pages, 152u);
    mapSiteMap_t const *m = &page->rows[0];
    T_EQ(m->id, 358240u);
    T_STREQ(m->name, "Footmen Frenzy Forever 7.18");
    T_STREQ(m->author, "Theo");
    T_EQ(m->players, 15u);
    T_STREQ(m->file, "FootmenFrenzyForever-v7.18.w3x");
    T_STREQ(m->size, "82.92 MB");
    T_ASSERT(m->bytes > 86000000ull && m->bytes < 87000000ull);
    T_STREQ(m->category, "Hero Defense");
    T_STREQ(m->date, "30 Nov 2026");
    T_EQ(m->downloads, 57u);
    /* the link keeps its token, with &amp; decoded */
    T_ASSERT(!strncmp(m->url, "https://www.epicwar.com/maps/358240/download/?token=0f1e", 55));
    T_ASSERT(strstr(m->url, "&time=") != NULL);
    T_ASSERT(MS_UrlAllowed(m->url));
    T_ASSERT(!m->detailed);
    T_ASSERT(strstr(m->image, "https://fr-par-1.linodeobjects.com/epicwar/mapimages/1433/358240.jpg?X-Amz-") == m->image);
    T_ASSERT(strstr(m->image, "&amp;") == NULL && strstr(m->image, "&X-Amz-Date=") != NULL);
    T_ASSERT(MS_UrlAllowed(m->image));
    T_EQ(page->rows[1].id, 358239u);
    T_STREQ(page->rows[2].name, "Footmen Frenzy: Free For All 7.18");
    free(page), free(html);
}

TEST(mapsite, empty_search_and_foreign_pages) {
    size_t len = 0;
    char *html = read_page("search-empty.html", &len);
    mapSitePage_t *page = calloc(1, sizeof(*page));
    T_ASSERT(MS_ParseSearch(html, len, page));
    T_EQ(page->count, 0u);
    T_EQ(page->pages, 0u);
    /* a captive portal or an error page is no search page */
    static char const other[] = "<html><body>Please log in to the hotel network</body></html>";
    T_ASSERT(!MS_ParseSearch(other, sizeof(other) - 1, page));
    free(page), free(html);
}

TEST(mapsite, map_page_details) {
    size_t len = 0;
    char *html = read_page("map-354818.html", &len);
    mapSiteMap_t *m = calloc(1, sizeof(*m));
    m->id = 354818;
    T_ASSERT(MS_ParseMap(html, len, m));
    T_ASSERT(m->detailed);
    T_STREQ(m->name, "DotA v7.07b1 Allstars");
    T_STREQ(m->author, "DracoL1ch");
    T_EQ(m->players, 10u);
    T_STREQ(m->file, "DotA_Allstars_7.07b1.w3x");
    T_STREQ(m->version, "1.19 - 1.21b");
    T_EQ(m->tileset, 'C');
    T_EQ(m->width, 120u);
    T_EQ(m->height, 124u);
    T_STREQ(m->suggested, "10");
    T_STREQ(m->size, "7.78 MB");
    T_STREQ(m->date, "31 Jul 2026");
    T_EQ(m->downloads, 4120u);
    T_ASSERT(m->newer);
    T_ASSERT(!strncmp(m->desc, "Choose from 115 unique heroes", 29));
    T_ASSERT(strstr(m->desc, "'dota707a4files.mpq'") != NULL); /* &#x27; */
    T_ASSERT(strchr(m->desc, '\n') != NULL);                    /* its line breaks stay */
    T_ASSERT(!strncmp(m->url, "https://www.epicwar.com/maps/354818/download/?token=", 51));
    T_ASSERT(strstr(m->image, "https://fr-par-1.linodeobjects.com/epicwar/mapimages/1420/354818.jpg?") == m->image);
    free(m), free(html);
}

TEST(mapsite, addresses_and_hosts) {
    char url[MS_URL_MAX];
    mapSiteQuery_t q = { .text = "footmen frenzy" };
    MS_SearchUrl(&q, 1, url, sizeof(url));
    T_STREQ(url, "https://www.epicwar.com/maps/?n=footmen+frenzy");
    q = (mapSiteQuery_t){ .text = "footmen" };
    MS_SearchUrl(&q, 2, url, sizeof(url));
    T_STREQ(url, "https://www.epicwar.com/maps/?n=footmen&page=2");
    q = (mapSiteQuery_t){ 0 };
    MS_SearchUrl(&q, 1, url, sizeof(url));
    T_STREQ(url, "https://www.epicwar.com/maps/");
    MS_SearchUrl(NULL, 3, url, sizeof(url));
    T_STREQ(url, "https://www.epicwar.com/maps/?page=3");
    q = (mapSiteQuery_t){ .text = "a&b/\xc3\xbc" };
    MS_SearchUrl(&q, 1, url, sizeof(url));
    T_STREQ(url, "https://www.epicwar.com/maps/?n=a%26b%2F%C3%BC");
    /* sort and players as the site's own form sends them */
    q = (mapSiteQuery_t){ .text = "castle", .sort = MS_SORT_DOWNLOADS, .players = 8 };
    MS_SearchUrl(&q, 2, url, sizeof(url));
    T_STREQ(url, "https://www.epicwar.com/maps/?n=castle&sort=downloads&order=desc&pf=1&p=8&page=2");
    q = (mapSiteQuery_t){ .sort = MS_SORT_RATING };
    MS_SearchUrl(&q, 1, url, sizeof(url));
    T_STREQ(url, "https://www.epicwar.com/maps/?sort=rating&order=desc");
    q = (mapSiteQuery_t){ .sort = MS_SORT_COUNT, .players = 2 }; /* an unknown order is the site's default */
    MS_SearchUrl(&q, 1, url, sizeof(url));
    T_STREQ(url, "https://www.epicwar.com/maps/?pf=1&p=2");
    MS_MapUrl(354818, url, sizeof(url));
    T_STREQ(url, "https://www.epicwar.com/maps/354818/");
    T_ASSERT(MS_UrlAllowed("https://www.epicwar.com/maps/"));
    T_ASSERT(MS_UrlAllowed("https://fr-par-1.linodeobjects.com/epicwar/maps/1433/358240?x=1"));
    T_ASSERT(!MS_UrlAllowed("http://www.epicwar.com/maps/"));
    T_ASSERT(!MS_UrlAllowed("https://www.epicwar.com.example.com/maps/"));
    T_ASSERT(!MS_UrlAllowed("https://user@www.epicwar.com/maps/"));
    T_ASSERT(!MS_UrlAllowed("https://www.epicwar.com:8443/maps/"));
    T_ASSERT(!MS_UrlAllowed("https://github.com/saschb2b/open-work-work"));
    T_ASSERT(UPD_UrlAllowed("https://github.com/saschb2b/open-work-work/releases")); /* the updater's list is its own */
    T_ASSERT(!UPD_UrlAllowed("https://www.epicwar.com/maps/"));
}

TEST(mapsite, sizes) {
    T_EQ(MS_ParseSize("512 KB"), 524288ull);
    T_EQ(MS_ParseSize("1.5 GB"), 1610612736ull);
    T_EQ(MS_ParseSize("7.78 MB"), 8157921ull);
    T_EQ(MS_ParseSize("many"), 0ull);
    T_EQ(MS_ParseSize(NULL), 0ull);
}

TEST(mapsite, folder_names) {
    char out[MS_FOLDER_MAX + 16];
    MS_FolderName("Footmen Frenzy Forever 7.18", 1, out, sizeof(out));
    T_STREQ(out, "Footmen Frenzy Forever");
    MS_FolderName("Castle Fight v1.14b", 1, out, sizeof(out));
    T_STREQ(out, "Castle Fight");
    MS_FolderName("Footmen Frenzy 2", 1, out, sizeof(out));
    T_STREQ(out, "Footmen Frenzy 2"); /* a bare number is part of the name */
    MS_FolderName("DotA v7.07b1 Allstars", 1, out, sizeof(out));
    T_STREQ(out, "DotA v7.07b1 Allstars");
    MS_FolderName("|cffff0000Red|r Map: The *Best*?", 1, out, sizeof(out));
    T_STREQ(out, "Red Map The Best");
    MS_FolderName("\xd0\x92\xd0\xbe\xd0\xb9\xd0\xbd\xd0\xb0", 77, out, sizeof(out)); /* Cyrillic only */
    T_STREQ(out, "Map 77");
    MS_FolderName("..hidden.. ", 1, out, sizeof(out));
    T_STREQ(out, "hidden");
    MS_FolderName("CON", 1, out, sizeof(out));
    T_STREQ(out, "_CON");
    MS_FolderName("A Very Long Map Name That Goes On And On Beyond Any Folder Limit", 1, out, sizeof(out));
    T_STREQ(out, "A Very Long Map Name That Goes On And On Beyond"); /* 48 characters, the space at the cut dropped */
}

TEST(mapsite, file_names_and_map_paths) {
    char out[MS_FILE_MAX + 1], path[MAX_PATHLEN];
    T_ASSERT(MS_FileName("FootmenFrenzyForever-v7.18.w3x", 358240, false, out, sizeof(out)));
    T_STREQ(out, "FootmenFrenzyForever-v7.18.w3x");
    T_ASSERT(MS_FileName("FootmenFrenzyForever-v7.18.w3x", 358240, true, out, sizeof(out)));
    T_STREQ(out, "FootmenFrenzyForever-v7.18 (358240).w3x");
    T_ASSERT(MS_FileName("a/b\\c.W3M", 1, false, out, sizeof(out)));
    T_STREQ(out, "a b c.W3M");
    T_ASSERT(MS_FileName("NUL.w3x", 1, false, out, sizeof(out)));
    T_STREQ(out, "_NUL.w3x");
    T_ASSERT(!MS_FileName("Campaign.w3n", 1, false, out, sizeof(out)));
    T_ASSERT(!MS_FileName("Maps.zip", 1, false, out, sizeof(out)));
    T_ASSERT(MS_FileName("Xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx.w3x", 1, true, out, sizeof(out)));
    T_EQ(strlen(out), (size_t)MS_FILE_MAX);
    T_ASSERT(strstr(out, " (1).w3x") != NULL);

    mapSiteMap_t m = { .id = 358240, .name = "Footmen Frenzy Forever 7.18", .file = "FootmenFrenzyForever-v7.18.w3x",
                       .category = "Footmen Wars" };
    T_ASSERT(MS_MapPath(&m, false, path, sizeof(path)));
    T_STREQ(path, "Maps\\epicwar\\Footmen Wars\\Footmen Frenzy Forever\\FootmenFrenzyForever-v7.18.w3x");
    T_ASSERT(MS_MapPath(&m, true, path, sizeof(path)));
    T_STREQ(path, "Maps\\epicwar\\Footmen Wars\\Footmen Frenzy Forever\\FootmenFrenzyForever-v7.18 (358240).w3x");
    snprintf(m.file, sizeof(m.file), "notamap.exe");
    T_ASSERT(!MS_MapPath(&m, false, path, sizeof(path)));
}

/* A download's first folder is the site's category, so hundreds of maps split into a few dozen folders of one kind:
 * the player opens "Tower Defense" instead of scrolling one folder per map. */
TEST(mapsite, category_folders) {
    char out[MS_CATEGORY_MAX + 16];
    MS_CategoryName("Tower Defense", out, sizeof(out));
    T_STREQ(out, "Tower Defense");
    MS_CategoryName("AoS / MOBA", out, sizeof(out));
    T_STREQ(out, "AoS MOBA");
    MS_CategoryName("", out, sizeof(out));
    T_STREQ(out, "Uncategorized"); /* a row without one is stored, and says so */
    MS_CategoryName(" ..?.. ", out, sizeof(out));
    T_STREQ(out, "Uncategorized");
    MS_CategoryName("An Extremely Long Category Name Beyond Any Limit", out, sizeof(out));
    T_STREQ(out, "An Extremely Long Category Name"); /* 32 characters, the space Windows would trim dropped */
}

TEST(mapsite, index_lines) {
    char line[512];
    mapSiteIndexEntry_t e = { .id = 358240, .size = 86947000, .path = "Maps\\epicwar\\Footmen Frenzy Forever\\F.w3x" }, back;
    sha_of("map bytes", e.sha256);
    MS_IndexFormatLine(&e, line, sizeof(line));
    T_ASSERT(line[strlen(line) - 1] == '\n');
    T_ASSERT(MS_IndexParseLine(line, &back));
    T_EQ(back.id, e.id);
    T_EQ(back.size, e.size);
    T_ASSERT(!memcmp(back.sha256, e.sha256, 32));
    T_STREQ(back.path, e.path); /* spaces kept, the line break dropped */
    T_ASSERT(!MS_IndexParseLine("# epicwar.com downloads\n", &back));
    T_ASSERT(!MS_IndexParseLine("0\t" "0000000000000000000000000000000000000000000000000000000000000000\t1\tMaps\\x.w3x", &back));
    T_ASSERT(!MS_IndexParseLine("5\tabcdef\t1\tMaps\\x.w3x", &back));
    T_ASSERT(!MS_IndexParseLine("5\t" "0000000000000000000000000000000000000000000000000000000000000000\t1\t", &back));
}

/* Never twice: a site id already in the index is on disk; a download whose content is already on disk, under any
 * name, is dropped for the file that is there. The index's last line for an id or a content wins. */
TEST(mapsite, duplicates_by_id_and_by_content) {
    char text[2048] = "# epicwar.com downloads\n", line[512];
    mapSiteIndexEntry_t a = { .id = 100, .size = 9, .path = "Maps\\epicwar\\A\\a.w3x" };
    mapSiteIndexEntry_t b = { .id = 200, .size = 9, .path = "Maps\\Download\\a copy.w3x" }, found;
    uint8_t other[32];
    sha_of("same map!", a.sha256);
    memcpy(b.sha256, a.sha256, 32);
    sha_of("other map", other);
    MS_IndexFormatLine(&a, line, sizeof(line)), strlcat(text, line, sizeof(text));
    MS_IndexFormatLine(&b, line, sizeof(line)), strlcat(text, line, sizeof(text));
    T_ASSERT(MS_IndexLookup(text, 100, NULL, &found));
    T_STREQ(found.path, a.path);
    T_ASSERT(MS_IndexLookup(text, 200, NULL, &found));
    T_STREQ(found.path, b.path);
    T_ASSERT(!MS_IndexLookup(text, 300, NULL, &found));
    T_ASSERT(MS_IndexLookup(text, 0, a.sha256, &found));
    T_EQ(found.id, 200u); /* the last line with that content */
    T_ASSERT(!MS_IndexLookup(text, 0, other, &found));
    snprintf(a.path, sizeof(a.path), "Maps\\epicwar\\A\\a (100).w3x"); /* stored again under another name */
    MS_IndexFormatLine(&a, line, sizeof(line)), strlcat(text, line, sizeof(text));
    T_ASSERT(MS_IndexLookup(text, 100, NULL, &found));
    T_STREQ(found.path, "Maps\\epicwar\\A\\a (100).w3x");

    /* on disk: the same size is not enough, the content decides */
    put_bytes(TEST_MAPSITE_DIR "/same.w3x", "same map!");
    put_bytes(TEST_MAPSITE_DIR "/samesize.w3x", "other map");
    put_bytes(TEST_MAPSITE_DIR "/longer.w3x", "same map!!");
    T_ASSERT(MS_SameFile(TEST_MAPSITE_DIR "/same.w3x", 9, a.sha256));
    T_ASSERT(!MS_SameFile(TEST_MAPSITE_DIR "/samesize.w3x", 9, a.sha256));
    T_ASSERT(!MS_SameFile(TEST_MAPSITE_DIR "/longer.w3x", 9, a.sha256));
    T_ASSERT(!MS_SameFile(TEST_MAPSITE_DIR "/missing.w3x", 9, a.sha256));
}

/* =========================================================================
 * The download through client/cl_mapsite.c: its own commands and thread, with the feed folder (OWW_MAPSITE_FEED)
 * answering in place of the site, and the engine it needs stubbed below.
 * ========================================================================= */

void Cmd_AddCommand(cstring_t name, xcommand_t func) {
    if (engine.ncmds < sizeof(engine.cmds) / sizeof(*engine.cmds))
        engine.cmds[engine.ncmds].name = name, engine.cmds[engine.ncmds++].func = func;
}
int Cmd_Argc(void) { return engine.argc; }
cstring_t Cmd_Argv(int i) { return i >= 0 && i < engine.argc ? engine.argv[i] : ""; }
cstring_t Cmd_ArgsFrom(int i) {
    engine.args[0] = '\0';
    for (int first = i; i < engine.argc; i++) {
        strlcat(engine.args, i > first ? " " : "", sizeof(engine.args));
        strlcat(engine.args, engine.argv[i], sizeof(engine.args));
    }
    return engine.args;
}
void CON_printf(cstring_t fmt, ...) { (void)fmt; }
cstring_t FS_HomePath(void) { return engine.home; }
uint32_t FS_GameDirectories(PATHSTR *out, uint32_t max) {
    if (max) snprintf(out[0], sizeof(out[0]), "%s", engine.home);
    return max ? 1 : 0;
}
/* The content check finds nothing here; MS_SameFile has its own test above. */
bool FS_ForEachDiskEntry(cstring_t dir, fsDiskEntryFunc_t func, void *user) { return (void)dir, (void)func, (void)user, false; }
bool HTTP_Available(void) { return false; }
bool HTTP_Get(cstring_t url, httpRequest_t *req, string_t err, size_t errsz) {
    (void)url, (void)req;
    return snprintf(err, errsz, "no network in tests"), false;
}

/* A console command as typed: words split at spaces, run by name. */
static void run_command(cstring_t text) {
    int const most = (int)(sizeof(engine.argv) / sizeof(*engine.argv));
    snprintf(engine.line, sizeof(engine.line), "%s", text);
    engine.argc = 0;
    for (char *w = strtok(engine.line, " "); w && engine.argc < most; w = strtok(NULL, " "))
        engine.argv[engine.argc++] = w;
    FOR_LOOP(i, engine.ncmds)
        if (engine.argc && !strcmp(engine.cmds[i].name, engine.argv[0])) engine.cmds[i].func();
}

static bool rows_loaded(menuMapSite_t const *s) { return s->count && !s->busy; }
static bool get_done(menuMapSite_t const *s) { return !s->getting; }

/* The browser's state once done says so, or once TEST_MAPSITE_WAIT_MS has passed. */
static menuMapSite_t wait_browser(bool (*done)(menuMapSite_t const *)) {
    menuMapSite_t s;
    for (uint32_t waited = 0; CL_MapSiteStatus(&s), !done(&s) && waited < TEST_MAPSITE_WAIT_MS; waited += 10)
        SDL_Delay(10);
    return s;
}

/* text with every from replaced by to; text is freed. */
static char *swap(char *text, cstring_t from, cstring_t to) {
    size_t const lf = strlen(from), lt = strlen(to);
    size_t hits = 0;
    char *out, *o;
    if (!text) return NULL;
    for (char const *p = text; (p = strstr(p, from)); p += lf) hits++;
    if ((o = out = malloc(strlen(text) + hits * lt + 1)))
        for (char const *p = text, *hit; ; p = hit + lf) {
            if (!(hit = strstr(p, from))) {
                strcpy(o, p);
                break;
            }
            memcpy(o, p, (size_t)(hit - p)), o += hit - p, memcpy(o, to, lt), o += lt;
        }
    free(text);
    return out;
}

/* A map file of size bytes: Warcraft III's HM3W header, then bytes that depend on their offset. */
static void put_map(cstring_t path, uint64_t size) {
    static uint8_t block[65536];
    FILE *f;
    T_NOT_NULL(f = fopen(path, "wb"));
    for (uint64_t at = 0; f && at < size; at += sizeof(block)) {
        size_t const n = (size_t)MIN((uint64_t)sizeof(block), size - at);
        FOR_LOOP(i, sizeof(block)) block[i] = (uint8_t)(((at + i) * 2654435761u) >> 24);
        if (!at) memcpy(block, "HM3W", 4);
        T_EQ(fwrite(block, 1, n, f), n);
    }
    if (f) fclose(f);
}

/* The browser downloads a map whose page states more than 128 MiB, and stores it under the user folder; a size no
 * map has is refused. A 177 MB map used to show "too large" with Download off, and mapsite_get refused it
 * ("177.12 MB is larger than 128 MB"): the old MS_MAP_MAX, kept equal to the LAN transfer's old limit. */
TEST(mapsite, browser_downloads_a_map_larger_than_128_mib) {
    uint64_t const big = MS_ParseSize(TEST_MAPSITE_BIG);
    size_t len = 0;
    char *search = read_page("search-footmen.html", &len), *page = read_page("map-354818.html", &len);
    char *huge = read_page("map-354818.html", &len);
    char feed[MAX_PATHLEN], path[2 * MAX_PATHLEN + 8];
    menuMapSiteRow_t row;
    menuMapSite_t s;
    struct stat st;

    T_ASSERT(big > (128ull << 20));
    snprintf(feed, sizeof(feed), "%s", Test_TempPath("mapsite-feed"));
    snprintf(engine.home, sizeof(engine.home), "%s", Test_TempPath("mapsite-home"));
    mkdir(feed, 0755), mkdir(engine.home, 0755);
    /* the first row is the recorded DotA map, its two pages saying 130 MB; the second row's say 3 GB */
    search = swap(swap(swap(search, "358240", "354818"), "82.92 MB", TEST_MAPSITE_BIG), "82.94 MB", "3.00 GB");
    page = swap(page, "7.78 MB", TEST_MAPSITE_BIG);
    huge = swap(huge, "7.78 MB", "3.00 GB");
    T_ASSERT(search && page && huge);
    if (!search || !page || !huge) {
        free(search), free(page), free(huge);
        return;
    }
    snprintf(path, sizeof(path), "%s/search-1.html", feed), put_bytes(path, search);
    snprintf(path, sizeof(path), "%s/map-354818.html", feed), put_bytes(path, page);
    snprintf(path, sizeof(path), "%s/map-358239.html", feed), put_bytes(path, huge);
    snprintf(path, sizeof(path), "%s/DotA_Allstars_7.07b1.w3x", feed), put_map(path, big);
    setenv("OWW_MAPSITE_FEED", feed, 1);
    CL_MapSiteInit();

    run_command("mapsite_search");
    s = wait_browser(rows_loaded);
    T_EQ(s.count, 3u);
    T_ASSERT(CL_MapSiteRow(0, &row));
    T_EQ(row.id, 354818u);
    T_STREQ(row.size, TEST_MAPSITE_BIG);
    T_ASSERT(!row.too_big); /* the screen's Download button is on */
    T_ASSERT(CL_MapSiteRow(1, &row) && row.too_big);

    run_command("mapsite_get 0");
    s = wait_browser(get_done);
    T_EQ(s.stored, 354818u);
    T_ASSERT(strstr(s.status, "Stored as Maps\\epicwar\\") == s.status);
    T_ASSERT(CL_MapSiteRow(0, &row) && row.on_disk); /* the index line's size matches the file */
    snprintf(path, sizeof(path), "%s/%s", engine.home, row.path);
    for (char *p = path; *p; p++)
        if (*p == '\\') *p = '/';
    T_ASSERT(!stat(path, &st) && (uint64_t)st.st_size == big);
    remove(path);

    run_command("mapsite_get 1");
    s = wait_browser(get_done);
    T_ASSERT(strstr(s.status, "the site states 3.00 GB, more than any map") != NULL);
    T_ASSERT(CL_MapSiteRow(1, &row) && !row.on_disk);
    CL_MapSiteShutdown();
    snprintf(path, sizeof(path), "%s/DotA_Allstars_7.07b1.w3x", feed), remove(path);
    free(search), free(page), free(huge);
}

static bool search_done(menuMapSite_t const *s) { return !s->busy; }

/* A search through the browser, its state once every page it asks for is there. */
static menuMapSite_t search_site(cstring_t command) {
    run_command(command);
    return wait_browser(search_done);
}

/* The site finds whole words only (measured 2026-12-19: "battle tanks" and "tanks battle" list the same maps, "battle
 * tan" and "batle tnaks" none), so a misspelled name found nothing (#2911). A search that finds fewer than five maps
 * asks for the screen's corrected words (-near), and one that still has none for fewer words (-part). Each answer's new
 * maps go below the rows, More Maps continues the last answer, and a search that found enough asks nothing else. */
TEST(mapsite, a_search_that_finds_little_asks_for_other_words) {
    size_t len = 0;
    char *three = read_page("search-footmen.html", &len), *empty = read_page("search-empty.html", &len);
    char *other = swap(swap(swap(read_page("search-footmen.html", &len), "358240", "1"), "358239", "2"), "354818", "3");
    char feed[MAX_PATHLEN], path[2 * MAX_PATHLEN + 8];
    menuMapSiteRow_t row;
    menuMapSite_t s;
    FILE *f;

    T_ASSERT(three && empty && other);
    if (!three || !empty || !other) goto done;
    snprintf(feed, sizeof(feed), "%s", Test_TempPath("mapsite-words-feed"));
    snprintf(engine.home, sizeof(engine.home), "%s", Test_TempPath("mapsite-words-home"));
    mkdir(feed, 0755), mkdir(engine.home, 0755);
    snprintf(path, sizeof(path), "%s/search-batle-tnaks-1.html", feed), put_bytes(path, empty);
    snprintf(path, sizeof(path), "%s/search-battle-tanks-1.html", feed), put_bytes(path, three);
    snprintf(path, sizeof(path), "%s/search-battle-tanks-2.html", feed), put_bytes(path, other);
    snprintf(path, sizeof(path), "%s/search-nothing-1.html", feed), put_bytes(path, empty);
    snprintf(path, sizeof(path), "%s/search-footmen-1.html", feed), put_bytes(path, three);
    snprintf(path, sizeof(path), "%s/search-many-1.html", feed), put_bytes(path, three);
    if ((f = fopen(path, "ab"))) fputs(other, f), fclose(f); /* six maps on one page */
    setenv("OWW_MAPSITE_FEED", feed, 1);
    CL_MapSiteInit();

    /* nothing for the typed words: the corrected ones, and no third request once they found something */
    s = search_site("mapsite_search -near battle+tanks -part missing batle tnaks");
    T_EQ(s.count, 3u);
    T_STREQ(s.query, "batle tnaks"); /* what was typed: the screen ranks the rows by it */
    T_ASSERT(strstr(s.status, "\"battle tanks\"") != NULL);
    T_ASSERT(CL_MapSiteRow(0, &row) && row.id == 358240u);
    T_ASSERT(s.page == 1 && s.pages > 1);
    s = search_site("mapsite_more"); /* the corrected words' next page */
    T_EQ(s.count, 6u);
    T_ASSERT(CL_MapSiteRow(3, &row) && row.id == 1u);

    /* corrected words that find nothing either: fewer words */
    s = search_site("mapsite_search -near nothing -part footmen batle tnaks");
    T_EQ(s.count, 3u);
    T_ASSERT(strstr(s.status, "\"footmen\"") != NULL);

    /* a few maps: the corrected words' maps below them, a map both found listed once, and not fewer words */
    s = search_site("mapsite_search -near many -part missing footmen");
    T_EQ(s.count, 6u);
    T_ASSERT(CL_MapSiteRow(0, &row) && row.id == 358240u);
    T_ASSERT(CL_MapSiteRow(3, &row) && row.id == 1u);
    s = search_site("mapsite_search -part missing footmen");
    T_EQ(s.count, 3u);
    T_ASSERT(strstr(s.status, "3 maps") == s.status);

    /* enough maps: "missing" has no page in the feed, so asking for it would be an error here */
    s = search_site("mapsite_search -near missing -part missing many");
    T_EQ(s.count, 6u);
    T_ASSERT(strstr(s.status, "6 maps") == s.status);

    /* nothing at all */
    s = search_site("mapsite_search -near nothing batle tnaks");
    T_EQ(s.count, 0u);
    T_STREQ(s.status, "No maps found");
    CL_MapSiteShutdown();
done:
    free(three), free(empty), free(other);
}

/* =========================================================================
 * The info pane of a map not on disk: its description as it fits a text box, and its preview without FFmpeg.
 * ========================================================================= */

/* The description keeps one empty line between paragraphs and writes the site's typography in ASCII, which
 * Warcraft III's font has. Every blank line an author typed used to stay (pushing the text out of its box), an
 * entity such as &#8217; became a space ("Don t") and a UTF-8 apostrophe drew as a box. */
TEST(mapsite, description_cleaned_for_the_glue_font) {
    static char const html[] = "<h1 class=\"x\">Gloam</h1><div>by <span class=\"font-bold\">Theo</span></div>"
                               "<div class=\"mt-1\">\r\n\r\nDon&#8217;t wait &#8211; \xe2\x80\x9cplay\xe2\x80\x9d\xe2\x80\xa6"
                               "\r\n\r\n\r\n\r\n  www.example.org  \r\n\xc3\xa9t\xc3\xa9\xe2\x80\x99s &#233;<br/>end</div>";
    mapSiteMap_t *m = calloc(1, sizeof(*m));
    T_ASSERT(MS_ParseMap(html, sizeof(html) - 1, m));
    T_STREQ(m->desc, "Don't wait - \"play\"...\n\nwww.example.org\n\xc3\xa9t\xc3\xa9's\nend");
    T_STREQ(m->author, "Theo");
    free(m);
}

static bool row_preview_known(uint32_t row) {
    menuMapSiteRow_t r;
    for (uint32_t waited = 0; waited < TEST_MAPSITE_WAIT_MS; waited += 10)
        if (CL_MapSiteRow(row, &r) && (r.preview[0] || r.no_preview)) return true;
        else SDL_Delay(10);
    return false;
}

/* The selected map's preview arrives in a build without FFmpeg (this suite's), through the system's libwebp, as a
 * TGA of the picture's size in the user folder's cache; the row says no preview for one that cannot be decoded and
 * does not ask the site for it again. Without FFmpeg every preview used to fail ("could not be decoded"), and a
 * failed one was fetched again on each selection. */
TEST(mapsite, preview_without_ffmpeg_and_not_asked_twice) {
    size_t len = 0;
    char *search = read_page("search-footmen.html", &len), *page = read_page("map-354818.html", &len);
    char *webp = read_page("preview-16x8.webp", &len);
    size_t const webp_len = len;
    char feed[MAX_PATHLEN], path[2 * MAX_PATHLEN + 8];
    uint8_t tga[18 + 16 * 8 * 4];
    menuMapSiteRow_t row;
    FILE *f;

    T_ASSERT(search && page && webp);
    snprintf(feed, sizeof(feed), "%s", Test_TempPath("mapsite-preview-feed"));
    snprintf(engine.home, sizeof(engine.home), "%s", Test_TempPath("mapsite-preview-home"));
    mkdir(feed, 0755), mkdir(engine.home, 0755);
    snprintf(path, sizeof(path), "%s/search-1.html", feed), put_bytes(path, search ? search : "");
    snprintf(path, sizeof(path), "%s/map-358240.html", feed), put_bytes(path, page ? page : "");
    snprintf(path, sizeof(path), "%s/map-358239.html", feed), put_bytes(path, page ? page : "");
    snprintf(path, sizeof(path), "%s/map-358240.webp", feed);
    if ((f = fopen(path, "wb"))) fwrite(webp, 1, webp ? webp_len : 0, f), fclose(f);
    snprintf(path, sizeof(path), "%s/map-358239.webp", feed), put_bytes(path, "RIFF\x20\0\0\0WEBPVP8 broken");
    setenv("OWW_MAPSITE_FEED", feed, 1);
    CL_MapSiteInit();

    run_command("mapsite_search");
    T_EQ(wait_browser(rows_loaded).count, 3u);
    T_ASSERT(CL_MapSiteRow(0, &row) && !row.preview[0] && !row.no_preview); /* the screen says it is loading */
    run_command("mapsite_select 0");
    T_ASSERT(row_preview_known(0));
    T_ASSERT(CL_MapSiteRow(0, &row) && !row.no_preview);
    T_STREQ(row.preview, "cache\\mapsite\\358240.tga");
    snprintf(path, sizeof(path), "%s/cache/mapsite/358240.tga", engine.home);
    T_ASSERT((f = fopen(path, "rb")) != NULL);
    T_EQ(f ? fread(tga, 1, sizeof(tga), f) : 0, sizeof(tga));
    if (f) fclose(f);
    T_EQ(tga[12] | tga[13] << 8, 16);
    T_EQ(tga[14] | tga[15] << 8, 8);
    T_EQ(tga[16], 32);
    T_ASSERT(tga[18 + 2] > 150 && tga[18 + 0] < 90);             /* the left half's top-left pixel is red (BGRA) */
    T_ASSERT(tga[18 + 15 * 4 + 0] > 150 && tga[18 + 15 * 4 + 2] < 90); /* the right half's is blue */

    run_command("mapsite_select 1");
    T_ASSERT(row_preview_known(1));
    T_ASSERT(CL_MapSiteRow(1, &row) && row.no_preview && !row.preview[0]);
    snprintf(path, sizeof(path), "%s/map-358239.webp", feed);
    if ((f = fopen(path, "wb"))) fwrite(webp, 1, webp ? webp_len : 0, f), fclose(f);
    run_command("mapsite_select 1"); /* the row's page and its failed preview are known: nothing is asked */
    SDL_Delay(1500);
    T_ASSERT(CL_MapSiteRow(1, &row) && row.no_preview && !row.preview[0]);
    CL_MapSiteShutdown();
    free(search), free(page), free(webp);
}
