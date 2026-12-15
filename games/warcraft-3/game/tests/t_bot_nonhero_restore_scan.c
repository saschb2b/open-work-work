#ifdef BZ_TESTS
#include "test.h"
#include "../skills/s_skills.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
slkTestData_t *parse_slk_string(char const *slk_text);
void free_slk_rows(slkTestData_t *rows);
void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);

enum {
    SCAN_PLAYER = 2,
    SCAN_CLARITY_MANA = 190, // authored mana restoration instead of the stock 200
    SCAN_CARRIERS = 8,
};

static char const scan_abilities[] =
    "ID;PWXL;N;EBB;Y9;X14\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\nC;Y1;X4;K\"targs1\"\n"
    "C;Y1;X5;K\"DataA1\"\nC;Y1;X6;K\"DataB1\"\nC;Y1;X7;K\"DataC1\"\nC;Y1;X8;K\"DataD1\"\n"
    "C;Y1;X9;K\"DataE1\"\nC;Y1;X10;K\"Dur1\"\nC;Y1;X11;K\"BuffID1\"\nC;Y1;X12;K\"HeroDur1\"\nC;Y1;X13;K\"Rng1\"\n"
    "C;Y1;X14;K\"Area1\"\n"
    "C;Y2;X1;K\"A000\"\nC;Y2;X2;K\"AInv\"\nC;Y2;X3;K1\nC;Y2;X4;K\"_\"\n"
    "C;Y2;X5;K3\nC;Y2;X7;K1\nC;Y2;X8;K1\n"
    "C;Y3;X1;K\"A001\"\nC;Y3;X2;K\"AInv\"\nC;Y3;X3;K1\nC;Y3;X4;K\"_\"\n"
    "C;Y3;X5;K3\nC;Y3;X7;K0\nC;Y3;X8;K1\n"
    "C;Y4;X1;K\"AIpr\"\nC;Y4;X2;K\"AIrg\"\nC;Y4;X3;K1\nC;Y4;X4;K\"_\"\n"
    "C;Y4;X5;K0\nC;Y4;X6;K190\nC;Y4;X7;K0\nC;Y4;X8;K1\nC;Y4;X9;K1\nC;Y4;X10;K45\n"
    "C;Y4;X11;K\"BIrg,BIrl,BIrm\"\nC;Y4;X12;K45\n"
    "C;Y5;X1;K\"AIh1\"\nC;Y5;X2;K\"AIhe\"\nC;Y5;X3;K1\nC;Y5;X4;K\"_\"\nC;Y5;X5;K180\n"
    "C;Y6;X1;K\"AIrl\"\nC;Y6;X2;K\"AIrg\"\nC;Y6;X3;K1\nC;Y6;X4;K\"ground,friend,self,organic,vuln,invu\"\n"
    "C;Y6;X5;K370\nC;Y6;X9;K1\nC;Y6;X10;K45\nC;Y6;X11;K\"BIrg,BIrl,BIrm\"\nC;Y6;X13;K500\n"
    "C;Y7;X1;K\"AIpl\"\nC;Y7;X2;K\"AIrg\"\nC;Y7;X3;K1\nC;Y7;X4;K\"_\"\n"
    "C;Y7;X6;K110\nC;Y7;X8;K1\nC;Y7;X9;K1\nC;Y7;X10;K30\nC;Y7;X11;K\"BIrg,BIrl,BIrm\"\n"
    "C;Y8;X1;K\"AIp1\"\nC;X2;K\"AIrg\"\nC;X3;K1\nC;X4;K\"_\"\nC;X5;K100\nC;X6;K25\n"
    "C;X8;K1\nC;X9;K1\nC;X10;K30\nC;X11;K\"BIrg,BIrl,BIrm\"\nC;X12;K30\n"
    "C;Y9;X1;K\"AIsl\"\nC;X2;K\"AIrg\"\nC;X3;K1\nC;X4;K\"ground,friend,self,organic,vuln,invu\"\n"
    "C;X5;K225\nC;X8;K1\nC;X9;K1\nC;X10;K45\nC;X11;K\"BIrg,BIrl,BIrm\"\nC;X12;K45\nC;X14;K600\nE\n";

static ItemData_t scan_clarity = {
    .abilList = "AIpr", .cooldownID = "AIpr", .uses = 1, .usable = true, .perishable = true,
};
static ItemData_t scan_healing = {
    .abilList = "AIh1", .cooldownID = "AIhe", .uses = 1, .usable = true, .perishable = true,
};
static ItemData_t scan_salve = {
    .abilList = "AIrl", .cooldownID = "AIrg", .uses = 3, .usable = true, .perishable = true,
};

/* Priests and the Archmage have identical authored mana pools and capability flags. */
static edict_t *scan_carrier(uint32_t id, uint32_t owner, float x, bool can_use, float missing) {
    static UnitAbilities_t const pack = { .abilList = "A000" }, backpack = { .abilList = "A001" };
    static UnitBalance_t const hero = { .intelligence = 20 };
    edict_t *unit = alloc_test_unit(id, x, 0);
    unit->s.player = owner;
    unit->svflags |= SVF_MONSTER;
    unit->targtype = TARG_GROUND;
    unit->data.UnitAbilities = can_use ? &pack : &backpack;
    if (id == MAKEFOURCC('H','a','m','g')) unit->data.UnitBalance = &hero;
    unit->health = MAKE(edictStat_t, .value = 100, .max_value = 500);
    unit->mana = MAKE(edictStat_t, .value = 400 - missing, .max_value = 400);
    unit->stand = unit_stand;
    unit->think = monster_think;
    unit->movetype = MOVETYPE_STEP;
    unit->collision = 16.0f;
    unit->unit_state->attack1.type = ATK_NONE;
    gi.LinkEntity(unit);
    unit_stand(unit);
    return unit;
}

