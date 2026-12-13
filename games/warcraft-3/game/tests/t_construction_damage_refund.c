#ifdef BZ_TESTS
/*
 * t_construction_damage_refund.c — a damaged building under construction refunds less, as 1.29.2 measures it
 * (tools/parity/probes/construct-refund.j, docs/games/warcraft-3/building-construction.md#cancel-refund-rates).
 *
 * Units\MiscGame.txt's ConstructionDamageRefundPenalty=1 takes the share of the site's full life that damage took
 * while it was built off the refund: paid * ConstructionRefundRate * (1 - damage / max life), the share in single
 * precision and the product rounded down. A Barracks (160 gold, 60 lumber, 1500 life) hit for 300 gives back 95 and
 * 35, not 120 and 45; two hits of 150 count as one of 300; healing gives nothing back, and life a script takes takes
 * nothing. An Altar (180 and 50, 900 life) hit for 175 gives back 108 and 30: the 37.5 lumber is not rounded before the
 * penalty. With the key at 0 a damaged site refunds as an undamaged one.
 */
#include "../g_local.h"
#include "shared/test.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
slkTestData_t *parse_slk_string(char const *slk_text);
void free_slk_rows(slkTestData_t *rows);
void reset_entities(void);
void setup_test_world(void);

enum {
    CD_BARRACKS = MAKEFOURCC('h','b','a','r'),
    CD_ALTAR = MAKEFOURCC('h','a','l','t'),
    CD_FOOTMAN = MAKEFOURCC('h','f','o','o'),
};

/* 1.29.2's Barracks and Altar of Kings: price and full life. */
static const char cd_balance_slk[] =
    "ID;PWXL;N;E\nB;X6;Y4;D0\n"
    "C;X1;Y1;K\"unitBalanceID\"\nC;X2;K\"goldcost\"\nC;X3;K\"lumbercost\"\nC;X4;K\"HP\"\nC;X5;K\"bldtm\"\nC;X6;K\"isbldg\"\n"
    "C;X1;Y2;K\"hbar\"\nC;X2;K160\nC;X3;K60\nC;X4;K1500\nC;X5;K60\nC;X6;K1\n"
    "C;X1;Y3;K\"halt\"\nC;X2;K180\nC;X3;K50\nC;X4;K900\nC;X5;K60\nC;X6;K1\n"
    "C;X1;Y4;K\"hfoo\"\nC;X2;K135\nC;X3;K0\nC;X4;K420\nC;X5;K20\nE\n";
static const char cd_misc_stock[] = "[Misc]\nConstructionRefundRate=0.75\nConstructionDamageRefundPenalty=1\n";
static const char cd_misc_off[] = "[Misc]\nConstructionRefundRate=0.75\nConstructionDamageRefundPenalty=0\n";
static const char cd_misc_half[] = "[Misc]\nConstructionRefundRate=0.5\nConstructionDamageRefundPenalty=1\n";

/* The swapped-in tables of one test, what they replaced, player 0 and an enemy Footman that does the damage. */
typedef struct {
    slkTestData_t *balance, *old_balance;
    stbIniCache_t old_misc;
    gameClient_t *client;
    edict_t *hitter;
} cdFix_t;

static edict_t *cd_unit(uint32_t class_id, uint32_t player, float life) {
    edict_t *unit = alloc_test_unit(class_id, 0, 0);
    unit->s.player = player;
    unit->svflags |= SVF_MONSTER;
    unit->stand = unit_stand;
    unit->health.value = unit->health.max_value = life;
    gi.LinkEntity(unit);
    return unit;
}

static cdFix_t cd_install(cstring_t misc) {
    cdFix_t f = { parse_slk_string(cd_balance_slk), .client = &game.clients[0] };
    reset_entities();
    setup_test_world();
    f.old_balance = G_SetSLKRows("UnitBalance", f.balance);
    f.old_misc = game.config.misc;
    game.config.misc = (stbIniCache_t){0};
    Stb_IniCacheLoadBuffer(&game.config.misc, misc);
    f.client->ps.number = 0;
    f.hitter = cd_unit(CD_FOOTMAN, 1, 420.0f);
    return f;
}

static void cd_restore(cdFix_t f) {
    reset_entities();
    Stb_IniCacheFree(&game.config.misc);
    game.config.misc = f.old_misc;
    G_SetSLKRows("UnitBalance", f.old_balance);
    free_slk_rows(f.balance);
}

/* A building under construction with `life` of `max` hit points, paid `gold` and `lumber` by player 0. */
static edict_t *cd_site(uint32_t class_id, float life, float max, int32_t gold, int32_t lumber) {
    edict_t *building = cd_unit(class_id, 0, max);
    construction_t *site;
    building->s.flags |= EF_BUILDING;
    building->health.value = life;
    site = G_AddConstruction(building);
    site->paid = true;
    site->payer = 0;
    site->gold = gold;
    site->lumber = lumber;
    return building;
}

/* Cancels the site with an empty purse; the refund is what the purse then holds. */
static void cd_cancel(cdFix_t const *f, edict_t *building, int32_t *gold, int32_t *lumber) {
    f->client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = f->client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 0;
    T_ASSERT(G_CancelStructureConstruction(building));
    *gold = (int32_t)f->client->ps.stats[PLAYERSTATE_RESOURCE_GOLD];
    *lumber = (int32_t)f->client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER];
}

/* Each Barracks of the probe, 1500 life, at about 900 when cancelled: undamaged 120 and 45, hit for 150 107 and 40,
 * for 300 95 and 35, for 750 60 and 22, for 900 47 and 17. */
