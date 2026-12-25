#ifdef BZ_TESTS

/* When a computer player's Hero uses a restore item (#580). Measured in 1.29.2 with probe maps ri1.j and ri2.j
 * (docs/games/warcraft-3/ai-item-measurements.md#restore-items): Mountain Kings, Archmages and Paladins of a Human
 * computer, each with one item, their life or mana set lower every 4 s. A healing potion or a Scroll of Healing was
 * used only in a fight, once the Hero missed the whole amount; a Potion of Restoration in a fight under about 100
 * life; Healing Salve out of combat (recipient isolated in #1654); Clarity once the Hero missed its amount, even as it
 * attacked; a Scroll of Regeneration out of combat once the Hero and three Footmen each missed its whole amount.
 * Potions and Scrolls of Mana stayed in the pack at 5% mana. The engine used each below half its life or a quarter
 * of its mana, a fight or not, and an area item only for three friends. */

#include "t_utils.h"
#include "../skills/s_skills.h"
#include "jass/jass.h"

void G_RunEntities(void);
void attack_melee(edict_t *self);

enum {
    BIR_HERO = MAKEFOURCC('H','m','k','g'),
    BIR_FOOT = MAKEFOURCC('h','f','o','o'),
    BIR_FOE = MAKEFOURCC('o','g','r','u'),
    BIR_BOT = 2, // player slot of the computer player whose script runs
    BIR_ENEMY = 1, // player slot hostile to it
    BIR_LIFE = 1000, // hit points; every fixture unit's maximum
    BIR_POOL = 400, // mana; the fixture hero's maximum
    BIR_HEAL = 180, // hit points; the fixture healing potion's DataA, not the stock 250
    BIR_SCROLL = 130, // hit points; the fixture Scroll of Healing's DataA, not the stock 150
    BIR_REGEN = 215, // hit points; the fixture Scroll of Regeneration's DataA, not the stock 225
    BIR_CLARITY = 190, // mana; the fixture Clarity Potion's DataB, not the stock 200
    BIR_RESTORE = 470, // hit points; the fixture Potion of Restoration's DataA, not the stock 500
    BIR_WAIT = 30, // frames; three seconds, three item scans
};

/* 1.29.2's shape of the rows: a potion's alias (AIh1, AIm1) is not its class, Healing Salve (AIrl), Clarity Potion
 * (AIpr) and Scroll of Regeneration (AIsl) are AIrg with DataE (Dispel On Attack) 1 and all but the Salve with DataD (No
 * Target Required) 1, the scrolls have an Area. The amounts are not the stock ones. */
