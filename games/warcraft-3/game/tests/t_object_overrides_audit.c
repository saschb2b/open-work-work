#ifdef BZ_TESTS
/*
 * Regression tests for the non-w3u object-editor override audit (#2825):
 * war3map.w3t (items), war3map.w3a (abilities), war3map.w3q (upgrades),
 * war3map.w3h (buffs & effects), war3map.w3b (destructables), war3map.w3d (doodads).
 * Each test builds real binary war3map.w3* archives, parses them through CM_Read*,
 * applies overrides, verifies gameplay/presentation reads, and restores global state.
 */
#include "t_utils.h"
#include "../units/stock.h"
#include "../world/g_destructable.h"
#include "common/mpq.h"

void CM_ReadItems(handle_t archive);
void CM_ReadAbilities(handle_t archive);
void CM_ReadUpgrades(handle_t archive);
void CM_ReadBuffs(handle_t archive);
void CM_ReadDestructables(handle_t archive);
void CM_ReadDoodadOverrides(handle_t archive);

#define OA(a, b, c, d) MAKEFOURCC(a, b, c, d)

typedef struct {
    uint8_t buf[4096];
    uint32_t len;
} oaBuf_t;

static void oa_u32(oaBuf_t *b, uint32_t v) { memcpy(b->buf + b->len, &v, 4); b->len += 4; }
static void oa_i32(oaBuf_t *b, int32_t v) { memcpy(b->buf + b->len, &v, 4); b->len += 4; }
static void oa_f32(oaBuf_t *b, float v) { memcpy(b->buf + b->len, &v, 4); b->len += 4; }
static void oa_str(oaBuf_t *b, cstring_t s) { size_t n = strlen(s) + 1; memcpy(b->buf + b->len, s, n); b->len += (uint32_t)n; }

static void oa_mod_hdr(oaBuf_t *b, uint32_t id, uint32_t type, bool ext, uint32_t lvl, uint32_t ptr) {
    oa_u32(b, id); oa_u32(b, type);
    if (ext) { oa_u32(b, lvl); oa_u32(b, ptr); }
}
static void oa_mod_i(oaBuf_t *b, uint32_t id, int32_t v, bool ext, uint32_t lvl, uint32_t ptr) {
    oa_mod_hdr(b, id, mod_int, ext, lvl, ptr); oa_i32(b, v); oa_u32(b, 0);
}
static void oa_mod_f(oaBuf_t *b, uint32_t id, float v, bool ext, uint32_t lvl, uint32_t ptr) {
    oa_mod_hdr(b, id, mod_unreal, ext, lvl, ptr); oa_f32(b, v); oa_u32(b, 0);
}
static void oa_mod_s(oaBuf_t *b, uint32_t id, cstring_t v, bool ext, uint32_t lvl, uint32_t ptr) {
    oa_mod_hdr(b, id, mod_string, ext, lvl, ptr); oa_str(b, v); oa_u32(b, 0);
}
static void oa_mod_b(oaBuf_t *b, uint32_t id, uint8_t v, bool ext, uint32_t lvl, uint32_t ptr) {
    oa_mod_hdr(b, id, mod_bool, ext, lvl, ptr); b->buf[b->len++] = v; oa_u32(b, 0);
}

static void oa_free_objs(uint32_t *count, unitData_t **objs) {
    FOR_LOOP(i, *count) {
        FOR_LOOP(j, (*objs)[i].numbeOfModifications) gi.MemFree((*objs)[i].modifications[j].data);
        gi.MemFree((*objs)[i].modifications);
    }
    gi.MemFree(*objs);
    *objs = NULL;
    *count = 0;
}

static void oa_read_archive(cstring_t tag, cstring_t member, oaBuf_t const *b, void (*reader)(handle_t)) {
    handle_t archive = NULL;
    cstring_t path = Test_TempPath(tag);
    T_ASSERT(SFileCreateArchive(path, 0, 16, &archive));
    T_ASSERT(SFileAddFileFromBuffer(archive, member, b->buf, b->len));
    T_ASSERT(SFileCloseArchive(archive));
    T_ASSERT(SFileOpenArchive(path, 0, 0, &archive));
    reader(archive);
    SFileCloseArchive(archive);
    remove(path);
}

/* 1. war3map.w3t: iarm string armor, ureq/urqa item requirements, explicit empty clears,
 * and retail 1.29.2 stock-base inheritance (custom item ignores edits on the original item). */