TEST(wc3_construction_damage_refund, damage_taken_shrinks_the_refund) {
    static struct { int hit, gold, lumber; } const cases[] = {
        { 0, 120, 45 },
        { 150, 107, 40 },
        { 300, 95, 35 },
        { 750, 60, 22 },
        { 900, 47, 17 },
    };
    cdFix_t f = cd_install(cd_misc_stock);
    int32_t gold, lumber;
    FOR_LOOP(i, sizeof(cases) / sizeof(cases[0])) {
        edict_t *site = cd_site(CD_BARRACKS, 1000.0f, 1500.0f, 160, 60);
        if (cases[i].hit) T_Damage(site, f.hitter, cases[i].hit);
        cd_cancel(&f, site, &gold, &lumber);
        T_EQ(gold, cases[i].gold);
        T_EQ(lumber, cases[i].lumber);
    }
    cd_restore(f);
}

/* Two hits of 150 cost what one of 300 does, and life given back afterwards does not undo it; life a script takes
 * (SetWidgetLife) costs nothing. */
TEST(wc3_construction_damage_refund, damage_adds_up_and_healing_gives_nothing_back) {
    cdFix_t f = cd_install(cd_misc_stock);
    edict_t *twice = cd_site(CD_BARRACKS, 1000.0f, 1500.0f, 160, 60), *healed = cd_site(CD_BARRACKS, 1000.0f, 1500.0f, 160, 60);
    edict_t *scripted = cd_site(CD_BARRACKS, 1000.0f, 1500.0f, 160, 60);
    int32_t gold, lumber;
    T_Damage(twice, f.hitter, 150);
    T_Damage(twice, f.hitter, 150);
    cd_cancel(&f, twice, &gold, &lumber);
    T_EQ(gold, 95);
    T_EQ(lumber, 35);
    T_Damage(healed, f.hitter, 300);
    G_SetHealth(healed, 1000.0f);
    cd_cancel(&f, healed, &gold, &lumber);
    T_EQ(gold, 95);
    T_EQ(lumber, 35);
    G_SetHealth(scripted, 500.0f);
    cd_cancel(&f, scripted, &gold, &lumber);
    T_EQ(gold, 120);
    T_EQ(lumber, 45);
    cd_restore(f);
}

/* The Altar's 37.5 lumber takes the penalty before it is rounded: 37.5 * (1 - 175/900) = 30.2, so 30, where 37 first
 * would give 29. Gold: 135 * 0.806 = 108.75, so 108. */
TEST(wc3_construction_damage_refund, the_share_is_rounded_once_after_the_penalty) {
    cdFix_t f = cd_install(cd_misc_stock);
    edict_t *site = cd_site(CD_ALTAR, 700.0f, 900.0f, 180, 50);
    int32_t gold, lumber;
    T_Damage(site, f.hitter, 175);
    cd_cancel(&f, site, &gold, &lumber);
    T_EQ(gold, 108);
    T_EQ(lumber, 30);
    cd_restore(f);
}

/* The damage a site took is saved with it: a game saved after a hit of 300 and loaded refunds 95 and 35. */
TEST(wc3_construction_damage_refund, the_damage_taken_survives_save_and_load) {
    cstring_t filename = Test_TempPath("wc3-save-construction-damage.bin");
    cdFix_t f = cd_install(cd_misc_stock);
    edict_t *site = cd_site(CD_BARRACKS, 1000.0f, 1500.0f, 160, 60);
    uint32_t const number = site->s.number;
    int32_t gold, lumber;
    T_Damage(site, f.hitter, 300);
    strlcpy(level.map_path, "Maps\\Campaign\\ConstructionDamageSaveTest.w3m", sizeof(level.map_path));
    T_ASSERT(WriteGame(filename));
    G_GetConstruction(site)->damage = 0.0f;
    T_ASSERT(ReadGame(filename));
    site = g_edicts + number;
    T_NOT_NULL(G_GetConstruction(site));
    T_FEQ(G_GetConstruction(site)->damage, 300.0f, 0.001f);
    cd_cancel(&f, site, &gold, &lumber);
    T_EQ(gold, 95);
    T_EQ(lumber, 35);
    remove(filename);
    cd_restore(f);
}

/* The map's keys: at ConstructionDamageRefundPenalty=0 a site hit for 300 refunds 120 and 45 as 1.29.2 does; with
 * ConstructionRefundRate=0.5 the penalty takes its share of that rate, 160 * 0.5 * 0.8 and 60 * 0.5 * 0.8 rounded down
 * as 1.29.2 rounds them (63 and 23). */
TEST(wc3_construction_damage_refund, the_misc_keys_switch_and_scale_the_penalty) {
    cdFix_t f = cd_install(cd_misc_off);
    edict_t *site = cd_site(CD_BARRACKS, 1000.0f, 1500.0f, 160, 60);
    int32_t gold, lumber;
    T_Damage(site, f.hitter, 300);
    cd_cancel(&f, site, &gold, &lumber);
    T_EQ(gold, 120);
    T_EQ(lumber, 45);
    cd_restore(f);
    f = cd_install(cd_misc_half);
    site = cd_site(CD_BARRACKS, 1000.0f, 1500.0f, 160, 60);
    T_Damage(site, f.hitter, 300);
    cd_cancel(&f, site, &gold, &lumber);
    T_EQ(gold, 63);
    T_EQ(lumber, 23);
    cd_restore(f);
}
#endif