static const char bir_ability_slk[] =
    "ID;PWXL;N;EBB;Y10;X15\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\nC;Y1;X4;K\"targs1\"\nC;Y1;X5;K\"Cool1\"\n"
    "C;Y1;X6;K\"Rng1\"\nC;Y1;X7;K\"Area1\"\nC;Y1;X8;K\"DataA1\"\nC;Y1;X9;K\"DataB1\"\nC;Y1;X10;K\"DataC1\"\n"
    "C;Y1;X11;K\"DataD1\"\nC;Y1;X12;K\"DataE1\"\nC;Y1;X13;K\"Dur1\"\nC;Y1;X14;K\"HeroDur1\"\nC;Y1;X15;K\"BuffID1\"\n"
    "C;Y2;X1;K\"AInv\"\nC;Y2;X2;K\"AInv\"\nC;Y2;X3;K1\nC;Y2;X4;K\"_\"\nC;Y2;X8;K6\nC;Y2;X9;K0\nC;Y2;X10;K1\n"
    "C;Y2;X11;K1\nC;Y2;X12;K1\n"
    "C;Y3;X1;K\"AIh1\"\nC;Y3;X2;K\"AIhe\"\nC;Y3;X3;K1\nC;Y3;X4;K\"_\"\nC;Y3;X5;K20\nC;Y3;X8;K180\n"
    "C;Y4;X1;K\"AIm1\"\nC;Y4;X2;K\"AIma\"\nC;Y4;X3;K1\nC;Y4;X4;K\"_\"\nC;Y4;X5;K20\nC;Y4;X8;K90\n"
    "C;Y5;X1;K\"AIre\"\nC;Y5;X2;K\"AIre\"\nC;Y5;X3;K1\nC;Y5;X4;K\"_\"\nC;Y5;X5;K40\nC;Y5;X8;K470\nC;Y5;X9;K190\n"
    "C;Y6;X1;K\"AIrl\"\nC;Y6;X2;K\"AIrg\"\nC;Y6;X3;K1\nC;Y6;X4;K\"air,ground,friend,self,organic,vuln,invu\"\n"
    "C;Y6;X6;K500\nC;Y6;X8;K370\nC;Y6;X9;K0\nC;Y6;X10;K0\nC;Y6;X11;K0\nC;Y6;X12;K1\nC;Y6;X13;K45\nC;Y6;X14;K45\n"
    "C;Y6;X15;K\"BIrg,BIrl,BIrm\"\n"
    "C;Y7;X1;K\"AIpr\"\nC;Y7;X2;K\"AIrg\"\nC;Y7;X3;K1\nC;Y7;X4;K\"_\"\nC;Y7;X8;K0\nC;Y7;X9;K190\nC;Y7;X10;K0\n"
    "C;Y7;X11;K1\nC;Y7;X12;K1\nC;Y7;X13;K45\nC;Y7;X14;K45\nC;Y7;X15;K\"BIrg,BIrl,BIrm\"\n"
    "C;Y8;X1;K\"AIsl\"\nC;Y8;X2;K\"AIrg\"\nC;Y8;X3;K1\nC;Y8;X4;K\"air,ground,friend,self,organic,vuln,invu\"\n"
    "C;Y8;X7;K600\nC;Y8;X8;K215\nC;Y8;X9;K0\nC;Y8;X10;K0\nC;Y8;X11;K1\nC;Y8;X12;K1\nC;Y8;X13;K45\nC;Y8;X14;K45\n"
    "C;Y8;X15;K\"BIrg,BIrl,BIrm\"\n"
    "C;Y9;X1;K\"AIha\"\nC;Y9;X2;K\"AIha\"\nC;Y9;X3;K1\nC;Y9;X4;K\"ground,air,friend,self,organic,vuln,invu\"\n"
    "C;Y9;X5;K25\nC;Y9;X7;K600\nC;Y9;X8;K130\n"
    "C;Y10;X1;K\"AImr\"\nC;Y10;X2;K\"AImr\"\nC;Y10;X3;K1\nC;Y10;X4;K\"ground,air,friend,self,organic,vuln,invu\"\n"
    "C;Y10;X7;K600\nC;Y10;X8;K100\nE\n";

static ItemData_t bir_heal = { .abilList = "AIh1", .cooldownID = "AIhe", .uses = 1, .usable = true, .perishable = true };
static ItemData_t bir_mana = { .abilList = "AIm1", .cooldownID = "AIma", .uses = 1, .usable = true, .perishable = true };
static ItemData_t bir_restore = { .abilList = "AIre", .cooldownID = "AIre", .uses = 1, .usable = true, .perishable = true };
static ItemData_t bir_salve = { .abilList = "AIrl", .cooldownID = "AIrg", .uses = 3, .usable = true, .perishable = true };
static ItemData_t bir_clarity = { .abilList = "AIpr", .cooldownID = "AIpr", .uses = 1, .usable = true, .perishable = true };
static ItemData_t bir_regen = { .abilList = "AIsl", .cooldownID = "AIsl", .uses = 1, .usable = true, .perishable = true };
static ItemData_t bir_scroll = { .abilList = "AIha", .cooldownID = "AIha", .uses = 1, .usable = true, .perishable = true };
static ItemData_t bir_sman = { .abilList = "AImr", .cooldownID = "AImr", .uses = 1, .usable = true, .perishable = true };

/* The swapped-in table of one test and what it replaced. */
typedef struct { slkTestData_t *abil, *old; } birFix_t;

static birFix_t bir_install(void) {
    birFix_t f = { parse_slk_string(bir_ability_slk) };
    reset_entities();
    setup_test_world();
    memset(level.alliances, 0, sizeof(level.alliances));
    f.old = G_SetSLKRows("AbilityData", f.abil);
    level.time = 5000;
    level.framenum = level.time / FRAMETIME;
    return f;
}

static void bir_restore_world(birFix_t f) {
    G_BotStop(BIR_BOT);
    reset_entities();
    G_SetSLKRows("AbilityData", f.old);
    free_slk_rows(f.abil);
}

