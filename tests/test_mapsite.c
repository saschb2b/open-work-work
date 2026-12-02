/*
 * test_mapsite.c — the map browser's pure parts (docs/map-browser.md): epicwar.com's search and map pages as
 * recorded in tests/resources/mapsite/ (no test reaches the network), the addresses and hosts it may use, the
 * folder and file a download is stored as, and the download index with its duplicate checks.
 */
#include "test.h"
#include "mapsite.h"
#include "update.h"

#include <stdlib.h>
#include <sys/stat.h>

#define TEST_MAPSITE_RES "tests/resources/mapsite/" // recorded pages, trimmed to the markup around each value
#define TEST_MAPSITE_DIR "build/tests/mapsite" // scratch folder below the repository's build tree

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

    mapSiteMap_t m = { .id = 358240, .name = "Footmen Frenzy Forever 7.18", .file = "FootmenFrenzyForever-v7.18.w3x" };
    T_ASSERT(MS_MapPath(&m, false, path, sizeof(path)));
    T_STREQ(path, "Maps\\epicwar\\Footmen Frenzy Forever\\FootmenFrenzyForever-v7.18.w3x");
    T_ASSERT(MS_MapPath(&m, true, path, sizeof(path)));
    T_STREQ(path, "Maps\\epicwar\\Footmen Frenzy Forever\\FootmenFrenzyForever-v7.18 (358240).w3x");
    snprintf(m.file, sizeof(m.file), "notamap.exe");
    T_ASSERT(!MS_MapPath(&m, false, path, sizeof(path)));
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
