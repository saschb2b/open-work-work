#ifdef BZ_TESTS
/*
 * A map's object data stores its own texts as TRIGSTR_n references into war3map.wts. A command button's Tip and
 * Ubertip went through G_CleanTooltipString without that lookup, so Footman Frenzy v5.0's tavern showed
 * "TRIGSTR_2691" and "TRIGSTR_2692" over its custom Heroes. The resolved Ubertip holds a comma, which must not be
 * read as a level separator.
 */

#include "test.h"
#include "../g_local.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

TEST(wc3_tooltip_trigstr, sell_button_resolves_map_strings_after_the_level_split) {
    mapInfo_t *info = (mapInfo_t *)level.mapinfo;
    mapTrigStr_t uber = { .id = 2692 }, tip = { .id = 2691, .next = &uber }, *strings = info->strings;
    slkTestData_t *row = parse_slk_string(
        "C;Y1;X1;K\"unitID\"\nC;Y1;X2;K\"Art\"\nC;Y1;X3;K\"Tip\"\nC;Y1;X4;K\"Ubertip\"\n"
        "C;Y2;X1;K\"N00M\"\nC;Y2;X2;K\"ReplaceableTextures\\CommandButtons\\BTNHeroDreadLord.blp\"\n"
        "C;Y2;X3;K\"TRIGSTR_2691\"\nC;Y2;X4;K\"TRIGSTR_2692\"\nE\n");
    slkTestData_t *old = G_SetProfileRows(row);
    edict_t *tavern = alloc_test_unit(MAKEFOURCC('n','t','a','v'), 0, 0);
    gameCommandButton_t button = { 0 };

    snprintf(tip.text, sizeof(tip.text), "Avatar der Finsternis beschwoeren");
    snprintf(uber.text, sizeof(uber.text), "Mystischer Held , geschickt im Umgang mit der Dunkelheit.");
    info->strings = &tip;
    T_NOT_NULL(tavern);
    T_ASSERT(G_BuildCommandButton(tavern, "N00M", false, 0, &button));
    T_STREQ(button.tooltip, "Avatar der Finsternis beschwoeren");
    T_STREQ(button.ubertip, "Mystischer Held , geschickt im Umgang mit der Dunkelheit.");
    info->strings = strings;
    G_SetProfileRows(old);
    free_slk_rows(row);
}

#endif