/* A unit with no attack of its own, so no hit changes the life a test sets. */
static edict_t *bir_unit(uint32_t class_id, float x, float y, uint32_t player) {
    edict_t *unit = alloc_test_unit(class_id, x, y);
    unit->s.player = player;
    unit->svflags |= SVF_MONSTER;
    unit->targtype = TARG_GROUND;
    unit->health.value = unit->health.max_value = BIR_LIFE;
    unit->stand = unit_stand; unit->think = monster_think; unit->movetype = MOVETYPE_STEP;
    unit->collision = 16.0f;
    unit->unit_state->attack1.type = ATK_NONE;
    gi.LinkEntity(unit);
    unit_stand(unit);
    return unit;
}

static edict_t *bir_hero(void) {
    static UnitAbilities_t const abilities = { .abilList = "AInv", .heroAbilList = "" };
    static UnitBalance_t const balance = { .strength = 20 };
    edict_t *hero = bir_unit(BIR_HERO, 0, 0, BIR_BOT);
    hero->data.UnitAbilities = &abilities;
    hero->data.UnitBalance = &balance;
    hero->mana.value = hero->mana.max_value = BIR_POOL;
    return hero;
}

static edict_t *bir_give(edict_t *hero, ItemData_t *data) {
    edict_t *item = alloc_test_unit(MAKEFOURCC('I','0','0','0'), 0, 0);
    item->targtype = TARG_ITEM;
    item->movetype = MOVETYPE_NONE;
    item->data.ItemData = data;
    G_AddItem(item);
    G_GetItem(item)->inventory_slot = -1;
    G_GetItem(item)->in_world = true;
    G_GetItem(item)->charges = (uint32_t)data->uses;
    gi.LinkEntity(item);
    return G_AddItemToSlot(hero, item, (uint32_t)G_FindFreeInventorySlot(hero)) ? item : NULL;
}

/* Puts the hero in a fight: an enemy beside it that it is fighting. */
static edict_t *bir_fight(edict_t *hero) {
    edict_t *foe = bir_unit(BIR_FOE, 100, 0, BIR_ENEMY);
    unit_entercombat(hero, foe);
    return foe;
}

/* An idle script for the computer player, then `frames` game frames through the bots' own frame entry. */
static bool bir_run(uint32_t frames) {
    if (!level.bots[BIR_BOT].vm && !start_test_computer(BIR_BOT)) return false;
    FOR_LOOP(i, frames) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
        G_BotRunFrame();
    }
    return level.bots[BIR_BOT].vm && !jass_rterror_pending(level.bots[BIR_BOT].vm);
}

static uint32_t bir_charges(edict_t *hero, edict_t *item) {
    FOR_LOOP(slot, MAX_INVENTORY)
        if (G_InventoryItem(hero, slot) == item) return G_ItemCharges(item);
    return 0;
}

/* Out of a fight a healing potion stays in the pack, at 15% of the Hero's life (retail: 70 s). */
TEST(wc3_bot_items_restore, healing_potion_waits_for_a_fight) {
    birFix_t f = bir_install();
    edict_t *hero = bir_hero(), *potion = bir_give(hero, &bir_heal);

    hero->health.value = BIR_LIFE * 0.15f;
    T_ASSERT(bir_run(BIR_WAIT));
    T_EQ(bir_charges(hero, potion), 1);
    bir_restore_world(f);
}

/* In a fight it is drunk once the Hero misses the whole heal, not before: a Mountain King with 700 life drank a
 * Potion of Healing (250) at 60% and kept it at 65%, an Archmage with 450 at 40% and 45%. It goes as an enemy's weapon
 * hit lands, on the life before the hit's damage of 1 (t_bot_items_heal_hit.c). */
TEST(wc3_bot_items_restore, healing_potion_in_a_fight_once_missing_its_whole_heal) {
    birFix_t f = bir_install();
    edict_t *hero = bir_hero(), *potion = bir_give(hero, &bir_heal), *foe = bir_fight(hero);

    foe->unit_state->attack1.type = ATK_NORMAL;
    hero->health.value = BIR_LIFE - BIR_HEAL + 10;
    T_ASSERT(bir_run(BIR_WAIT));
    S_ResolveAttackHit(foe, hero, 1);
    T_EQ(bir_charges(hero, potion), 1);
    hero->health.value = BIR_LIFE - BIR_HEAL - 10;
    T_ASSERT(bir_run(BIR_WAIT));
    T_EQ(bir_charges(hero, potion), 1);
    S_ResolveAttackHit(foe, hero, 1);
    T_EQ(bir_charges(hero, potion), 0);
    T_FEQ(hero->health.value, BIR_LIFE - 10 - 1, 0.001f);
    bir_restore_world(f);
}

