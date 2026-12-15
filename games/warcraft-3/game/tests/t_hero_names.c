#ifdef BZ_TESTS
#include "t_utils.h"
#include "units/hero_names.h"

bool WriteGame(cstring_t filename);
bool ReadGame(cstring_t filename);

TEST(wc3_hero_names, custom_entries_cross_owners_and_keep_authored_duplicates) {
    UnitProfile_t profile = { .properNames = " A, , B, A ," };
    edict_t hero = { .class_id = MAKEFOURCC('H','0','0','1'), .data.UnitProfile = &profile };
    cstring_t suffix[] = { "", " II", " III", " IV", " V", " VI", " VII", " VIII", " IX", " X" };
    FOR_LOOP(round, 10) {
        int a = 0, b = 0;
        FOR_LOOP(i, 3) {
            hero.s.player = i & 1;
            cstring_t name = G_SelectHeroProperName(&hero);
            T_NOT_NULL(name);
            if (!name) return;
            a += name[0] == 'A';
            b += name[0] == 'B';
            T_STREQ(name + 1, suffix[round]);
        }
        T_EQ(a, 2);
        T_EQ(b, 1);
    }
}

/* The Paladin has fourteen strings but fifteen slots. The last slot also names the first entry. */
TEST(wc3_hero_names, stock_sized_pool_uses_all_fifteen_slots) {
    UnitProfile_t profile = { .properNames = "A,B,C,D,E,F,G,H,I,J,K,L,M,N" };
    UnitData_t data = { .nameCount = 15 };
    edict_t hero = { .class_id = MAKEFOURCC('H','p','a','l'), .data.UnitProfile = &profile, .data.UnitData = &data };
    cstring_t suffix[] = { "", " II", " III" };
    FOR_LOOP(round, 3) {
        int seen[14] = { 0 };
        FOR_LOOP(i, 15) {
            hero.s.player = i & 1;
            cstring_t name = G_SelectHeroProperName(&hero);
            T_ASSERT(name && *name >= 'A' && *name <= 'N');
            if (!name || *name < 'A' || *name > 'N') return;
            seen[*name - 'A']++;
            T_STREQ(name + 1, suffix[round]);
        }
        FOR_LOOP(i, 14) T_EQ(seen[i], i ? 1 : 2);
    }
}

TEST(wc3_hero_names, one_slot_has_no_suffix_and_a_short_count_limits_the_list) {
    UnitProfile_t profile = { .properNames = "A,B,C" };
    UnitData_t data = { .nameCount = 1 };
    edict_t hero = { .class_id = MAKEFOURCC('H','0','0','1'), .data.UnitProfile = &profile, .data.UnitData = &data };
    T_STREQ(G_SelectHeroProperName(&hero), "A");
    T_STREQ(G_SelectHeroProperName(&hero), "A");
    hero.class_id = MAKEFOURCC('H','0','0','2');
    data.nameCount = 2;
    cstring_t first = G_SelectHeroProperName(&hero);
    T_ASSERT(!strcmp(first, "A") || !strcmp(first, "B"));
    T_STREQ(G_SelectHeroProperName(&hero), *first == 'A' ? "B" : "A");
    T_NOT_NULL(strstr(G_SelectHeroProperName(&hero), " II"));
}

TEST(wc3_hero_names, rename_and_remove_do_not_return_a_slot) {
    reset_entities();
    setup_test_world();
    slkTestData_t *rows = parse_slk_string(
        "C;Y1;X1;K\"id\"\nC;Y1;X2;K\"Propernames\"\n"
        "C;Y2;X1;K\"Hpal\"\nC;Y2;X2;K\"Alpha,Beta\"\nE\n");
    slkTestData_t *old = G_SetProfileRows(rows);
    T_ASSERT(run_test_jass_reforged(
        "function main takes nothing returns nothing\n"
        "  local unit h = CreateUnit(Player(0), 'Hpal', 0., 0., 0.)\n"
        "  local string first = GetHeroProperName(h)\n"
        "  call BlzSetHeroProperName(h, \"New\")\n"
        "  call RemoveUnit(h)\n"
        "  set h = CreateUnit(Player(1), 'Hpal', 0., 0., 0.)\n"
        "  call BJassAssert(first != GetHeroProperName(h), \"consumed entry\")\n"
        "  set h = CreateUnit(Player(1), 'Hpal', 0., 0., 0.)\n"
        "  call BJassAssert(GetHeroProperName(h) == \"Alpha II\" or GetHeroProperName(h) == \"Beta II\", \"cycle\")\n"
        "endfunction\n"));
    G_SetProfileRows(old);
    free_slk_rows(rows);
}

TEST(wc3_hero_names, save_keeps_remaining_entries_without_live_heroes) {
    cstring_t path = Test_TempPath("hero-names.bin");
    UnitProfile_t profile = { .properNames = "North,South" };
    edict_t hero = { .class_id = MAKEFOURCC('H','0','0','2'), .data.UnitProfile = &profile };
    reset_entities();
    setup_test_world();
    bool north = !strcmp(G_SelectHeroProperName(&hero), "North");
    T_ASSERT(WriteGame(path));
    G_SelectHeroProperName(&hero);
    G_SelectHeroProperName(&hero);
    T_ASSERT(ReadGame(path));
    T_STREQ(G_SelectHeroProperName(&hero), north ? "South" : "North");
    T_NOT_NULL(strstr(G_SelectHeroProperName(&hero), " II"));
    G_ClearHeroNames();
    T_ASSERT(!strstr(G_SelectHeroProperName(&hero), " II"));
    remove(path);
}
#endif
