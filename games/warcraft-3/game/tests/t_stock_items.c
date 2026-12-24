#ifdef BZ_TESTS
/* #3063: the stock items whose use did nothing here or something else than in 1.29.2: Wand of Mana Stealing, Amulet of
 * Recall, Ancestral Staff, Wand of Neutralization, Stuffed Penguin, and the Wand of Lightning Shield on its own user.
 * Measured with tools/parity/probes/stock-items.j, -2 and -3 (docs/games/warcraft-3/stock-item-spells.md). */
#include "t_utils.h"
#include "../skills/s_skills.h"
#include "../core/map_control.h"

/* The rows of 1.29.2, but for the counts: the Amulet brings two units and the Neutralization ends after two. */
static char const sti_ability_slk[] =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"item\"\nC;X5;K\"targs1\"\nC;X6;K\"Rng1\"\n"
    "C;X7;K\"Area1\"\nC;X8;K\"Dur1\"\nC;X9;K\"HeroDur1\"\nC;X10;K\"DataA1\"\nC;X11;K\"DataB1\"\nC;X12;K\"DataC1\"\n"
    "C;X13;K\"DataD1\"\nC;X14;K\"DataE1\"\nC;X15;K\"UnitID1\"\nC;X16;K\"BuffID1\"\n"
    "C;Y2;X1;K\"AInv\"\nC;X2;K\"AInv\"\nC;X3;K1\nC;X4;K0\nC;X5;K\"_\"\nC;X10;K6\nC;X12;K1\nC;X13;K1\nC;X14;K1\n"
    "C;Y3;X1;K\"Aste\"\nC;X2;K\"Aste\"\nC;X3;K1\nC;X4;K1\nC;X5;K\"notself\"\nC;X6;K650\nC;X10;K50\n"
    "C;Y4;X1;K\"AIrt\"\nC;X2;K\"AIrt\"\nC;X3;K1\nC;X4;K1\nC;X5;K\"ground,air,player,vuln,invu,nonancient\"\nC;X6;K99999\n"
    "C;X7;K700\nC;X10;K2\nC;X11;K1\n"
    "C;Y5;X1;K\"AIsh\"\nC;X2;K\"AIsh\"\nC;X3;K1\nC;X4;K1\nC;X5;K\"_\"\nC;X6;K800\nC;X7;K200\nC;X8;K60\nC;X9;K60\n"
    "C;X11;K2\nC;X15;K\"hfoo\"\nC;X16;K\"BIsh\"\n"
    "C;Y6;X1;K\"AIdc\"\nC;X2;K\"AIdc\"\nC;X3;K1\nC;X4;K1\nC;X5;K\"air,ground,friend,self,enemy,invu,vuln\"\nC;X6;K700\n"
    "C;X7;K400\nC;X10;K0\nC;X11;K0\nC;X12;K2\n"
    "C;Y7;X1;K\"AIpz\"\nC;X2;K\"AIha\"\nC;X3;K1\nC;X4;K1\nC;X5;K\"_\"\nC;X6;K0\nC;X7;K0\nC;X10;K0\n"
    "C;Y8;X1;K\"AIls\"\nC;X2;K\"Alsh\"\nC;X3;K1\nC;X4;K1\nC;X5;K\"ground,friend,enemy,neutral\"\nC;X6;K600\nC;X7;K160\n"
    "C;X8;K20\nC;X9;K20\nC;X10;K20\nC;X16;K\"Blsh,Blsa\"\n"
    /* The rows that tell the sides of STI_GOOD and STI_BAD (g_buff_side.c). */
    "C;Y9;X1;K\"Aivs\"\nC;X2;K\"Aivs\"\nC;X3;K1\nC;X4;K0\nC;X5;K\"air,ground,friend,self\"\nC;X16;K\"Binv\"\n"
    "C;Y10;X1;K\"Aslo\"\nC;X2;K\"Aslo\"\nC;X3;K1\nC;X4;K0\nC;X5;K\"air,ground,enemy\"\nC;X16;K\"Bslo\"\nE\n";
