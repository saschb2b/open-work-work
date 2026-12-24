#ifdef BZ_TESTS
/*
 * A game of Reign of Chaos has none of the rows that the tables mark with `version` 1 (#3054). 1.29.2 made no unit, item
 * or destructable of them there, and UnitAddAbility took none; ours made them all. In The Frozen Throne they are there.
 */
#include "t_utils.h"
#include "core/edition_rows.h"

/* Of each pair the row ending in 1 is The Frozen Throne's. */
static cstring_t const edr_tables[][2] = {
    { "UnitData",
      "ID;PWXL;N;EBB;Y3;X2\nC;Y1;X1;K\"unitID\"\nC;Y1;X2;K\"version\"\n"
      "C;Y2;X1;K\"zed0\"\nC;Y2;X2;K0\nC;Y3;X1;K\"zed1\"\nC;Y3;X2;K1\nE\n" },
    { "AbilityData",
      "ID;PWXL;N;EBB;Y4;X3\nC;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"version\"\n"
      "C;Y2;X1;K\"Zab0\"\nC;Y2;X2;K\"Zab0\"\nC;Y2;X3;K0\nC;Y3;X1;K\"Zab1\"\nC;Y3;X2;K\"Zab1\"\nC;Y3;X3;K1\n"
      "C;Y4;X1;K\"Zac1\"\nC;Y4;X2;K\"Zac1\"\nC;Y4;X3;K1\nE\n" },
    { "UnitBalance",
      "ID;PWXL;N;EBB;Y3;X2\nC;Y1;X1;K\"unitBalanceID\"\nC;Y1;X2;K\"HP\"\n"
      "C;Y2;X1;K\"zed0\"\nC;Y2;X2;K100\nC;Y3;X1;K\"zed1\"\nC;Y3;X2;K100\nE\n" },
    { "UnitUI",
      "ID;PWXL;N;EBB;Y3;X2\nC;Y1;X1;K\"unitUIID\"\nC;Y1;X2;K\"file\"\n"
      "C;Y2;X1;K\"zed0\"\nC;Y2;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\n"
      "C;Y3;X1;K\"zed1\"\nC;Y3;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\nE\n" },
    { "UnitAbilities",
      "ID;PWXL;N;EBB;Y3;X3\nC;Y1;X1;K\"unitAbilID\"\nC;Y1;X2;K\"abilList\"\nC;Y1;X3;K\"heroAbilList\"\n"
      "C;Y2;X1;K\"zed0\"\nC;Y2;X2;K\"Zab1,Zab0, Zab1,Zab0\"\nC;Y2;X3;K\"Zab1\"\n"
      "C;Y3;X1;K\"zed1\"\nC;Y3;X2;K\"Zab0\"\nE\n" },
    { "ItemData",
      "ID;PWXL;N;EBB;Y3;X4\nC;Y1;X1;K\"itemID\"\nC;Y1;X2;K\"version\"\nC;Y1;X3;K\"file\"\nC;Y1;X4;K\"comment\"\n"
      "C;Y2;X1;K\"zit0\"\nC;Y2;X2;K0\nC;Y2;X3;K\"TestUI\\Models\\anim_pulse.mdx\"\nC;Y2;X4;K\"Zit old\"\n"
      "C;Y3;X1;K\"zit1\"\nC;Y3;X2;K1\nC;Y3;X3;K\"TestUI\\Models\\anim_pulse.mdx\"\nC;Y3;X4;K\"Zit new\"\nE\n" },
    { "DestructableData",
      "ID;PWXL;N;EBB;Y3;X4\nC;Y1;X1;K\"DestructableID\"\nC;Y1;X2;K\"version\"\nC;Y1;X3;K\"file\"\nC;Y1;X4;K\"HP\"\n"
      "C;Y2;X1;K\"zde0\"\nC;Y2;X2;K0\nC;Y2;X3;K\"TestUI\\Models\\anim_pulse.mdx\"\nC;Y2;X4;K50\n"
      "C;Y3;X1;K\"zde1\"\nC;Y3;X2;K1\nC;Y3;X3;K\"TestUI\\Models\\anim_pulse.mdx\"\nC;Y3;X4;K50\nE\n" },
};

#define EDR_TABLES (sizeof(edr_tables) / sizeof(*edr_tables))