TEST(wc3_object_overrides_audit, w3t_items_armor_requires_empty_clear_and_stock_inheritance) {
    static char const item_slk[] =
        "ID;PWXL;N;E\nB;X6;Y3;D0\n"
        "C;Y1;X1;K\"itemID\"\nC;Y1;X2;K\"file\"\nC;Y1;X3;K\"armor\"\nC;Y1;X4;K\"Level\"\n"
        "C;Y1;X5;K\"goldcost\"\nC;Y1;X6;K\"stockMax\"\n"
        "C;Y2;X1;K\"pghe\"\nC;Y2;X2;K\"item.mdx\"\nC;Y2;X3;K\"Wood\"\nC;Y2;X4;K3\nC;Y2;X5;K150\nC;Y2;X6;K2\n"
        "C;Y3;X1;K\"ocor\"\nC;Y3;X2;K\"orb.mdx\"\nC;Y3;X3;K\"Metal\"\nC;Y3;X4;K4\nC;Y3;X5;K375\nC;Y3;X6;K1\nE\n";
    static char const item_cfg[] =
        "[pghe]\nName=Potion of Greater Healing\nHotkey=H\nButtonpos=1,2\n"
        "[ocor]\nName=Orb of Corruption\nRequires=unp2\nRequiresamount=1\nHotkey=C\nButtonpos=2,1\n";
    oaBuf_t b = { 0 };
    oa_u32(&b, 2);
    /* Original table: edit pghe (name, level, armor, buttonpos) + clear ocor Requires. */
    oa_u32(&b, 2);
    oa_u32(&b, OA('p','g','h','e')); oa_u32(&b, 0); oa_u32(&b, 5);
    oa_mod_s(&b, OA('u','n','a','m'), "OrigHeal", false, 0, 0);
    oa_mod_i(&b, OA('i','l','e','v'), 9, false, 0, 0);
    oa_mod_s(&b, OA('i','a','r','m'), "Stone", false, 0, 0);
    oa_mod_i(&b, OA('u','b','p','x'), 3, false, 0, 0);
    oa_mod_s(&b, OA('u','h','o','t'), "", false, 0, 0);
    oa_u32(&b, OA('o','c','o','r')); oa_u32(&b, 0); oa_u32(&b, 2);
    oa_mod_s(&b, OA('u','r','e','q'), "", false, 0, 0);
    oa_mod_s(&b, OA('u','r','q','a'), "", false, 0, 0);
    /* Custom table: I000 copied from pghe (unedited) + I001 from pghe with ureq/urqa/iarm. */
    oa_u32(&b, 2);
    oa_u32(&b, OA('p','g','h','e')); oa_u32(&b, OA('I','0','0','0')); oa_u32(&b, 0);
    oa_u32(&b, OA('p','g','h','e')); oa_u32(&b, OA('I','0','0','1')); oa_u32(&b, 3);
    oa_mod_s(&b, OA('i','a','r','m'), "Metal", false, 0, 0);
    oa_mod_s(&b, OA('u','r','e','q'), "hcas", false, 0, 0);
    oa_mod_s(&b, OA('u','r','q','a'), "2", false, 0, 0);

    reset_entities(); setup_test_world();
    slkTestData_t *rows = parse_slk_string(item_slk), *old = G_SetSLKRows("ItemData", rows);
    T_ASSERT(G_TestPushAbilityConfig(item_cfg));
    mapInfo_t const *saved_mapinfo = level.mapinfo;
    uint32_t saved_no = world.info.num_originalItems, saved_nc = world.info.num_userCreatedItems;
    unitData_t *saved_o = world.info.originalItems, *saved_c = world.info.userCreatedItems;
    world.info.num_originalItems = world.info.num_userCreatedItems = 0;
    world.info.originalItems = world.info.userCreatedItems = NULL;
    level.mapinfo = &world.info;

    oa_read_archive("oa-w3t.mpq", "war3map.w3t", &b, CM_ReadItems);
    G_SetMapUnitOverrides(&world.info);

    /* Stock SLK armor normalized from string ("Wood" -> 3) and RoC color defaults to 255. */
    T_EQ(G_ItemData(OA('I','0','0','0'))->armor, 3);
    T_EQ(G_ItemData(OA('I','0','0','0'))->colorR, 255);
    T_EQ(G_ItemData(OA('I','0','0','0'))->colorG, 255);
    T_EQ(G_ItemData(OA('I','0','0','0'))->colorB, 255);
    /* w3t iarm string override updates armorSoundType and normalized armor index ("Stone" -> 5, "Metal" -> 2). */
    T_STREQ(G_ItemData(OA('p','g','h','e'))->armorSoundType, "Stone");
    T_EQ(G_ItemData(OA('p','g','h','e'))->armor, 5);
    T_STREQ(G_ItemData(OA('I','0','0','1'))->armorSoundType, "Metal");
    T_EQ(G_ItemData(OA('I','0','0','1'))->armor, 2);
    /* Custom copy I000 keeps stock pghe Name/Level/Buttonpos/Hotkey despite original edit. */
    T_STREQ(FindConfigValue("pghe", "Name"), "OrigHeal");
    T_STREQ(FindConfigValue("pghe", "Hotkey"), "");
    T_STREQ(FindConfigValue("pghe", "Buttonpos"), "3,2");
    T_EQ(G_ItemData(OA('p','g','h','e'))->level, 9);
    T_STREQ(FindConfigValue("I000", "Name"), "Potion of Greater Healing");
    T_STREQ(FindConfigValue("I000", "Hotkey"), "H");
    T_STREQ(FindConfigValue("I000", "Buttonpos"), "1,2");
    T_EQ(G_ItemData(OA('I','0','0','0'))->level, 3);
    /* ureq and urqa wired for custom items and explicit empty clear removes stock shop gate. */
    T_STREQ(FindConfigValue("I001", "Requires"), "hcas");
    T_STREQ(FindConfigValue("I001", "Requiresamount"), "2");
    T_STREQ(FindConfigValue("ocor", "Requires"), "");
    T_STREQ(FindConfigValue("ocor", "Requiresamount"), "");
    {
        char reason[64] = { 0 };
        T_ASSERT(G_ShopItemRequirementsSatisfied(&game.clients[0], OA('o','c','o','r'), reason, sizeof(reason)));
        T_ASSERT(!G_ShopItemRequirementsSatisfied(&game.clients[0], OA('I','0','0','1'), reason, sizeof(reason)));
    }

    G_SetMapUnitOverrides(NULL);
    level.mapinfo = saved_mapinfo;
    oa_free_objs(&world.info.num_originalItems, &world.info.originalItems);
    oa_free_objs(&world.info.num_userCreatedItems, &world.info.userCreatedItems);
    world.info.num_originalItems = saved_no; world.info.originalItems = saved_o;
    world.info.num_userCreatedItems = saved_nc; world.info.userCreatedItems = saved_c;
    G_TestPopAbilityConfig();
    free_slk_rows(G_SetSLKRows("ItemData", old));
    free_slk_rows(rows);
}

/* 2. war3map.w3a: abuf, aeff, arac, achd, Rpb6/Npa6 Cast aliases, signed negative int DataA,
 * string-typed FourCC DataA (Eme1) updating .id alongside .text, empty UnitID clear, and stock inheritance. */
