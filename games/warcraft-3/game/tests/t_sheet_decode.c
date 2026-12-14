#ifdef BZ_TESTS
/* t_sheet_decode.c - typed rows from SLK and INI tables (games/warcraft-3/sheet/sheet.c, FS_LoadSheetTyped). The
 * decoder groups a name's rows with one sort; the order and the cell each field reads must stay what the old
 * scan-everything decoder gave: rows in the order their names first appear, each cell from the first row of that name
 * holding the column, the last assignment of a key within a section, defaults and list elements as authored. */
#include "test.h"
#include "../g_local.h"

typedef struct {
    string_t id, name, art, missile;
    uint32_t level;
} sdecRow_t;

static slkField_t const sdec_schema[] = {
    { "", offsetof(sdecRow_t, id), STB_SLK_STR },
    { "Name", offsetof(sdecRow_t, name), STB_SLK_STR },
    { "Art", offsetof(sdecRow_t, art), STB_SLK_STR, NULL, "Default.blp" },
    { "Missileart", offsetof(sdecRow_t, missile), STB_SLK_STR, NULL, NULL, 2 },
    { "level", offsetof(sdecRow_t, level), STB_SLK_INT },
    { NULL }
};

TEST(wc3_sheet_decode, ini_rows_keep_first_appearance_order_and_first_match_cells) {
    static char const ini_text[] =
        "[Bbb]\nName=first\nName=second\n"
        "[Aaa]\nName=a\nlevel=3\n"
        "[Bbb]\nName=late\nArt=Late.blp\nMissileart=x,y,z\n"
        "[Ccc]\nMissileart=only\n";
    stbIniCache_t ini = { 0 };
    sdecRow_t *rows = NULL;
    T_ASSERT(Stb_IniCacheLoadBuffer(&ini, ini_text));
    uint32_t const count = Stb_IniDecode(&ini, sdec_schema, (void **)&rows, sizeof(*rows));
    Stb_IniCacheFree(&ini);

    T_EQ(count, 3);
    T_STREQ(rows[0].id, "Bbb");
    T_STREQ(rows[0].name, "second");
    T_STREQ(rows[0].art, "Late.blp");
    T_STREQ(rows[0].missile, "y");
    T_STREQ(rows[1].id, "Aaa");
    T_STREQ(rows[1].name, "a");
    T_STREQ(rows[1].art, "Default.blp");
    T_NULL(rows[1].missile);
    T_EQ(rows[1].level, 3);
    T_STREQ(rows[2].id, "Ccc");
    T_STREQ(rows[2].missile, "only");
    FS_SLKFreeRows(sdec_schema, rows, count, sizeof(*rows));
}

TEST(wc3_sheet_decode, slk_duplicate_ids_read_the_first_row_that_has_the_column) {
    static char const slk_text[] =
        "ID;PWXL;N;E\nB;X4;Y5;D0\n"
        "C;Y1;X1;K\"ID\"\nC;X2;K\"Name\"\nC;X3;K\"Art\"\nC;X4;K\"level\"\n"
        "C;Y2;X1;K\"zz01\"\nC;X2;K\"Zed\"\nC;X4;K7\n"
        "C;Y3;X1;K\"aa01\"\nC;X2;K\"Ay\"\n"
        "C;Y4;X1;K\"zz01\"\nC;X2;K\"Again\"\nC;X3;K\"Z.blp\"\n"
        "E\n";
    sdecRow_t *rows = NULL;
    uint32_t const count = Stb_SlkLoadBuffer(slk_text, sdec_schema, (void **)&rows, sizeof(*rows));

    T_EQ(count, 2);
    T_STREQ(rows[0].id, "zz01");
    T_STREQ(rows[0].name, "Zed");
    T_STREQ(rows[0].art, "Z.blp");
    T_EQ(rows[0].level, 7);
    T_STREQ(rows[1].id, "aa01");
    T_STREQ(rows[1].art, "Default.blp");
    FS_SLKFreeRows(sdec_schema, rows, count, sizeof(*rows));
}
#endif