/* Potions and Scrolls of Mana stay in the pack at 5% mana, in a fight and out of one. */
TEST(wc3_bot_items_restore, mana_items_are_kept) {
    birFix_t f = bir_install();
    edict_t *hero = bir_hero(), *potion = bir_give(hero, &bir_mana), *scroll = bir_give(hero, &bir_sman);

    hero->mana.value = BIR_POOL * 0.05f;
    T_ASSERT(bir_run(BIR_WAIT));
    bir_fight(hero);
    T_ASSERT(bir_run(BIR_WAIT));
    T_EQ(bir_charges(hero, potion), 1);
    T_EQ(bir_charges(hero, scroll), 1);
    bir_restore_world(f);
}

/* A Potion of Restoration is drunk in a fight under 100 life, not at 105 though the Hero misses more than it gives:
 * a Mountain King drank it at 87.5 life and kept it at 105, an Archmage at 90 and 101. */
TEST(wc3_bot_items_restore, restoration_potion_under_a_hundred_life) {
    birFix_t f = bir_install();
    edict_t *hero = bir_hero(), *potion = bir_give(hero, &bir_restore), *foe = bir_fight(hero);

    foe->unit_state->attack1.type = ATK_NORMAL;
    hero->health.value = 105.0f;
    T_ASSERT(bir_run(BIR_WAIT));
    S_ResolveAttackHit(foe, hero, 1); /* it goes as an enemy's weapon hit lands (t_bot_items_heal_hit.c) */
    T_EQ(bir_charges(hero, potion), 1);
    hero->health.value = 90.0f;
    T_ASSERT(bir_run(BIR_WAIT));
    S_ResolveAttackHit(foe, hero, 1);
    T_EQ(bir_charges(hero, potion), 0);
    T_FEQ(hero->health.value, 90.0f + BIR_RESTORE - 1, 0.001f);
    bir_restore_world(f);
}

/* Out of a fight a Scroll of Healing stays in the pack though three Footmen beside the Hero are wounded too. */
TEST(wc3_bot_items_restore, scroll_of_healing_waits_for_a_fight) {
    birFix_t f = bir_install();
    edict_t *hero = bir_hero(), *scroll = bir_give(hero, &bir_scroll);

    FOR_LOOP(i, 3) bir_unit(BIR_FOOT, -100, 80.0f * (float)i, BIR_BOT)->health.value = BIR_LIFE * 0.3f;
    hero->health.value = BIR_LIFE * 0.3f;
    T_ASSERT(bir_run(BIR_WAIT));
    T_EQ(bir_charges(hero, scroll), 1);
    bir_restore_world(f);
}

/* In a fight it is read for the Hero alone once it misses the whole heal: a Mountain King at 75%, not 80%. */
TEST(wc3_bot_items_restore, scroll_of_healing_in_a_fight_for_the_hero) {
    birFix_t f = bir_install();
    edict_t *hero = bir_hero(), *scroll = bir_give(hero, &bir_scroll), *foe = bir_fight(hero);

    foe->unit_state->attack1.type = ATK_NORMAL;
    hero->health.value = BIR_LIFE - BIR_SCROLL + 10;
    T_ASSERT(bir_run(BIR_WAIT));
    S_ResolveAttackHit(foe, hero, 1); /* it is read as an enemy's weapon hit lands (t_bot_items_heal_hit.c) */
    T_EQ(bir_charges(hero, scroll), 1);
    hero->health.value = BIR_LIFE - BIR_SCROLL - 10;
    T_ASSERT(bir_run(BIR_WAIT));
    S_ResolveAttackHit(foe, hero, 1);
    T_EQ(bir_charges(hero, scroll), 0);
    T_FEQ(hero->health.value, BIR_LIFE - 10 - 1, 0.001f);
    bir_restore_world(f);
}

