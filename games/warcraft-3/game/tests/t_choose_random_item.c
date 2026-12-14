#ifdef BZ_TESTS

/* ChooseRandomItem(level), the Reign of Chaos native, draws pickRandom rows of Units\ItemData.slk by oldLevel ("Level
 * (Unclassified)", 0 to 10), the item level before The Frozen Throne reclassified items into classes with Level 0 to
 * 8; ChooseRandomItemEx(type, level) draws by Level and class. Both columns sit side by side in the game's own
 * ItemData column list. The rows below are stock 1.29.2 rows (class, Level, oldLevel), so oldLevel 1 is exactly the
 * four +1 tomes while Level 1 also holds four Permanent items, and oldLevel 9 and 10 exist in no Level. */

#include "../g_local.h"
#include "t_utils.h"
#include "jass/jass.h"

bool run_test_jass(cstring_t src);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

#define CRI_ROW(y, id, cls, lvl, old, pick) "C;Y" y ";X1;K\"" id "\"\nC;X2;K\"" cls "\"\nC;X3;K" lvl "\nC;X4;K" old "\nC;X5;K" pick "\n"

static char const cri_items[] =
    "ID;PWXL;N;E\nB;Y15;X5\n"
    "C;Y1;X1;K\"itemID\"\nC;X2;K\"class\"\nC;X3;K\"Level\"\nC;X4;K\"oldLevel\"\nC;X5;K\"pickRandom\"\n"
    CRI_ROW("2", "manh", "PowerUp", "1", "1", "1")
    CRI_ROW("3", "tdex", "PowerUp", "1", "1", "1")
    CRI_ROW("4", "tint", "PowerUp", "1", "1", "1")
    CRI_ROW("5", "tstr", "PowerUp", "1", "1", "1")
    CRI_ROW("6", "clsd", "Permanent", "1", "2", "1")
    CRI_ROW("7", "rag1", "Permanent", "1", "2", "1")
    CRI_ROW("8", "rin1", "Permanent", "1", "2", "1")
    CRI_ROW("9", "rst1", "Permanent", "1", "2", "1")
    CRI_ROW("10", "hval", "Permanent", "5", "9", "1")
    CRI_ROW("11", "tkno", "Artifact", "8", "9", "1")
    CRI_ROW("12", "ckng", "Artifact", "8", "10", "1")
    CRI_ROW("13", "modt", "Artifact", "8", "10", "1")
    /* Not pickRandom (a campaign item in the stock table): never drawn, whatever its levels. */
    CRI_ROW("14", "ches", "Campaign", "1", "1", "0")
    "E\n";

/* Runs `body` (JASS statements, with `id` and `i` locals) over the stock-shaped rows, then restores the table. */
static bool cri_run(cstring_t body) {
    slkTestData_t *rows = parse_slk_string(cri_items), *old = G_SetSLKRows("ItemData", rows);
    char src[4096];
    bool ok;
    snprintf(src, sizeof(src), "function main takes nothing returns nothing\n  local integer id\n  local integer i = 0\n"
             "  call SetRandomSeed(1234)\n%sendfunction\n", body);
    ok = old && run_test_jass(src);
    if (old) G_SetSLKRows("ItemData", old);
    free_slk_rows(rows);
    return ok;
}

TEST(wc3_choose_random_item, plain_level_1_draws_only_the_old_level_1_tomes) {
    T_ASSERT(cri_run(
        "  local boolean a = false\n  local boolean b = false\n  local boolean c = false\n  local boolean d = false\n"
        "  loop\n    exitwhen i >= 400\n    set id = ChooseRandomItem(1)\n"
        "    call BJassAssert(id == 'manh' or id == 'tdex' or id == 'tint' or id == 'tstr', \"not an oldLevel 1 item\")\n"
        "    set a = a or id == 'manh'\n    set b = b or id == 'tdex'\n    set c = c or id == 'tint'\n"
        "    set d = d or id == 'tstr'\n    set i = i + 1\n  endloop\n"
        "  call BJassAssert(a and b and c and d, \"an oldLevel 1 tome was never drawn\")\n"));
}

TEST(wc3_choose_random_item, plain_levels_9_and_10_exist_only_in_old_level) {
    T_ASSERT(cri_run(
        "  loop\n    exitwhen i >= 100\n    set id = ChooseRandomItem(9)\n"
        "    call BJassAssert(id == 'hval' or id == 'tkno', \"ChooseRandomItem(9) is not an oldLevel 9 item\")\n"
        "    set id = ChooseRandomItem(10)\n"
        "    call BJassAssert(id == 'ckng' or id == 'modt', \"ChooseRandomItem(10) is not an oldLevel 10 item\")\n"
        "    set i = i + 1\n  endloop\n"
        "  call BJassAssert(ChooseRandomItem(8) == 0, \"no row has oldLevel 8\")\n"));
}

TEST(wc3_choose_random_item, ex_keeps_the_classified_level) {
    T_ASSERT(cri_run(
        "  loop\n    exitwhen i >= 200\n    set id = ChooseRandomItemEx(ITEM_TYPE_PERMANENT, 1)\n"
        "    call BJassAssert(id == 'clsd' or id == 'rag1' or id == 'rin1' or id == 'rst1', \"Ex permanent 1\")\n"
        "    set id = ChooseRandomItemEx(ITEM_TYPE_ARTIFACT, 8)\n"
        "    call BJassAssert(id == 'tkno' or id == 'ckng' or id == 'modt', \"Ex artifact 8\")\n"
        "    set id = ChooseRandomItemEx(ITEM_TYPE_ANY, 1)\n"
        "    call BJassAssert(id != 0 and id != 'ches' and id != 'hval', \"Ex any 1 left Level 1\")\n"
        "    set i = i + 1\n  endloop\n"
        "  call BJassAssert(ChooseRandomItemEx(ITEM_TYPE_ANY, 9) == 0, \"Level stops at 8\")\n"
        "  call BJassAssert(ChooseRandomItemEx(ITEM_TYPE_POWERUP, 2) == 0, \"no PowerUp row has Level 2 here\")\n"));
}

#endif