TEST(wc3_object_overrides_audit, w3a_abilities_abuf_aeff_arac_achd_negint_string_id_and_stock_inherit) {
    static char const abil_slk[] =
        "ID;PWXL;N;E\nB;X15;Y4;D0\n"
        "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\nC;Y1;X4;K\"race\"\n"
        "C;Y1;X5;K\"checkDep\"\nC;Y1;X6;K\"Cost1\"\nC;Y1;X7;K\"Cast1\"\nC;Y1;X8;K\"DataA1\"\n"
        "C;Y1;X9;K\"DataB1\"\nC;Y1;X10;K\"UnitID1\"\nC;Y1;X11;K\"BuffID1\"\nC;Y1;X12;K\"EfctID1\"\n"
        "C;Y1;X13;K\"hero\"\nC;Y1;X14;K\"item\"\nC;Y1;X15;K\"targs1\"\n"
        "C;Y2;X1;K\"AHhb\"\nC;Y2;X2;K\"AHhb\"\nC;Y2;X3;K3\nC;Y2;X4;K\"human\"\nC;Y2;X5;K1\nC;Y2;X6;K65\n"
        "C;Y2;X7;K0.5\nC;Y2;X8;K200\nC;Y2;X9;K\"ncgb\"\nC;Y2;X10;K\"hwat\"\nC;Y2;X11;K\"BHad\"\nC;Y2;X12;K\"Xclf\"\n"
        "C;Y2;X13;K1\nC;Y2;X14;K0\nC;Y2;X15;K\"ground\"\n"
        "C;Y3;X1;K\"Arav\"\nC;Y3;X2;K\"Arav\"\nC;Y3;X3;K1\nC;Y3;X4;K\"nightelf\"\nC;Y3;X5;K1\nC;Y3;X6;K25\n"
        "C;Y3;X7;K0\nC;Y3;X8;K\"edot\"\nC;Y3;X9;K0\nC;Y3;X10;K\"edtm\"\nC;Y3;X11;K\"\"\nC;Y3;X12;K\"\"\n"
        "C;Y3;X13;K0\nC;Y3;X14;K0\nC;Y3;X15;K\"\"\n"
        "C;Y4;X1;K\"AIl1\"\nC;Y4;X2;K\"AIlf\"\nC;Y4;X3;K1\nC;Y4;X4;K\"other\"\nC;Y4;X5;K0\nC;Y4;X6;K0\n"
        "C;Y4;X7;K0\nC;Y4;X8;K50\nC;Y4;X9;K0\nC;Y4;X10;K\"\"\nC;Y4;X11;K\"\"\nC;Y4;X12;K\"\"\n"
        "C;Y4;X13;K0\nC;Y4;X14;K1\nC;Y4;X15;K\"\"\nE\n";
    static char const abil_cfg[] = "[AHhb]\nName=Holy Light\nButtonpos=0,2\n";
    oaBuf_t b = { 0 };
    oa_u32(&b, 2);
    /* Original table: edit AHhb (Cost1=99, Name=OrigLight, abuf, aeff, arac, achd=0, Rpb6 Cast1=3). */
    oa_u32(&b, 1);
    oa_u32(&b, OA('A','H','h','b')); oa_u32(&b, 0); oa_u32(&b, 7);
    oa_mod_s(&b, OA('a','n','a','m'), "OrigLight", true, 0, 0);
    oa_mod_i(&b, OA('a','m','c','s'), 99, true, 1, 0);
    oa_mod_s(&b, OA('a','b','u','f'), "B002", true, 1, 0);
    oa_mod_s(&b, OA('a','e','f','f'), "X002", true, 1, 0);
    oa_mod_s(&b, OA('a','r','a','c'), "orc", true, 0, 0);
    oa_mod_b(&b, OA('a','c','h','d'), 0, true, 0, 0);
    oa_mod_i(&b, OA('R','p','b','6'), 3, true, 1, 0);
    /* Custom table:
     * A000 from AHhb (only aher=0) -> inherits stock AHhb (Cost1=65, Name=Holy Light, checkDep=1, BuffID=BHad)
     * A001 from Arav -> Eme1="hfoo" (DataA string FourCC), Emeu="_" (clear UnitID), Npa6 Cast1=2.5
     * A002 from AIl1 -> Ilif=-50 (signed negative int DataA) */
    oa_u32(&b, 3);
    oa_u32(&b, OA('A','H','h','b')); oa_u32(&b, OA('A','0','0','0')); oa_u32(&b, 1);
    oa_mod_i(&b, OA('a','h','e','r'), 0, true, 0, 0);
    oa_u32(&b, OA('A','r','a','v')); oa_u32(&b, OA('A','0','0','1')); oa_u32(&b, 3);
    oa_mod_s(&b, OA('E','m','e','1'), "hfoo", true, 1, 1);
    oa_mod_s(&b, OA('E','m','e','u'), "_", true, 1, 0);
    oa_mod_f(&b, OA('N','p','a','6'), 2.5f, true, 1, 0);
    oa_u32(&b, OA('A','I','l','1')); oa_u32(&b, OA('A','0','0','2')); oa_u32(&b, 1);
    oa_mod_i(&b, OA('I','l','i','f'), -50, true, 1, 1);

    reset_entities(); setup_test_world();
    slkTestData_t *rows = parse_slk_string(abil_slk), *old = G_SetSLKRows("AbilityData", rows);
    T_ASSERT(G_TestPushAbilityConfig(abil_cfg));
    uint32_t saved_no = world.info.num_originalAbilities, saved_nc = world.info.num_userCreatedAbilities;
    unitData_t *saved_o = world.info.originalAbilities, *saved_c = world.info.userCreatedAbilities;
    world.info.num_originalAbilities = world.info.num_userCreatedAbilities = 0;
    world.info.originalAbilities = world.info.userCreatedAbilities = NULL;

    oa_read_archive("oa-w3a.mpq", "war3map.w3a", &b, CM_ReadAbilities);
    G_SetMapAbilityOverrides(&world.info);

    /* Stock DataB text parsed by ability_schema. */
    T_STREQ(G_AbilityLevel(OA('A','0','0','0'), 1)->data[1].text, "ncgb");
    /* Original AHhb receives abuf, aeff, arac, achd=0, Rpb6 Cast. */
    T_STREQ(G_AbilityLevel(OA('A','H','h','b'), 1)->buffID, "B002");
    T_STREQ(G_AbilityLevel(OA('A','H','h','b'), 1)->efctID, "X002");
    T_STREQ(G_AbilityData(OA('A','H','h','b'))->race, "orc");
    T_ASSERT(!G_AbilityData(OA('A','H','h','b'))->checkDep);
    T_FEQ(G_AbilityLevel(OA('A','H','h','b'), 1)->cast, 3.0f, 0.001f);
    /* Custom copy A000 inherits stock AHhb (not edited original). */
    T_FEQ(G_AbilityLevel(OA('A','0','0','0'), 1)->cost, 65.0f, 0.001f);
    T_STREQ(FindConfigValue("A000", "Name"), "Holy Light");
    T_STREQ(G_AbilityLevel(OA('A','0','0','0'), 1)->buffID, "BHad");
    T_ASSERT(G_AbilityData(OA('A','0','0','0'))->checkDep);
    T_ASSERT(!G_AbilityData(OA('A','0','0','0'))->hero);
    /* String DataA updates both .text and .id; "_" clears UnitID to 0; Npa6 updates Cast. */
    T_STREQ(G_AbilityLevel(OA('A','0','0','1'), 1)->data[0].text, "hfoo");
    T_EQ(G_AbilityLevel(OA('A','0','0','1'), 1)->data[0].id, OA('h','f','o','o'));
    T_EQ(G_AbilityLevel(OA('A','0','0','1'), 1)->unitID, 0u);
    T_FEQ(G_AbilityLevel(OA('A','0','0','1'), 1)->cast, 2.5f, 0.001f);
    /* Signed negative int DataA stays -50.0f instead of wrapping to 4.29e9. */
    T_FEQ(G_AbilityLevel(OA('A','0','0','2'), 1)->data[0].number, -50.0f, 0.001f);

    G_SetMapAbilityOverrides(NULL);
    oa_free_objs(&world.info.num_originalAbilities, &world.info.originalAbilities);
    oa_free_objs(&world.info.num_userCreatedAbilities, &world.info.userCreatedAbilities);
    world.info.num_originalAbilities = saved_no; world.info.originalAbilities = saved_o;
    world.info.num_userCreatedAbilities = saved_nc; world.info.userCreatedAbilities = saved_c;
    G_TestPopAbilityConfig();
    free_slk_rows(G_SetSLKRows("AbilityData", old));
    free_slk_rows(rows);
}