/* Healing Salve stays in the pack while the Hero strikes at somebody: an Archmage attacking kept it from 99% to 85%. An
 * enemy who only stands there keeps no one from it (salve-enemy-near in ai-item-rules.j, #1651). Ours waited until none was
 * near. */
TEST(wc3_bot_items_restore, salve_waits_out_a_fight) {
    static UnitWeapons_t const fists = { .attacksEnabled = 1 };
    birFix_t f = bir_install();
    edict_t *hero = bir_hero(), *salve = bir_give(hero, &bir_salve), *foe = bir_fight(hero);

    hero->data.UnitWeapons = &fists;
    hero->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = WPN_NORMAL, .damageBase = 1, .numberOfDice = 1, .sidesPerDie = 1, .cooldown = 2.0f, .range = 100.0f, .targetsAllowed = WC3_TARGET_FLAG_GROUND);
    hero->health.value = BIR_LIFE * 0.5f;
    S_OrderAttack(hero, foe);
    attack_melee(hero);
    T_ASSERT(bir_run(BIR_WAIT));
    T_EQ(S_UnitAttackTarget(hero), foe);
    T_EQ(bir_charges(hero, salve), 3);
    order_stop(hero);
    T_ASSERT(bir_run(BIR_WAIT));
    T_EQ(bir_charges(hero, salve), 2);
    bir_restore_world(f);
}

/* #1654: isolated Mountain Kings kept Salve at 97% and 95%. Check both sides of the fixture's DataA. */
TEST(wc3_bot_items_restore, salve_waits_for_a_whole_deficit_above_200_life) {
    birFix_t f = bir_install();
    edict_t *hero = bir_hero(), *salve = bir_give(hero, &bir_salve);

    hero->health.value = BIR_LIFE * 0.97f;
    T_ASSERT(bir_run(BIR_WAIT));
    T_EQ(bir_charges(hero, salve), 3);
    hero->health.value = BIR_LIFE - 369;
    T_ASSERT(bir_run(BIR_WAIT));
    T_EQ(bir_charges(hero, salve), 3);
    hero->health.value = BIR_LIFE - 370;
    T_ASSERT(bir_run(BIR_WAIT));
    T_EQ(bir_charges(hero, salve), 2);
    bir_restore_world(f);
}

/* Clarity Potion is drunk once the Hero misses its whole mana, in a fight too (an Archmage attacking drank it at
 * 25% of 285 and kept it at 30%; a Mountain King at 10% of 225, not 15%). */
TEST(wc3_bot_items_restore, clarity_once_missing_its_whole_mana) {
    birFix_t f = bir_install();
    edict_t *hero = bir_hero(), *clarity = bir_give(hero, &bir_clarity);

    bir_fight(hero);
    hero->mana.value = BIR_POOL - BIR_CLARITY + 10;
    T_ASSERT(bir_run(BIR_WAIT));
    T_EQ(bir_charges(hero, clarity), 1);
    hero->mana.value = BIR_POOL - BIR_CLARITY - 10;
    T_ASSERT(bir_run(BIR_WAIT));
    T_EQ(bir_charges(hero, clarity), 0);
    bir_restore_world(f);
}

/* A Scroll of Regeneration is read out of combat once three units, the Hero among them, each miss its whole heal:
 * retail read it when the Hero and three Footmen did and kept it when only the Hero did, and alone at 10%. */
TEST(wc3_bot_items_restore, scroll_of_regeneration_for_a_wounded_group) {
    birFix_t f = bir_install();
    edict_t *hero = bir_hero(), *scroll = bir_give(hero, &bir_regen), *foot[2];

    hero->health.value = BIR_LIFE * 0.1f;
    T_ASSERT(bir_run(BIR_WAIT));
    T_EQ(bir_charges(hero, scroll), 1);
    FOR_LOOP(i, 2) (foot[i] = bir_unit(BIR_FOOT, -100, 80.0f * (float)i, BIR_BOT))->health.value = BIR_LIFE - BIR_REGEN + 10;
    T_ASSERT(bir_run(BIR_WAIT));
    T_EQ(bir_charges(hero, scroll), 1);
    FOR_LOOP(i, 2) foot[i]->health.value = BIR_LIFE - BIR_REGEN - 10;
    T_ASSERT(bir_run(BIR_WAIT));
    T_EQ(bir_charges(hero, scroll), 0);
    bir_restore_world(f);
}

#endif