static char const sti_item_slk[] =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"itemID\"\nC;X2;K\"file\"\nC;X3;K\"abilList\"\nC;X4;K\"uses\"\nC;X5;K\"usable\"\nC;X6;K\"perishable\"\n"
    "C;Y2;X1;K\"I0ms\"\nC;X2;K\"item.mdl\"\nC;X3;K\"Aste\"\nC;X4;K2\nC;X5;K1\nC;X6;K1\n"
    "C;Y3;X1;K\"I0ar\"\nC;X2;K\"item.mdl\"\nC;X3;K\"AIrt\"\nC;X4;K1\nC;X5;K1\nC;X6;K1\n"
    "C;Y4;X1;K\"I0as\"\nC;X2;K\"item.mdl\"\nC;X3;K\"AIsh\"\nC;X4;K0\nC;X5;K1\nC;X6;K0\n"
    "C;Y5;X1;K\"I0wn\"\nC;X2;K\"item.mdl\"\nC;X3;K\"AIdc\"\nC;X4;K4\nC;X5;K1\nC;X6;K1\n"
    "C;Y6;X1;K\"I0pn\"\nC;X2;K\"item.mdl\"\nC;X3;K\"AIpz\"\nC;X4;K2\nC;X5;K1\nC;X6;K0\n"
    "C;Y7;X1;K\"I0ls\"\nC;X2;K\"item.mdl\"\nC;X3;K\"AIls\"\nC;X4;K3\nC;X5;K1\nC;X6;K1\nE\n";

#define STI_GOOD "Binv" // Invisibility: does its carrier good
#define STI_BAD "Bslo" // Slow: does it harm

typedef struct { slkTestData_t *rows[2], *old[2]; edict_t *hero; } stiFix_t;
static cstring_t const sti_tables[2] = { "AbilityData", "ItemData" };

static edict_t *sti_unit(uint32_t player, float x, float y) {
    edict_t *unit = alloc_test_unit(MAKEFOURCC('h','f','o','o'), x, y);
    unit->s.player = player;
    unit->svflags |= SVF_MONSTER;
    unit->targtype = TARG_GROUND;
    unit->s.model = 1;
    unit->collision = 16.0f;
    unit->health.value = unit->health.max_value = 420.0f;
    unit->mana.value = unit->mana.max_value = 0.0f;
    unit->stand = unit_stand;
    unit_stand(unit);
    return unit;
}

/* Player 0's Hero at the origin, turned east. Player 1 is its enemy. */
static void sti_begin(stiFix_t *fix) {
    static UnitAbilities_t inventory = { .abilList = "AInv" };
    char const *const text[2] = { sti_ability_slk, sti_item_slk };
    memset(fix, 0, sizeof(*fix));
    reset_entities();
    setup_test_world();
    level.time = 5000;
    memset(level.alliances, 0, sizeof(level.alliances));
    FOR_LOOP(i, 2) game.clients[i].ps.number = i, ((mapInfo_t *)level.mapinfo)->players[i].playerType = kPlayerTypeHuman;
    FOR_LOOP(i, 2) fix->rows[i] = parse_slk_string(text[i]), fix->old[i] = G_SetSLKRows(sti_tables[i], fix->rows[i]);
    T_ASSERT(G_TestPushAbilityConfig("[AIdc]\nMissilespeed=900\n"));
    fix->hero = sti_unit(0, 0, 0);
    fix->hero->class_id = MAKEFOURCC('H','p','a','l');
    fix->hero->data.UnitAbilities = &inventory;
    fix->hero->mana.max_value = 500.0f, fix->hero->mana.value = 20.0f;
    G_InitInventory(fix->hero);
}

static void sti_end(stiFix_t *fix) {
    reset_entities();
    G_TestPopAbilityConfig();
    FOR_LOOP(i, 2) G_SetSLKRows(sti_tables[i], fix->old[i]), free_slk_rows(fix->rows[i]);
}

static edict_t *sti_give(stiFix_t *fix, uint32_t id) {
    edict_t *item = SP_SpawnAtLocation(id, 0, &fix->hero->s.origin2);
    T_ASSERT(G_PickupItem(fix->hero, item));
    return item;
}

/* Lets the Hero turn and a missile fly for `frames` tenths of a second. */
static void sti_run(uint32_t frames) {
    FOR_LOOP(i, frames) level.time += FRAMETIME, level.framenum++, G_RunEntities();
}

static bool sti_at(stiFix_t *fix, edict_t *item, edict_t *target) {
    return G_OrderUseItem(fix->hero, item, &MAKE(spellTarget_t, .type = SPELL_TARGET_UNIT, .entity = target));
}

static bool sti_place(stiFix_t *fix, edict_t *item, float x, float y) {
    return G_OrderUseItem(fix->hero, item, &MAKE(spellTarget_t, .type = SPELL_TARGET_POINT, .point = { x, y }));
}

static bool sti_use(stiFix_t *fix, edict_t *item) {
    return G_OrderUseItem(fix->hero, item, &MAKE(spellTarget_t, .type = SPELL_TARGET_NONE));
}