#define EDR_SCRIPT(FROZEN) \
    "function main takes nothing returns nothing\n" \
    " local unit u = CreateUnit(Player(0), 'zed0', 0, 0, 0)\n" \
    " call BJassAssert(u != null and CreateItem('zit0', 0, 0) != null, \"the old unit and item\")\n" \
    " call BJassAssert(CreateDestructable('zde0', 0, 0, 0, 1, 0) != null, \"the old destructable\")\n" \
    " call BJassAssert(GetObjectName('zit0') == \"Zit old\", \"the old item's name\")\n" \
    " call BJassAssert(GetUnitAbilityLevel(u, 'Zab0') == 1, \"its old ability\")\n" \
    " call BJassAssert((CreateUnit(Player(0), 'zed1', 0, 0, 0) != null) == " FROZEN ", \"the new unit\")\n" \
    " call BJassAssert((CreateItem('zit1', 0, 0) != null) == " FROZEN ", \"the new item\")\n" \
    " call BJassAssert((CreateDestructable('zde1', 0, 0, 0, 1, 0) != null) == " FROZEN ", \"the new destructable\")\n" \
    " call BJassAssert((GetUnitAbilityLevel(u, 'Zab1') == 1) == " FROZEN ", \"the new ability of an old unit\")\n" \
    " call BJassAssert(UnitAddAbility(u, 'Zac1') == " FROZEN ", \"the new ability added\")\n" \
    " call BJassAssert((GetObjectName('zit1') == \"Zit new\") == " FROZEN ", \"the new item's name\")\n" \
    " call BJassAssert((GetObjectName('zit1') == \"Default string\") != " FROZEN ", \"no name\")\n" \
    "endfunction\n"

static cstring_t edr_expansion;

static cstring_t edr_cvar(cstring_t name, cstring_t fallback) {
    return !strcmp(name, "fs_expansion") ? edr_expansion : fallback;
}

/* Plays one script on the tables above as `edition` loads them, and looks at the old unit's lists. */
static void edr_play(cstring_t edition, cstring_t script, cstring_t abilities, cstring_t hero_abilities) {
    cstring_t (*const cvar)(cstring_t, cstring_t) = gi.CvarString;
    slkTestData_t *rows[EDR_TABLES], *old[EDR_TABLES];
    reset_entities();
    setup_test_world();
    edr_expansion = edition;
    gi.CvarString = edr_cvar;
    FOR_LOOP(i, EDR_TABLES) {
        rows[i] = parse_slk_string(edr_tables[i][1]);
        old[i] = G_SetSLKRows(edr_tables[i][0], rows[i]);
        T_NOT_NULL(old[i]);
    }
    T_STREQ(G_UnitAbil(FS_SLKKey("zed0"))->abilList, abilities);
    T_STREQ(G_UnitAbil(FS_SLKKey("zed0"))->heroAbilList, hero_abilities);
    currentplayer = NULL;
    T_ASSERT(run_test_jass(script));
    reset_entities();
    /* The fixture's own rows come back under the run's own edition, whose rows they are. */
    gi.CvarString = cvar;
    FOR_LOOP(i, EDR_TABLES) {
        slkTestData_t *const played = G_SetSLKRows(edr_tables[i][0], old[i]);
        free_slk_rows(rows[i]), free_slk_rows(played), free_slk_rows(old[i]);
    }
    setup_test_world();
}

TEST(wc3_edition_rows, reign_of_chaos_makes_nothing_of_the_newer_rows) {
    edr_play("0", EDR_SCRIPT("false"), "Zab0,Zab0", "");
}

TEST(wc3_edition_rows, the_frozen_throne_makes_all_of_them) {
    edr_play("1", EDR_SCRIPT("true"), "Zab1,Zab0, Zab1,Zab0", "Zab1");
}

/* The fixture's UnitData.slk marks `zfrz`. The suite runs once for each edition. */
TEST(wc3_edition_rows, the_files_lose_them_as_they_load) {
    T_EQ(G_UnitTypeExists(FS_SLKKey("zfrz")), atoi(gi.CvarString("fs_expansion", "0")) != 0);
    T_ASSERT(G_UnitTypeExists(FS_SLKKey("ugho")));
}
#endif