/* 3. war3map.w3q: mod_bool for ginh/glob, empty Requires clear, and stock-base inheritance. */
TEST(wc3_object_overrides_audit, w3q_upgrades_bool_empty_clear_and_stock_inheritance) {
    static char const upg_slk[] =
        "ID;PWXL;N;E\nB;X6;Y2;D0\n"
        "C;Y1;X1;K\"upgradeid\"\nC;Y1;X2;K\"maxlevel\"\nC;Y1;X3;K\"goldbase\"\n"
        "C;Y1;X4;K\"global\"\nC;Y1;X5;K\"inherit\"\nC;Y1;X6;K\"race\"\n"
        "C;Y2;X1;K\"Rhme\"\nC;Y2;X2;K3\nC;Y2;X3;K100\nC;Y2;X4;K0\nC;Y2;X5;K1\nC;Y2;X6;K\"human\"\nE\n";
    static char const upg_cfg[] = "[Rhme]\nName=Iron,Steel,Mithril\nRequires=hbla\nButtonpos=0,0\n";
    oaBuf_t b = { 0 };
    oa_u32(&b, 2);
    oa_u32(&b, 1);
    oa_u32(&b, OA('R','h','m','e')); oa_u32(&b, 0); oa_u32(&b, 5);
    oa_mod_s(&b, OA('g','n','a','m'), "OrigSword", true, 1, 0);
    oa_mod_i(&b, OA('g','l','v','l'), 5, true, 0, 0);
    oa_mod_b(&b, OA('g','l','o','b'), 1, true, 0, 0);
    oa_mod_b(&b, OA('g','i','n','h'), 0, true, 0, 0);
    oa_mod_s(&b, OA('g','r','e','q'), "", true, 1, 0);
    oa_u32(&b, 1);
    oa_u32(&b, OA('R','h','m','e')); oa_u32(&b, OA('R','0','0','0')); oa_u32(&b, 0);

    reset_entities(); setup_test_world();
    slkTestData_t *rows = parse_slk_string(upg_slk), *old = G_SetSLKRows("UpgradeData", rows);
    T_ASSERT(G_TestPushAbilityConfig(upg_cfg));
    uint32_t saved_no = world.info.num_originalUpgrades, saved_nc = world.info.num_userCreatedUpgrades;
    unitData_t *saved_o = world.info.originalUpgrades, *saved_c = world.info.userCreatedUpgrades;
    world.info.num_originalUpgrades = world.info.num_userCreatedUpgrades = 0;
    world.info.originalUpgrades = world.info.userCreatedUpgrades = NULL;

    oa_read_archive("oa-w3q.mpq", "war3map.w3q", &b, CM_ReadUpgrades);
    G_SetMapUpgradeOverrides(&world.info);

    T_EQ(G_UpgradeData(OA('R','h','m','e'))->maxLevel, 5);
    T_ASSERT(G_UpgradeData(OA('R','h','m','e'))->global);
    T_ASSERT(!G_UpgradeData(OA('R','h','m','e'))->inherit);
    T_STREQ(FindConfigValue("Rhme", "Requires"), "");
    /* Custom R000 starts from stock Rhme, not edited original (retail 1.29.2). */
    T_EQ(G_UpgradeData(OA('R','0','0','0'))->maxLevel, 3);
    T_ASSERT(!G_UpgradeData(OA('R','0','0','0'))->global);
    T_ASSERT(G_UpgradeData(OA('R','0','0','0'))->inherit);
    T_STREQ(FindConfigValue("R000", "Name"), "Iron,Steel,Mithril");
    T_STREQ(FindConfigValue("R000", "Requires"), "hbla");

    G_SetMapUpgradeOverrides(NULL);
    oa_free_objs(&world.info.num_originalUpgrades, &world.info.originalUpgrades);
    oa_free_objs(&world.info.num_userCreatedUpgrades, &world.info.userCreatedUpgrades);
    world.info.num_originalUpgrades = saved_no; world.info.originalUpgrades = saved_o;
    world.info.num_userCreatedUpgrades = saved_nc; world.info.userCreatedUpgrades = saved_c;
    G_TestPopAbilityConfig();
    free_slk_rows(G_SetSLKRows("UpgradeData", old));
    free_slk_rows(rows);
}

/* 4. war3map.w3h: AbilityBuffData row overrides (feff/frac), Effects (X...), all 25 profile fields
 * (flig/fmsp/fmac/fmho/fta3-5/feft/fspd/fnam/fnsf), explicit empty clears, TRIGSTR, stock inheritance. */
TEST(wc3_object_overrides_audit, w3h_buffs_and_effects_all_fields_empty_clear_and_data_rows) {
    static char const buff_slk[] =
        "ID;PWXL;N;E\nB;X4;Y3;D0\n"
        "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"isEffect\"\nC;Y1;X4;K\"race\"\n"
        "C;Y2;X1;K\"BQa1\"\nC;Y2;X2;K\"BQa1\"\nC;Y2;X3;K0\nC;Y2;X4;K\"human\"\n"
        "C;Y3;X1;K\"XQa1\"\nC;Y3;X2;K\"XQa1\"\nC;Y3;X3;K1\nC;Y3;X4;K\"human\"\nE\n";
    static char const buff_cfg[] =
        "[BQa1]\nBufftip=Devotion Aura\nTargetArt=BaseTarget.mdx\nEffectsound=BaseSound\n"
        "[XQa1]\nEffectArt=BaseCloud.mdx\nLightningEffect=CLPB\n";
    oaBuf_t b = { 0 };
    oa_u32(&b, 2);
    /* Original table: edit BQa1 (ftip, ftat="", frac="orc", feff=1). */
    oa_u32(&b, 1);
    oa_u32(&b, OA('B','Q','a','1')); oa_u32(&b, 0); oa_u32(&b, 4);
    oa_mod_s(&b, OA('f','t','i','p'), "OrigAura", false, 0, 0);
    oa_mod_s(&b, OA('f','t','a','t'), "", false, 0, 0);
    oa_mod_s(&b, OA('f','r','a','c'), "orc", false, 0, 0);
    oa_mod_i(&b, OA('f','e','f','f'), 1, false, 0, 0);
    /* Custom table: B001 (from BQa1, empty -> stock) + X001 (effect from XQa1 with all newly wired fields). */
    oa_u32(&b, 2);
    oa_u32(&b, OA('B','Q','a','1')); oa_u32(&b, OA('B','0','0','1')); oa_u32(&b, 0);
    oa_u32(&b, OA('X','Q','a','1')); oa_u32(&b, OA('X','0','0','1')); oa_u32(&b, 12);
    oa_mod_s(&b, OA('f','n','a','m'), "TRIGSTR_9", false, 0, 0);
    oa_mod_s(&b, OA('f','n','s','f'), "(Custom)", false, 0, 0);
    oa_mod_s(&b, OA('f','l','i','g'), "FORK", false, 0, 0);
    oa_mod_i(&b, OA('f','m','s','p'), 1200, false, 0, 0);
    oa_mod_f(&b, OA('f','m','a','c'), 0.25f, false, 0, 0);
    oa_mod_i(&b, OA('f','m','h','o'), 1, false, 0, 0);
    oa_mod_s(&b, OA('f','t','a','3'), "hand,left", false, 0, 0);
    oa_mod_s(&b, OA('f','t','a','4'), "hand,right", false, 0, 0);
    oa_mod_s(&b, OA('f','t','a','5'), "head", false, 0, 0);
    oa_mod_s(&b, OA('f','e','f','t'), "origin", false, 0, 0);
    oa_mod_i(&b, OA('f','s','p','d'), 2, false, 0, 0);
    oa_mod_s(&b, OA('f','r','a','c'), "undead", false, 0, 0);

    reset_entities(); setup_test_world();
    slkTestData_t *rows = parse_slk_string(buff_slk), *old = G_SetSLKRows("AbilityBuffData", rows);
    T_ASSERT(G_TestPushAbilityConfig(buff_cfg));
    mapTrigStr_t ts = { .id = 9, .text = "Storm Cloud" };
    mapTrigStr_t *saved_ts = level.mapinfo->strings;
    ((mapInfo_t *)level.mapinfo)->strings = &ts;
    uint32_t saved_no = world.info.num_originalBuffs, saved_nc = world.info.num_userCreatedBuffs;
    unitData_t *saved_o = world.info.originalBuffs, *saved_c = world.info.userCreatedBuffs;
    world.info.num_originalBuffs = world.info.num_userCreatedBuffs = 0;
    world.info.originalBuffs = world.info.userCreatedBuffs = NULL;

    oa_read_archive("oa-w3h.mpq", "war3map.w3h", &b, CM_ReadBuffs);
    G_SetMapAbilityOverrides(&world.info);

    /* Original BQa1: explicit empty ftat clears TargetArt instead of falling back; feff/frac apply. */
    T_STREQ(FindConfigValue("BQa1", "Bufftip"), "OrigAura");
    T_STREQ(FindConfigValue("BQa1", "TargetArt"), "");
    T_ASSERT(G_AbilityBuffData(OA('B','Q','a','1'))->isEffect);
    T_STREQ(G_AbilityBuffData(OA('B','Q','a','1'))->race, "orc");
    /* Custom B001 inherits stock BQa1, not edited original. */
    T_EQ(G_AbilityBuffData(OA('B','0','0','1'))->id, OA('B','0','0','1'));
    T_ASSERT(!G_AbilityBuffData(OA('B','0','0','1'))->isEffect);
    T_STREQ(G_AbilityBuffData(OA('B','0','0','1'))->race, "human");
    T_STREQ(FindConfigValue("B001", "Bufftip"), "Devotion Aura");
    T_STREQ(FindConfigValue("B001", "TargetArt"), "BaseTarget.mdx");
    /* Effect X001 (non-'B' rawcode!) resolves all profile fields, TRIGSTR, and AbilityBuffData row. */
    T_EQ(G_AbilityBuffData(OA('X','0','0','1'))->id, OA('X','0','0','1'));
    T_ASSERT(G_AbilityBuffData(OA('X','0','0','1'))->isEffect);
    T_STREQ(G_AbilityBuffData(OA('X','0','0','1'))->race, "undead");
    T_STREQ(FindConfigValue("X001", "EditorName"), "Storm Cloud");
    T_STREQ(FindConfigValue("X001", "EditorSuffix"), "(Custom)");
    T_STREQ(FindConfigValue("X001", "LightningEffect"), "FORK");
    T_STREQ(FindConfigValue("X001", "Missilespeed"), "1200");
    T_STREQ(FindConfigValue("X001", "Missilearc"), "0.25");
    T_STREQ(FindConfigValue("X001", "MissileHoming"), "1");
    T_STREQ(FindConfigValue("X001", "Targetattach3"), "hand,left");
    T_STREQ(FindConfigValue("X001", "Targetattach4"), "hand,right");
    T_STREQ(FindConfigValue("X001", "Targetattach5"), "head");
    T_STREQ(FindConfigValue("X001", "Effectattach"), "origin");
    T_STREQ(FindConfigValue("X001", "Spelldetail"), "2");
    T_STREQ(FindConfigValue("X001", "EffectArt"), "BaseCloud.mdx");

    G_SetMapAbilityOverrides(NULL);
    oa_free_objs(&world.info.num_originalBuffs, &world.info.originalBuffs);
    oa_free_objs(&world.info.num_userCreatedBuffs, &world.info.userCreatedBuffs);
    world.info.num_originalBuffs = saved_no; world.info.originalBuffs = saved_o;
    world.info.num_userCreatedBuffs = saved_nc; world.info.userCreatedBuffs = saved_c;
    ((mapInfo_t *)level.mapinfo)->strings = saved_ts;
    G_TestPopAbilityConfig();
    free_slk_rows(G_SetSLKRows("AbilityBuffData", old));
    free_slk_rows(rows);
}

