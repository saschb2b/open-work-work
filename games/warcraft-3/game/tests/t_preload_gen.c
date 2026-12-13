#ifdef BZ_TESTS
#include "test.h"
#include "../g_local.h"

bool run_test_jass(cstring_t src);
void reset_entities(void);
void setup_test_world(void);

/* PreloadGenEnd writes what Preload recorded to the user folder's CustomMapData, in 1.29.2's own text: maps keep save
 * codes there and the parity probes (tools/parity/probes/) write their traces there, in retail and here alike. Every
 * expectation below was measured in 1.29.2 (docs/games/warcraft-3/preload-files.md). */

#define PG_HEAD "function PreloadFiles takes nothing returns nothing\n\r\n"
#define PG_TAIL "\r\n\nendfunction\n\n\r\n"

static gameStorageKind_t pg_kind;
static char pg_name[MAX_PATHLEN];

/* The host's CustomMapData folder: one temp file per name, the name as the script gave it; it refuses an empty name as
 * FS_MapDataPath does (tests/test_map_data_path.c). */
static bool pg_storage(gameStorageKind_t kind, gameStorageAccess_t access, cstring_t name, string_t out, uint32_t size) {
    char rel[MAX_PATHLEN];
    pg_kind = kind;
    strlcpy(pg_name, name, sizeof(pg_name));
    if (access != GAME_STORAGE_WRITE || !*name) return false;
    snprintf(rel, sizeof(rel), "pgen-%s", name);
    for (string_t p = rel; *p; p++)
        if (*p == '\\') *p = '-';
    return snprintf(out, size, "%s", Test_TempPath(rel)) < (int)size;
}

/* The whole file PreloadGenEnd wrote for name, or "" when there is none. */
static cstring_t pg_read(cstring_t name, string_t out, uint32_t size) {
    char rel[MAX_PATHLEN];
    FILE *f;
    size_t n = 0;
    snprintf(rel, sizeof(rel), "pgen-%s", name);
    for (string_t p = rel; *p; p++)
        if (*p == '\\') *p = '-';
    out[0] = '\0';
    if ((f = fopen(Test_TempPath(rel), "rb"))) n = fread(out, 1, size - 1, f), fclose(f), remove(Test_TempPath(rel));
    out[n] = '\0';
    return out;
}

static void pg_begin(void) {
    reset_entities(); setup_test_world(); level.time = 1000;
    pg_kind = GAME_STORAGE_USER; pg_name[0] = '\0';
}

TEST(wc3_preload_gen, records_before_gen_start_and_writes_retail_text) {
    __typeof__(gi.StoragePath) storage = gi.StoragePath;
    char text[1024];
    pg_begin();
    gi.StoragePath = pg_storage;
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  call PreloadGenClear()\n"
        "  call Preload(\"A before-start\")\n"
        "  call PreloadGenStart()\n"
        "  call Preload(\"B after-start\")\n"
        "  call Preload(\"C back\\\\slash quote\\\"end\")\n"
        "  call PreloadGenEnd(\"pg1.txt\")\n"
        "endfunction\n"));
    gi.StoragePath = storage;
    T_EQ(pg_kind, GAME_STORAGE_MAP_DATA);
    T_STREQ(pg_name, "pg1.txt");
    /* Retail doubles a backslash and leaves a quote as it is. */
    T_STREQ(pg_read("pg1.txt", text, sizeof(text)), PG_HEAD
        "\tcall Preload( \"A before-start\" )\r\n"
        "\tcall Preload( \"B after-start\" )\r\n"
        "\tcall Preload( \"C back\\\\slash quote\"end\" )\r\n"
        "\tcall PreloadEnd( 0.0 )" PG_TAIL);
}

TEST(wc3_preload_gen, gen_end_keeps_the_record_and_gen_clear_empties_it) {
    __typeof__(gi.StoragePath) storage = gi.StoragePath;
    char text[1024];
    pg_begin();
    gi.StoragePath = pg_storage;
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  call PreloadGenClear()\n"
        "  call PreloadGenStart()\n"
        "  call Preload(\"B\")\n"
        "  call PreloadGenEnd(\"pg1.txt\")\n"
        "  call Preload(\"D\")\n"
        "  call PreloadGenEnd(\"pg2.txt\")\n"
        "  call PreloadGenClear()\n"
        "  call Preload(\"E\")\n"
        "endfunction\n"));
    level.time += 2500;
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  call Preload(\"F\")\n"
        "  call PreloadGenEnd(\"sub\\\\pg4.txt\")\n"
        "endfunction\n"));
    gi.StoragePath = storage;
    T_STREQ(pg_name, "sub\\pg4.txt");
    T_STREQ(pg_read("pg1.txt", text, sizeof(text)), PG_HEAD "\tcall Preload( \"B\" )\r\n\tcall PreloadEnd( 0.0 )" PG_TAIL);
    T_STREQ(pg_read("pg2.txt", text, sizeof(text)), PG_HEAD
        "\tcall Preload( \"B\" )\r\n\tcall Preload( \"D\" )\r\n\tcall PreloadEnd( 0.0 )" PG_TAIL);
    /* PreloadEnd's figure is the time since PreloadGenStart. */
    T_STREQ(pg_read("sub\\pg4.txt", text, sizeof(text)), PG_HEAD
        "\tcall Preload( \"E\" )\r\n\tcall Preload( \"F\" )\r\n\tcall PreloadEnd( 2.5 )" PG_TAIL);
}

/* A name the host refuses writes nothing and the script goes on. */
TEST(wc3_preload_gen, a_refused_name_writes_nothing) {
    __typeof__(gi.StoragePath) storage = gi.StoragePath;
    char text[256];
    pg_begin();
    gi.StoragePath = pg_storage;
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  call PreloadGenClear()\n"
        "  call PreloadGenStart()\n"
        "  call Preload(\"X\")\n"
        "  call PreloadGenEnd(\"\")\n"
        "  call PreloadGenEnd(\"after.txt\")\n"
        "endfunction\n"));
    gi.StoragePath = storage;
    T_STREQ(pg_read("", text, sizeof(text)), "");
    T_STREQ(pg_read("after.txt", text, sizeof(text)), PG_HEAD "\tcall Preload( \"X\" )\r\n\tcall PreloadEnd( 0.0 )" PG_TAIL);
}

#endif