/* Exercise real insertion with the same authored pack that the scan will use. */
static bool scan_give(edict_t *unit, ItemData_t *data) {
    edict_t *item = alloc_test_unit(MAKEFOURCC('I','0','0','0'), unit->s.origin2.x, unit->s.origin2.y);
    item->targtype = TARG_ITEM;
    item->movetype = MOVETYPE_NONE;
    item->data.ItemData = data;
    G_AddItem(item);
    G_GetItem(item)->inventory_slot = -1;
    G_GetItem(item)->in_world = true;
    G_GetItem(item)->charges = (uint32_t)data->uses;
    return G_PickupItem(unit, item);
}

/* Advance the normal AI pass up to and then through its scheduled item scan. */
static void scan_frames(uint32_t count) {
    FOR_LOOP(i, count) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
        G_BotRunFrame();
    }
}

#include "bot_nonhero_salve.inc"
#include "bot_salve_recipient.inc"
#include "bot_lesser_clarity.inc"
#include "bot_replenishment.inc"

TEST(wc3_bot_nonhero_restore_scan, a_priest_with_a_usable_inventory_drinks_clarity_on_the_scan) {
    ItemData_t *packs[SCAN_CARRIERS] = {
        &scan_clarity, &scan_clarity, &scan_clarity, &scan_clarity,
        &scan_healing, &scan_clarity, &scan_salve, &scan_clarity,
    };
    uint32_t const priest = MAKEFOURCC('h','m','p','r'), hero = MAKEFOURCC('H','a','m','g');
    bool given[SCAN_CARRIERS], kept[SCAN_CARRIERS];
    bool before, started, scan_ran, manual;
    uint32_t use_code, salve_charges;
    float mana_before, mana_after, hero_missing_mana, clarity_mana;
    reset_entities();
    setup_test_world();
    slkTestData_t *rows = parse_slk_string(scan_abilities);
    slkTestData_t *old = G_SetSLKRows("AbilityData", rows);
    uint32_t const base_time = level.time;
    edict_t *carriers[SCAN_CARRIERS] = {
        scan_carrier(priest, SCAN_PLAYER, 0, true, 195), /* meets fixture DataB, below stock 200 */
        scan_carrier(hero, SCAN_PLAYER, 400, true, 220),
        scan_carrier(priest, SCAN_PLAYER, -400, true, 180),
        scan_carrier(priest, SCAN_PLAYER, 800, false, 220),
        scan_carrier(priest, SCAN_PLAYER, -800, true, 0),
        scan_carrier(priest, 0, 1200, true, 220),
        scan_carrier(priest, SCAN_PLAYER, -1200, true, 0),
        scan_carrier(priest, SCAN_PLAYER, -1600, true, 220),
    };
    carriers[6]->health.value = 420; /* a modest wound like the retail Priest that kept its Salve */
    FOR_LOOP(i, SCAN_CARRIERS) given[i] = scan_give(carriers[i], packs[i]);
    started = G_BotStart(&game.clients[SCAN_PLAYER].ps, "test_idle.ai", BOT_MELEE);
    level.bots[SCAN_PLAYER].item_policy_last_scan = base_time;
    scan_frames(1000u / FRAMETIME - 1);
    before = G_InventoryItem(carriers[0], 0) != NULL;
    mana_before = carriers[0]->mana.value;
    hero_missing_mana = carriers[1]->mana.max_value - carriers[1]->mana.value;
    clarity_mana = S_SpellData(MAKEFOURCC('A','I','p','r'), 1, 2);
    scan_frames(1);
    scan_ran = level.bots[SCAN_PLAYER].item_policy_last_scan > base_time;
    FOR_LOOP(i, SCAN_CARRIERS) kept[i] = G_InventoryItem(carriers[i], 0) != NULL;
    salve_charges = G_ItemCharges(G_InventoryItem(carriers[6], 0));
    edict_t *manual_item = G_InventoryItem(carriers[5], 0);
    use_code = G_ItemUseCode(manual_item);
    manual = G_OrderUseItem(carriers[5], manual_item, &MAKE(spellTarget_t, .type = SPELL_TARGET_NONE));
    T_FEQ(carriers[0]->mana.value, mana_before, 0.001f);
    scan_frames(1000u / FRAMETIME);
    mana_after = carriers[0]->mana.value;
    G_BotStop(SCAN_PLAYER);
    reset_entities();
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);

    T_ASSERT(started);
    FOR_LOOP(i, SCAN_CARRIERS) T_ASSERT(given[i]);
    T_ASSERT(before);
    T_ASSERT(scan_ran);
    T_EQ(use_code, MAKEFOURCC('A','I','p','r'));
    T_EQ((int)clarity_mana, SCAN_CLARITY_MANA);
    T_ASSERT(hero_missing_mana >= clarity_mana);
    T_ASSERT(manual);
    T_ASSERT(!kept[1]); /* the Hero is the positive scan control */
    for (uint32_t i = 2; i < SCAN_CARRIERS - 1; ++i) T_ASSERT(kept[i]);
    T_EQ(salve_charges, 3);
    T_ASSERT(!kept[0]); /* a quiet, mana-deficient Priest uses it without a hit */
    T_ASSERT(!kept[7]);
    T_ASSERT(mana_after > mana_before);
}
#endif