/* 5. war3map.w3b: all 24 previously dropped DestructableMetaData fields, fixedRot float,
 * TRIGSTR bnam in GetDestructableName, and stock-base inheritance. */
TEST(wc3_object_overrides_audit, w3b_destructables_all_24_missing_fields_fixedrot_and_stock_inherit) {
    static char const dest_slk[] =
        "ID;PWXL;N;E\nB;X6;Y2;D0\n"
        "C;Y1;X1;K\"DestructableID\"\nC;Y1;X2;K\"Name\"\nC;Y1;X3;K\"HP\"\n"
        "C;Y1;X4;K\"fixedRot\"\nC;Y1;X5;K\"selectable\"\nC;Y1;X6;K\"selcircsize\"\n"
        "C;Y2;X1;K\"LTlt\"\nC;Y2;X2;K\"Summer Tree Wall\"\nC;Y2;X3;K50\n"
        "C;Y2;X4;K-1\nC;Y2;X5;K0\nC;Y2;X6;K100\nE\n";
    oaBuf_t b = { 0 };
    oa_u32(&b, 2);
    /* Original LTlt edited (bnam=TRIGSTR_7, bhps=1234.0). */
    oa_u32(&b, 1);
    oa_u32(&b, OA('L','T','l','t')); oa_u32(&b, 0); oa_u32(&b, 2);
    oa_mod_s(&b, OA('b','n','a','m'), "TRIGSTR_7", false, 0, 0);
    oa_mod_f(&b, OA('b','h','p','s'), 1234.0f, false, 0, 0);
    /* Custom B000 (0 mods -> stock LTlt) + Custom B001 (all 24 newly wired fields). */
    oa_u32(&b, 2);
    oa_u32(&b, OA('L','T','l','t')); oa_u32(&b, OA('B','0','0','0')); oa_u32(&b, 0);
    oa_u32(&b, OA('L','T','l','t')); oa_u32(&b, OA('B','0','0','1')); oa_u32(&b, 24);
    oa_mod_s(&b, OA('b','s','u','f'), "(Wall)", false, 0, 0);
    oa_mod_i(&b, OA('b','t','s','p'), 1, false, 0, 0);
    oa_mod_i(&b, OA('b','l','i','t'), 1, false, 0, 0);
    oa_mod_i(&b, OA('b','f','l','o'), 1, false, 0, 0);
    oa_mod_i(&b, OA('b','u','c','h'), 1, false, 0, 0);
    oa_mod_i(&b, OA('b','c','p','d'), 1, false, 0, 0);
    oa_mod_i(&b, OA('b','c','l','h'), 2, false, 0, 0);
    oa_mod_f(&b, OA('b','f','x','r'), 270.0f, false, 0, 0);
    oa_mod_i(&b, OA('b','c','p','r'), 1, false, 0, 0);
    oa_mod_f(&b, OA('b','f','r','a'), 128.0f, false, 0, 0);
    oa_mod_i(&b, OA('b','f','v','i'), 1, false, 0, 0);
    oa_mod_i(&b, OA('b','s','m','m'), 1, false, 0, 0);
    oa_mod_i(&b, OA('b','m','m','r'), 11, false, 0, 0);
    oa_mod_i(&b, OA('b','m','m','g'), 22, false, 0, 0);
    oa_mod_i(&b, OA('b','m','m','b'), 33, false, 0, 0);
    oa_mod_i(&b, OA('b','u','m','m'), 1, false, 0, 0);
    oa_mod_i(&b, OA('b','b','u','t'), 15, false, 0, 0);
    oa_mod_i(&b, OA('b','r','e','t'), 12, false, 0, 0);
    oa_mod_i(&b, OA('b','r','e','g'), 40, false, 0, 0);
    oa_mod_i(&b, OA('b','r','e','l'), 25, false, 0, 0);
    oa_mod_i(&b, OA('b','u','s','r'), 1, false, 0, 0);
    oa_mod_i(&b, OA('b','g','s','e'), 1, false, 0, 0);
    oa_mod_f(&b, OA('b','g','s','c'), 240.0f, false, 0, 0);
    oa_mod_s(&b, OA('b','g','p','m'), "Port.mdx", false, 0, 0);

    reset_entities(); setup_test_world();
    slkTestData_t *rows = parse_slk_string(dest_slk), *old = G_SetSLKRows("DestructableData", rows);
    mapTrigStr_t ts = { .id = 7, .text = "OrigTree" };
    mapTrigStr_t *saved_ts = level.mapinfo->strings;
    ((mapInfo_t *)level.mapinfo)->strings = &ts;
    uint32_t saved_no = world.info.num_originalDestructables, saved_nc = world.info.num_userCreatedDestructables;
    unitData_t *saved_o = world.info.originalDestructables, *saved_c = world.info.userCreatedDestructables;
    world.info.num_originalDestructables = world.info.num_userCreatedDestructables = 0;
    world.info.originalDestructables = world.info.userCreatedDestructables = NULL;

    oa_read_archive("oa-w3b.mpq", "war3map.w3b", &b, CM_ReadDestructables);
    G_SetMapUnitOverrides(&world.info);

    /* Custom B000 starts from stock LTlt (HP=50, Name="Summer Tree Wall", fixedRot=-1). */
    DestructableData_t const *d0 = G_DestructableData(OA('B','0','0','0'));
    T_FEQ(d0->maxHealth, 50.0f, 0.001f);
    T_STREQ(d0->displayName, "Summer Tree Wall");
    T_FEQ(d0->fixedRot, -1.0f, 0.001f);
    /* G_DestructableName resolves TRIGSTR_ for bnam. */
    {
        edict_t e = { .class_id = OA('L','T','l','t') };
        char nbuf[64];
        G_BindEntityData(&e);
        T_STREQ(G_DestructableName(&e, nbuf, sizeof(nbuf)), "OrigTree");
    }
    /* All 24 newly wired w3b fields land on B001. */
    DestructableData_t const *d1 = G_DestructableData(OA('B','0','0','1'));
    T_STREQ(d1->EditorSuffix, "(Wall)");
    T_ASSERT(d1->tilesetSpecific && d1->lightweight && d1->fatLOS && d1->useClickHelper && d1->canPlaceDead);
    T_FEQ(d1->cliffHeight, 2.0f, 0.001f);
    T_FEQ(d1->fixedRot, 270.0f, 0.001f);
    T_ASSERT(d1->canPlaceRandScale && d1->fogVisible && d1->showInMM && d1->useMMColor && d1->selectable);
    T_FEQ(d1->fogRadius, 128.0f, 0.001f);
    T_EQ(d1->MMRed, 11); T_EQ(d1->MMGreen, 22); T_EQ(d1->MMBlue, 33);
    T_EQ(d1->buildTime, 15); T_EQ(d1->repairTime, 12); T_EQ(d1->goldRep, 40); T_EQ(d1->lumberRep, 25);
    T_STREQ(d1->UserList, "1");
    T_FEQ(d1->selcircsize, 240.0f, 0.001f);
    T_STREQ(d1->portraitmodel, "Port.mdx");

    G_SetMapUnitOverrides(NULL);
    oa_free_objs(&world.info.num_originalDestructables, &world.info.originalDestructables);
    oa_free_objs(&world.info.num_userCreatedDestructables, &world.info.userCreatedDestructables);
    world.info.num_originalDestructables = saved_no; world.info.originalDestructables = saved_o;
    world.info.num_userCreatedDestructables = saved_nc; world.info.userCreatedDestructables = saved_c;
    ((mapInfo_t *)level.mapinfo)->strings = saved_ts;
    free_slk_rows(G_SetSLKRows("DestructableData", old));
    free_slk_rows(rows);
}