static bool sti_has(edict_t *unit, cstring_t buff) { return unit_findstatus(unit, FS_SLKKey(buff)) != NULL; }

TEST(wc3_stock_items, mana_stealing_moves_mana_to_its_user) {
    stiFix_t fix;
    sti_begin(&fix);
    edict_t *wand = sti_give(&fix, MAKEFOURCC('I','0','m','s'));
    edict_t *foe = sti_unit(1, 300, 0), *none = sti_unit(1, 300, 100);
    foe->mana.max_value = foe->mana.value = 200.0f;
    T_ASSERT(!sti_at(&fix, wand, none)); /* no mana pool */
    T_ASSERT(!sti_at(&fix, wand, fix.hero)); /* `notself` */
    T_ASSERT(sti_at(&fix, wand, foe));
    sti_run(1);
    T_FEQ(foe->mana.value, 150.0f, 0.5f);
    T_FEQ(fix.hero->mana.value, 70.0f, 0.5f);
    T_EQ(G_ItemCharges(wand), 1u);
    sti_end(&fix);
}

/* What the user has no room for is lost, and an own unit is no less a target. */
TEST(wc3_stock_items, mana_stealing_loses_what_does_not_fit) {
    stiFix_t fix;
    sti_begin(&fix);
    edict_t *wand = sti_give(&fix, MAKEFOURCC('I','0','m','s')), *own = sti_unit(0, 300, 0);
    own->mana.max_value = 200.0f, own->mana.value = 200.0f;
    fix.hero->mana.value = 480.0f;
    T_ASSERT(sti_at(&fix, wand, own));
    sti_run(1);
    T_FEQ(own->mana.value, 150.0f, 0.5f);
    T_FEQ(fix.hero->mana.value, 500.0f, 0.01f);
    sti_end(&fix);
}

TEST(wc3_stock_items, recall_brings_the_units_nearest_to_the_point) {
    stiFix_t fix;
    sti_begin(&fix);
    edict_t *amulet = sti_give(&fix, MAKEFOURCC('I','0','a','r'));
    edict_t *far = sti_unit(0, 800, 300), *near = sti_unit(0, 800, 50), *mid = sti_unit(0, 800, -150);
    edict_t *foe = sti_unit(1, 800, 100), *hall = sti_unit(0, 800, 150);
    hall->s.flags |= EF_BUILDING;
    T_ASSERT(!sti_place(&fix, amulet, -800, -900)); /* nobody there */
    T_ASSERT(sti_place(&fix, amulet, 800, 0));
    sti_run(1);
    T_ASSERT(Vector2_len(&near->s.origin2) < 150.0f);
    T_ASSERT(Vector2_len(&mid->s.origin2) < 150.0f);
    T_FEQ(far->s.origin2.y, 300.0f, 0.01f);
    T_FEQ(foe->s.origin2.x, 800.0f, 0.01f);
    T_FEQ(hall->s.origin2.x, 800.0f, 0.01f);
    T_NULL(G_InventoryItem(fix.hero, 0));
    sti_end(&fix);
}

TEST(wc3_stock_items, headhunters_stand_ahead_of_their_caller) {
    stiFix_t fix;
    uint32_t count = 0;
    sti_begin(&fix);
    edict_t *staff = sti_give(&fix, MAKEFOURCC('I','0','a','s'));
    fix.hero->facing = fix.hero->s.angle = 0.0f;
    T_ASSERT(sti_use(&fix, staff));
    FILTER_EDICTS(unit, unit->class_id == MAKEFOURCC('h','f','o','o')) {
        T_ASSERT(Vector2_distance(&unit->s.origin2, &(vec2_t){ 200, 0 }) < 120.0f);
        T_ASSERT(sti_has(unit, "BIsh"));
        T_ASSERT(S_UnitIsSummoned(unit));
        T_FEQ(unit->facing, 0.0f, 0.01f);
        count++;
    }
    T_EQ(count, 2u);
    T_ASSERT(G_InventoryItem(fix.hero, 0) == staff);
    sti_end(&fix);
}

