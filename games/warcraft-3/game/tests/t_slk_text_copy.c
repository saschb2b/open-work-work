/* A parsed SLK fixture installs the text it was given even after the caller's buffer changed or went away: the
 * fixture parsed the caller's pointer only at G_SetSLKRows, and t_retail_shop_contract.c's buffer was a returned
 * stack frame by then (#1982). */
#ifdef BZ_TESTS
#include "test.h"
#include "../g_local.h"

slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

static char const stc_items[] =
    "ID;PWXL;N;EBB;Y2;X3\n"
    "C;Y1;X1;K\"itemID\"\nC;Y1;X2;K\"file\"\nC;Y1;X3;K\"goldcost\"\n"
    "C;Y2;X1;K\"ztst\"\nC;Y2;X2;K\"Objects\\\\InventoryItems\\\\test.mdx\"\nC;Y2;X3;K\"175\"\n"
    "E\n";

TEST(wc3_slk_text_copy, a_parsed_fixture_installs_its_text_after_the_callers_buffer_changed) {
    char buf[sizeof(stc_items)];
    slkTestData_t *rows, *old;
    ItemData_t const *data;
    memcpy(buf, stc_items, sizeof(buf));
    rows = parse_slk_string(buf);
    T_NOT_NULL(rows);
    memset(buf, 'x', sizeof(buf) - 1); /* the caller reuses its buffer before the table is installed */
    old = G_SetSLKRows("ItemData", rows);
    T_NOT_NULL(old);
    if (!old) { free_slk_rows(rows); return; } /* the copy-less fixture failed here: it parsed the overwritten buffer */
    data = G_ItemData(MAKEFOURCC('z','t','s','t'));
    T_NOT_NULL(data);
    if (data) T_EQ(data->goldcost, 175);
    G_SetSLKRows("ItemData", old);
    free_slk_rows(rows);
    free_slk_rows(old);
}
#endif