/* 6. war3map.w3d: all 35 DoodadMetaData fields including variation-indexed dvr1/dvg1/dvb1,
 * pathTex/walkable/floats/showInFog/animInFog/fixedRot/defScale/soundLoop/shadow, and stock inherit. */
TEST(wc3_object_overrides_audit, w3d_doodads_all_35_fields_and_variation_tints) {
    static char const dood_slk[] =
        "ID;PWXL;N;E\nB;X5;Y2;D0\n"
        "C;Y1;X1;K\"doodID\"\nC;Y1;X2;K\"file\"\nC;Y1;X3;K\"numVar\"\nC;Y1;X4;K\"showInFog\"\nC;Y1;X5;K\"animInFog\"\n"
        "C;Y2;X1;K\"LOfl\"\nC;Y2;X2;K\"Base.mdx\"\nC;Y2;X3;K2\nC;Y2;X4;K1\nC;Y2;X5;K1\nE\n";
    oaBuf_t b = { 0 };
    oa_u32(&b, 2);
    /* Original LOfl edited (dvar=4, dshf=0). */
    oa_u32(&b, 1);
    oa_u32(&b, OA('L','O','f','l')); oa_u32(&b, 0); oa_u32(&b, 2);
    oa_mod_i(&b, OA('d','v','a','r'), 4, true, 0, 0);
    oa_mod_i(&b, OA('d','s','h','f'), 0, true, 0, 0);
    /* Custom D000 (0 mods -> stock LOfl) + Custom D001 (35 fields + variation 2 tints). */
    oa_u32(&b, 2);
    oa_u32(&b, OA('L','O','f','l')); oa_u32(&b, OA('D','0','0','0')); oa_u32(&b, 0);
    oa_u32(&b, OA('L','O','f','l')); oa_u32(&b, OA('D','0','0','1')); oa_u32(&b, 35);
    oa_mod_s(&b, OA('d','n','a','m'), "Torch", true, 0, 0);
    oa_mod_s(&b, OA('d','c','a','t'), "O", true, 0, 0);
    oa_mod_s(&b, OA('d','t','i','l'), "L,F", true, 0, 0);
    oa_mod_i(&b, OA('d','t','s','p'), 1, true, 0, 0);
    oa_mod_s(&b, OA('d','f','i','l'), "Custom.mdx", true, 0, 0);
    oa_mod_s(&b, OA('d','s','n','d'), "FireLoop", true, 0, 0);
    oa_mod_f(&b, OA('d','s','e','l'), 64.0f, true, 0, 0);
    oa_mod_f(&b, OA('d','d','e','s'), 1.5f, true, 0, 0);
    oa_mod_f(&b, OA('d','m','i','s'), 0.5f, true, 0, 0);
    oa_mod_f(&b, OA('d','m','a','s'), 2.5f, true, 0, 0);
    oa_mod_i(&b, OA('d','c','p','r'), 1, true, 0, 0);
    oa_mod_i(&b, OA('d','u','c','h'), 1, true, 0, 0);
    oa_mod_i(&b, OA('d','i','m','c'), 1, true, 0, 0);
    oa_mod_f(&b, OA('d','m','a','p'), 0.3f, true, 0, 0);
    oa_mod_f(&b, OA('d','m','a','r'), 0.4f, true, 0, 0);
    oa_mod_f(&b, OA('d','v','i','s'), 96.0f, true, 0, 0);
    oa_mod_i(&b, OA('d','w','l','k'), 1, true, 0, 0);
    oa_mod_i(&b, OA('d','v','a','r'), 3, true, 0, 0);
    oa_mod_i(&b, OA('d','o','n','c'), 1, true, 0, 0);
    oa_mod_i(&b, OA('d','o','n','w'), 1, true, 0, 0);
    oa_mod_i(&b, OA('d','f','l','t'), 1, true, 0, 0);
    oa_mod_i(&b, OA('d','s','h','d'), 1, true, 0, 0);
    oa_mod_i(&b, OA('d','s','h','f'), 0, true, 0, 0);
    oa_mod_i(&b, OA('d','a','n','f'), 0, true, 0, 0);
    oa_mod_f(&b, OA('d','f','x','r'), 90.0f, true, 0, 0);
    oa_mod_s(&b, OA('d','p','t','x'), "PathTextures\\2x2Default.tga", true, 0, 0);
    oa_mod_i(&b, OA('d','s','m','m'), 1, true, 0, 0);
    oa_mod_i(&b, OA('d','u','m','c'), 1, true, 0, 0);
    oa_mod_i(&b, OA('d','m','m','r'), 10, true, 0, 0);
    oa_mod_i(&b, OA('d','m','m','g'), 20, true, 0, 0);
    oa_mod_i(&b, OA('d','m','m','b'), 30, true, 0, 0);
    oa_mod_i(&b, OA('d','v','r','1'), 111, true, 2, 0);
    oa_mod_i(&b, OA('d','v','g','1'), 122, true, 2, 0);
    oa_mod_i(&b, OA('d','v','b','1'), 133, true, 2, 0);
    oa_mod_i(&b, OA('d','u','s','r'), 1, true, 0, 0);

    reset_entities(); setup_test_world();
    slkTestData_t *rows = parse_slk_string(dood_slk), *old = G_SetSLKRows("Doodads", rows);
    uint32_t saved_no = world.info.num_originalDoodads, saved_nc = world.info.num_userCreatedDoodads;
    unitData_t *saved_o = world.info.originalDoodads, *saved_c = world.info.userCreatedDoodads;
    world.info.num_originalDoodads = world.info.num_userCreatedDoodads = 0;
    world.info.originalDoodads = world.info.userCreatedDoodads = NULL;

    oa_read_archive("oa-w3d.mpq", "war3map.w3d", &b, CM_ReadDoodadOverrides);
    G_SetMapUnitOverrides(&world.info);

    /* Custom D000 keeps stock LOfl numVar=2, showInFog=1, default white vertex tints. */
    Doodads_t const *d0 = G_Doodad(OA('D','0','0','0'));
    T_EQ(d0->numVar, 2);
    T_ASSERT(d0->showInFog);
    T_EQ(d0->vert[0][0], 255);
    /* Custom D001 receives all 35 DoodadMetaData fields including variation 2 vertex color. */
    Doodads_t const *d1 = G_Doodad(OA('D','0','0','1'));
    T_STREQ(d1->Name, "Torch");
    T_STREQ(d1->category, "O");
    T_STREQ(d1->tilesets, "L,F");
    T_ASSERT(d1->tilesetSpecific && d1->canPlaceRandScale && d1->useClickHelper && d1->ignoreModelClick);
    T_STREQ(d1->file, "Custom.mdx");
    T_STREQ(d1->soundLoop, "FireLoop");
    T_FEQ(d1->selSize, 64.0f, 0.001f);
    T_FEQ(d1->defScale, 1.5f, 0.001f);
    T_FEQ(d1->minScale, 0.5f, 0.001f);
    T_FEQ(d1->maxScale, 2.5f, 0.001f);
    T_FEQ(d1->maxPitch, 0.3f, 0.001f);
    T_FEQ(d1->maxRoll, 0.4f, 0.001f);
    T_FEQ(d1->visRadius, 96.0f, 0.001f);
    T_ASSERT(d1->walkable && d1->onCliffs && d1->onWater && d1->floats);
    T_EQ(d1->numVar, 3);
    T_STREQ(d1->shadow, "1");
    T_ASSERT(!d1->showInFog && !d1->animInFog);
    T_FEQ(d1->fixedRot, 90.0f, 0.001f);
    T_STREQ(d1->pathTex, "PathTextures\\2x2Default.tga");
    T_ASSERT(d1->showInMM && d1->useMMColor);
    T_EQ(d1->MMRed, 10); T_EQ(d1->MMGreen, 20); T_EQ(d1->MMBlue, 30);
    T_EQ(d1->vert[0][0], 255);
    T_EQ(d1->vert[1][0], 111); T_EQ(d1->vert[1][1], 122); T_EQ(d1->vert[1][2], 133);
    T_STREQ(d1->UserList, "1");

    G_SetMapUnitOverrides(NULL);
    oa_free_objs(&world.info.num_originalDoodads, &world.info.originalDoodads);
    oa_free_objs(&world.info.num_userCreatedDoodads, &world.info.userCreatedDoodads);
    world.info.num_originalDoodads = saved_no; world.info.originalDoodads = saved_o;
    world.info.num_userCreatedDoodads = saved_nc; world.info.userCreatedDoodads = saved_c;
    free_slk_rows(G_SetSLKRows("Doodads", old));
    free_slk_rows(rows);
}