/* It took every spell of its target before, a friend's Invisibility with its Slow. */
TEST(wc3_stock_items, neutralization_leaves_a_friend_its_good_spells) {
    stiFix_t fix;
    sti_begin(&fix);
    edict_t *wand = sti_give(&fix, MAKEFOURCC('I','0','w','n'));
    edict_t *friend = sti_unit(0, 0, 100), *foe = sti_unit(1, 100, 0), *plain = sti_unit(0, 0, -600);
    unit_addtimedstatus(friend, STI_GOOD, 1, 30), unit_addtimedstatus(friend, STI_BAD, 1, 30);
    unit_addtimedstatus(foe, STI_GOOD, 1, 30), unit_addtimedstatus(foe, STI_BAD, 1, 30);
    unit_addtimedstatus(plain, STI_GOOD, 1, 30);
    T_ASSERT(!sti_at(&fix, wand, plain)); /* nothing on it that does it harm */
    T_ASSERT(sti_at(&fix, wand, friend));
    sti_run(20);
    T_ASSERT(sti_has(friend, STI_GOOD));
    T_ASSERT(!sti_has(friend, STI_BAD));
    T_ASSERT(sti_has(foe, STI_GOOD)); /* the chain stays with friends */
    T_ASSERT(sti_at(&fix, wand, foe));
    sti_run(20);
    T_ASSERT(!sti_has(foe, STI_GOOD));
    T_ASSERT(sti_has(foe, STI_BAD));
    T_EQ(G_ItemCharges(wand), 2u);
    sti_end(&fix);
}

/* One missile goes from unit to unit at 900 a second; every hit came at the moment of the cast before. */
TEST(wc3_stock_items, neutralization_flies_from_unit_to_unit) {
    stiFix_t fix;
    edict_t *own[3];
    uint32_t hit[3] = { 0 };
    sti_begin(&fix);
    edict_t *wand = sti_give(&fix, MAKEFOURCC('I','0','w','n'));
    FOR_LOOP(i, 3) own[i] = sti_unit(0, 270 + 300 * i, 0), unit_addtimedstatus(own[i], STI_BAD, 1, 30);
    T_ASSERT(sti_at(&fix, wand, own[0]));
    T_ASSERT(sti_has(own[0], STI_BAD));
    FOR_LOOP(frame, 20) {
        sti_run(1);
        FOR_LOOP(i, 3) if (!hit[i] && !sti_has(own[i], STI_BAD)) hit[i] = frame + 1;
    }
    T_ASSERT(hit[0] >= 1 && hit[0] <= 4);
    T_ASSERT(hit[1] >= hit[0] + 3 && hit[1] <= hit[0] + 4);
    T_EQ(hit[2], 0u); /* DataC: two units */
    FILTER_EDICTS(ent, ent->class_id == MAKEFOURCC('A','I','d','c')) T_ASSERT(false); /* the missile is gone */
    sti_end(&fix);
}

/* Aimed at its own user it is there at once. */
TEST(wc3_stock_items, neutralization_frees_its_user) {
    stiFix_t fix;
    sti_begin(&fix);
    edict_t *wand = sti_give(&fix, MAKEFOURCC('I','0','w','n'));
    unit_addtimedstatus(fix.hero, STI_BAD, 1, 30);
    T_ASSERT(sti_at(&fix, wand, fix.hero));
    sti_run(1);
    T_ASSERT(!sti_has(fix.hero, STI_BAD));
    sti_end(&fix);
}

/* It heals nobody, and still it is used. Its squeak, FINISH and the use events hang on that, and a map's charge. */
TEST(wc3_stock_items, a_penguin_can_be_squeezed) {
    stiFix_t fix;
    sti_begin(&fix);
    edict_t *penguin = sti_give(&fix, MAKEFOURCC('I','0','p','n'));
    T_ASSERT(sti_use(&fix, penguin));
    T_EQ(G_ItemCharges(penguin), 1u);
    sti_end(&fix);
}

/* Its row lists no `self`: 1.29.2 refuses the user of the wand to a player, and a computer's Hero did take it. */
TEST(wc3_stock_items, a_wand_of_lightning_shield_spares_its_user) {
    stiFix_t fix;
    sti_begin(&fix);
    edict_t *wand = sti_give(&fix, MAKEFOURCC('I','0','l','s')), *own = sti_unit(0, 300, 0);
    mapControl_t const old = game.clients[0].jass.controller;
    game.clients[0].jass.controller = MAP_CONTROL_USER;
    T_ASSERT(!sti_at(&fix, wand, fix.hero));
    T_ASSERT(sti_at(&fix, wand, own));
    sti_run(1);
    T_ASSERT(sti_has(own, "Blsh"));
    game.clients[0].jass.controller = MAP_CONTROL_COMPUTER;
    T_ASSERT(sti_at(&fix, wand, fix.hero));
    game.clients[0].jass.controller = old;
    sti_end(&fix);
}
#endif