/* 7. RoC SLK column aliases (ItemData.itemClass, DestructableData.name), w3d v1 simple layout,
 * explicit zero clears (igol=0, amcs=0, acdn=0, bwal=0, dwlk=0), and G_AbilityStringLevelField. */
TEST(wc3_object_overrides_audit, roc_aliases_explicit_zero_w3d_v1_and_ability_string_fields) {
    static char const roc_item[] =
        "ID;PWXL;N;E\nB;X4;Y2;D0\n"
        "C;Y1;X1;K\"itemID\"\nC;Y1;X2;K\"itemClass\"\nC;Y1;X3;K\"goldcost\"\nC;Y1;X4;K\"file\"\n"
        "C;Y2;X1;K\"pghe\"\nC;Y2;X2;K\"Charged\"\nC;Y2;X3;K150\nC;Y2;X4;K\"item.mdx\"\nE\n";
    static char const roc_dest[] =
        "ID;PWXL;N;E\nB;X3;Y2;D0\n"
        "C;Y1;X1;K\"DestructableID\"\nC;Y1;X2;K\"name\"\nC;Y1;X3;K\"walkable\"\n"
        "C;Y2;X1;K\"LTbr\"\nC;Y2;X2;K\"RoC Bridge\"\nC;Y2;X3;K1\nE\n";
    static char const roc_dood[] =
        "ID;PWXL;N;E\nB;X3;Y2;D0\n"
        "C;Y1;X1;K\"doodID\"\nC;Y1;X2;K\"file\"\nC;Y1;X3;K\"walkable\"\n"
        "C;Y2;X1;K\"LOfl\"\nC;Y2;X2;K\"Base.mdx\"\nC;Y2;X3;K1\nE\n";
    static char const abil_slk[] =
        "ID;PWXL;N;E\nB;X7;Y2;D0\n"
        "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"Cost1\"\nC;Y1;X4;K\"Cool1\"\n"
        "C;Y1;X5;K\"UnitID1\"\nC;Y1;X6;K\"BuffID1\"\nC;Y1;X7;K\"EfctID1\"\n"
        "C;Y2;X1;K\"AHwe\"\nC;Y2;X2;K\"AHwe\"\nC;Y2;X3;K125\nC;Y2;X4;K20\n"
        "C;Y2;X5;K\"hwat\"\nC;Y2;X6;K\"BHwe\"\nC;Y2;X7;K\"Xclf\"\nE\n";
    oaBuf_t bt = { 0 }, bb = { 0 }, bd = { 0 }, ba = { 0 };
    /* w3t: zero goldcost + icla override */
    oa_u32(&bt, 2); oa_u32(&bt, 1);
    oa_u32(&bt, OA('p','g','h','e')); oa_u32(&bt, 0); oa_u32(&bt, 2);
    oa_mod_i(&bt, OA('i','g','o','l'), 0, false, 0, 0);
    oa_mod_s(&bt, OA('i','c','l','a'), "Permanent", false, 0, 0);
    oa_u32(&bt, 0);
    /* w3b: bwal=0 clears walkable */
    oa_u32(&bb, 2); oa_u32(&bb, 1);
    oa_u32(&bb, OA('L','T','b','r')); oa_u32(&bb, 0); oa_u32(&bb, 1);
    oa_mod_i(&bb, OA('b','w','a','l'), 0, false, 0, 0);
    oa_u32(&bb, 0);
    /* w3d v1 (simple layout): dwlk=0 + dvr1=77 */
    oa_u32(&bd, 1); oa_u32(&bd, 1);
    oa_u32(&bd, OA('L','O','f','l')); oa_u32(&bd, 0); oa_u32(&bd, 2);
    oa_mod_i(&bd, OA('d','w','l','k'), 0, false, 0, 0);
    oa_mod_i(&bd, OA('d','v','r','1'), 77, false, 0, 0);
    oa_u32(&bd, 0);
    /* w3a: amcs=0, acdn=0, Hwe1="hfoo" */
    oa_u32(&ba, 2); oa_u32(&ba, 1);
    oa_u32(&ba, OA('A','H','w','e')); oa_u32(&ba, 0); oa_u32(&ba, 3);
    oa_mod_i(&ba, OA('a','m','c','s'), 0, true, 1, 0);
    oa_mod_f(&ba, OA('a','c','d','n'), 0.0f, true, 1, 0);
    oa_mod_s(&ba, OA('H','w','e','1'), "hfoo", true, 1, 0);
    oa_u32(&ba, 0);

    reset_entities(); setup_test_world();
    slkTestData_t *ri = parse_slk_string(roc_item), *oi = G_SetSLKRows("ItemData", ri);
    slkTestData_t *rb = parse_slk_string(roc_dest), *ob = G_SetSLKRows("DestructableData", rb);
    slkTestData_t *rd = parse_slk_string(roc_dood), *od = G_SetSLKRows("Doodads", rd);
    slkTestData_t *ra = parse_slk_string(abil_slk), *oa_slk = G_SetSLKRows("AbilityData", ra);
    uint32_t s_oi = world.info.num_originalItems, s_ci = world.info.num_userCreatedItems;
    uint32_t s_ob = world.info.num_originalDestructables, s_cb = world.info.num_userCreatedDestructables;
    uint32_t s_od = world.info.num_originalDoodads, s_cd = world.info.num_userCreatedDoodads;
    uint32_t s_oa = world.info.num_originalAbilities, s_ca = world.info.num_userCreatedAbilities;
    unitData_t *p_oi = world.info.originalItems, *p_ci = world.info.userCreatedItems;
    unitData_t *p_ob = world.info.originalDestructables, *p_cb = world.info.userCreatedDestructables;
    unitData_t *p_od = world.info.originalDoodads, *p_cd = world.info.userCreatedDoodads;
    unitData_t *p_oa = world.info.originalAbilities, *p_ca = world.info.userCreatedAbilities;
    world.info.num_originalItems = world.info.num_userCreatedItems = 0;
    world.info.originalItems = world.info.userCreatedItems = NULL;
    world.info.num_originalDestructables = world.info.num_userCreatedDestructables = 0;
    world.info.originalDestructables = world.info.userCreatedDestructables = NULL;
    world.info.num_originalDoodads = world.info.num_userCreatedDoodads = 0;
    world.info.originalDoodads = world.info.userCreatedDoodads = NULL;
    world.info.num_originalAbilities = world.info.num_userCreatedAbilities = 0;
    world.info.originalAbilities = world.info.userCreatedAbilities = NULL;

    oa_read_archive("oa-roc-w3t.mpq", "war3map.w3t", &bt, CM_ReadItems);
    oa_read_archive("oa-roc-w3b.mpq", "war3map.w3b", &bb, CM_ReadDestructables);
    oa_read_archive("oa-roc-w3d.mpq", "war3map.w3d", &bd, CM_ReadDoodadOverrides);
    oa_read_archive("oa-roc-w3a.mpq", "war3map.w3a", &ba, CM_ReadAbilities);
    G_SetMapUnitOverrides(&world.info);
    G_SetMapAbilityOverrides(&world.info);

    T_EQ(G_ItemData(OA('p','g','h','e'))->goldcost, 0);
    T_STREQ(G_ItemData(OA('p','g','h','e'))->itemClass, "Permanent");
    T_STREQ(G_DestructableData(OA('L','T','b','r'))->displayName, "RoC Bridge");
    T_ASSERT(!G_DestructableData(OA('L','T','b','r'))->walkable);
    T_ASSERT(!G_Doodad(OA('L','O','f','l'))->walkable);
    T_EQ(G_Doodad(OA('L','O','f','l'))->vert[0][0], 77);
    T_FEQ(G_AbilityLevel(OA('A','H','w','e'), 1)->cost, 0.0f, 0.001f);
    T_FEQ(G_AbilityLevel(OA('A','H','w','e'), 1)->cool, 0.0f, 0.001f);
    T_EQ(G_AbilityLevel(OA('A','H','w','e'), 1)->unitID, OA('h','f','o','o'));
    {
        cstring_t val = NULL;
        T_ASSERT(G_AbilityStringLevelField(OA('A','H','w','e'), OA('H','w','e','1'), 1, &val));
        T_STREQ(val, "hfoo");
    }

    G_SetMapUnitOverrides(NULL);
    G_SetMapAbilityOverrides(NULL);
    oa_free_objs(&world.info.num_originalItems, &world.info.originalItems);
    oa_free_objs(&world.info.num_userCreatedItems, &world.info.userCreatedItems);
    oa_free_objs(&world.info.num_originalDestructables, &world.info.originalDestructables);
    oa_free_objs(&world.info.num_userCreatedDestructables, &world.info.userCreatedDestructables);
    oa_free_objs(&world.info.num_originalDoodads, &world.info.originalDoodads);
    oa_free_objs(&world.info.num_userCreatedDoodads, &world.info.userCreatedDoodads);
    oa_free_objs(&world.info.num_originalAbilities, &world.info.originalAbilities);
    oa_free_objs(&world.info.num_userCreatedAbilities, &world.info.userCreatedAbilities);
    world.info.num_originalItems = s_oi; world.info.originalItems = p_oi;
    world.info.num_userCreatedItems = s_ci; world.info.userCreatedItems = p_ci;
    world.info.num_originalDestructables = s_ob; world.info.originalDestructables = p_ob;
    world.info.num_userCreatedDestructables = s_cb; world.info.userCreatedDestructables = p_cb;
    world.info.num_originalDoodads = s_od; world.info.originalDoodads = p_od;
    world.info.num_userCreatedDoodads = s_cd; world.info.userCreatedDoodads = p_cd;
    world.info.num_originalAbilities = s_oa; world.info.originalAbilities = p_oa;
    world.info.num_userCreatedAbilities = s_ca; world.info.userCreatedAbilities = p_ca;
    free_slk_rows(G_SetSLKRows("AbilityData", oa_slk)); free_slk_rows(ra);
    free_slk_rows(G_SetSLKRows("Doodads", od)); free_slk_rows(rd);
    free_slk_rows(G_SetSLKRows("DestructableData", ob)); free_slk_rows(rb);
    free_slk_rows(G_SetSLKRows("ItemData", oi)); free_slk_rows(ri);
}

#endif
