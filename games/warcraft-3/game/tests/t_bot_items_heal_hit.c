#ifdef BZ_TESTS

/* Issue #580: when a computer Hero drinks its healing potion. 1.29.2 measured with build/retail pot1-pot4.j (eight
 * computer Paladins of 1000 life under StartMeleeAI, three Potions of Healing each, life held at 500): every one of
 * pot4's 24 drinks fell in the frame an enemy's weapon hit landed on the Hero, a Footman's or a Rifleman's missile, the
 * damage event of that hit already read the potion's life; each next one on the first hit after the 20 s cooldown. A
 * Hero that only attacked an enemy kept it at half its life for 30 s, as it did after
 * SetWidgetLife. The engine drank it on its item scan of once a second, in a fight or with an enemy within 800. Each
 * test drives the ordinary thinkers and the bots' own frame entry; none calls the item policy itself. */

#include "t_utils.h"
#include "../skills/s_skills.h"
#include "jass/jass.h"

void G_RunEntities(void);
void CM_ProcessPathJobs(uint32_t work_budget);

enum {
    BHH_HERO = MAKEFOURCC('H','p','a','l'),
    BHH_FOE = MAKEFOURCC('h','f','o','o'),
    BHH_BOT = 2,     // player slot of the computer player whose script runs
    BHH_ENEMY = 1,   // player slot hostile to it, whose units hit its Hero
    BHH_HUMAN = 3,   // player slot of a human player with a Hero of its own
    BHH_LIFE = 1000, // hit points; every unit's maximum, as the measured Paladins'
    BHH_HEAL = 180,  // hit points; the fixture potion's DataA, not the stock 250
    BHH_COOL = 20,   // s; the potion's Cool1, as stock AIh1's
    BHH_SCROLL = 130,  // hit points; the fixture Scroll of Healing's DataA, not the stock 150
    BHH_RESTORE = 470, // hit points; the fixture Potion of Restoration's DataA, not the stock 500
    BHH_FRIEND = 420,  // hit points; the maximum of the Hero's own Footmen beside it
};

/* AInv, a healing potion (AIh1 of class AIhe, no target), Scroll of Healing (AIha, Area 600) and Potion of
 * Restoration (AIre) as 1.29.2's AbilityData.slk has them, their amounts not stock. */
static char const bhh_ability_slk[] =
    "ID;PWXL;N;E\nB;X11;Y6;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"Cool1\"\nC;X5;K\"DataA1\"\nC;X6;K\"levels\"\n"
    "C;X7;K\"DataB1\"\nC;X8;K\"DataC1\"\nC;X9;K\"DataD1\"\nC;X10;K\"DataE1\"\nC;X11;K\"Area1\"\n"
    "C;X1;Y2;K\"AInv\"\nC;X2;K\"AInv\"\nC;X3;K\"_\"\nC;X5;K6\nC;X6;K1\nC;X7;K0\nC;X8;K1\nC;X9;K1\nC;X10;K1\n"
    "C;X1;Y3;K\"AIh1\"\nC;X2;K\"AIhe\"\nC;X3;K\"_\"\nC;X4;K20\nC;X5;K180\nC;X6;K1\n"
    "C;X1;Y4;K\"AIha\"\nC;X2;K\"AIha\"\nC;X3;K\"ground,air,friend,self,organic,vuln,invu\"\nC;X4;K25\nC;X5;K130\n"
    "C;X6;K1\nC;X11;K600\n"
    "C;X1;Y5;K\"AIre\"\nC;X2;K\"AIre\"\nC;X3;K\"_\"\nC;X4;K40\nC;X5;K470\nC;X6;K1\nC;X7;K190\n"
    "C;X1;Y6;K\"ANca\"\nC;X2;K\"ANca\"\nC;X5;K0.5\nC;X6;K1\nC;X11;K200\n"
    "E\n";

/* Potion of Healing as ItemData.slk has it, with the measured three charges: cooldown group AIhe. */
static ItemData_t bhh_potion = { .abilList = "AIh1", .cooldownID = "AIhe", .uses = 3, .usable = true, .perishable = true };
/* Scroll of Healing and Potion of Restoration, one use each. */
static ItemData_t bhh_scroll = { .abilList = "AIha", .cooldownID = "AIha", .uses = 1, .usable = true, .perishable = true };
static ItemData_t bhh_resto = { .abilList = "AIre", .cooldownID = "AIre", .uses = 1, .usable = true, .perishable = true };

static UnitWeapons_t const bhh_weapons = { .attacksEnabled = 1 };

/* The world of one test, its enemy players in the game; returns the table it replaced. */
static slkTestData_t *bhh_install(slkTestData_t *abil) {
    mapInfo_t *info;
    reset_entities();
    setup_test_world();
    info = (mapInfo_t *)level.mapinfo;
    info->players[BHH_ENEMY].playerType = kPlayerTypeHuman;
    info->players[BHH_HUMAN].playerType = kPlayerTypeHuman;
    info->players[BHH_BOT].playerType = kPlayerTypeComputer;
    memset(level.alliances, 0, sizeof(level.alliances));
    level.framenum = 50;
    level.time = level.framenum * FRAMETIME;
    return G_SetSLKRows("AbilityData", abil);
}

static void bhh_restore(slkTestData_t *abil, slkTestData_t *old) {
    G_BotStop(BHH_BOT);
    reset_entities();
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(abil);
}

/* A live ground unit on the ordinary thinker that acquires an enemy within 600; `attack` its weapon, or none. */
static edict_t *bhh_unit(uint32_t class_id, float x, uint32_t player, unitAttack_t const *attack) {
    edict_t *unit = alloc_test_unit(class_id, x, 0);
    unit->s.player = player;
    unit->svflags |= SVF_MONSTER;
    unit->targtype = TARG_GROUND;
    unit->spawn_time = level.time;
    unit->health.value = unit->health.max_value = BHH_LIFE;
    unit->stand = unit_stand; unit->die = unit_die; unit->think = monster_think; unit->movetype = MOVETYPE_STEP;
    unit->unitinfo.MoveSpeed = 270.0f; unit->unitinfo.TurnSpeed = 1.0f;
    unit->collision = 16.0f;
    unit->runtime.acquisition_range = 600.0f;
    unit->data.UnitWeapons = attack ? &bhh_weapons : NULL;
    unit->unit_state->attack1 = attack ? *attack : MAKE(unitAttack_t, .type = ATK_NONE);
    gi.LinkEntity(unit);
    unit->stand(unit);
    return unit;
}

/* A Footman's sword and a Rifleman's missile: 11 a hit. */
static unitAttack_t const bhh_sword = { .type = ATK_NORMAL, .weapon = WPN_NORMAL, .damageBase = 10, .numberOfDice = 1, .sidesPerDie = 1, .cooldown = 1.35f, .damagePoint = 0.5f, .range = 90.0f, .targetsAllowed = WC3_TARGET_FLAG_GROUND };
static unitAttack_t const bhh_rifle = { .type = ATK_PIERCE, .weapon = WPN_MISSILE, .damageBase = 10, .numberOfDice = 1, .sidesPerDie = 1, .cooldown = 1.5f, .damagePoint = 0.17f, .range = 400.0f, .rangeBuffer = 250.0f, .targetsAllowed = WC3_TARGET_FLAG_GROUND, .projectile.speed = 1800.0f };

/* A Paladin of `player` at `life` of its hit points carrying `data`'s item, and an enemy `gap` away with `attack`. */
static edict_t *bhh_hero_with(uint32_t player, float life, float gap, unitAttack_t const *attack, ItemData_t *data) {
    static UnitAbilities_t const abilities = { .abilList = "AInv", .heroAbilList = "" };
    static UnitBalance_t const balance = { .strength = 20 };
    static unitAttack_t const fist = { .type = ATK_NORMAL, .weapon = WPN_NORMAL, .damageBase = 1, .numberOfDice = 1, .sidesPerDie = 1, .cooldown = 2.0f, .damagePoint = 0.4f, .range = 100.0f, .targetsAllowed = WC3_TARGET_FLAG_GROUND };
    edict_t *hero = bhh_unit(BHH_HERO, 0, player, &fist), *item = alloc_test_unit(MAKEFOURCC('I','0','0','0'), 0, 0);
    hero->data.UnitAbilities = &abilities;
    hero->data.UnitBalance = &balance;
    hero->health.value = life;
    item->targtype = TARG_ITEM;
    item->movetype = MOVETYPE_NONE;
    item->data.ItemData = data;
    G_AddItem(item);
    G_GetItem(item)->inventory_slot = -1;
    G_GetItem(item)->in_world = true;
    G_GetItem(item)->charges = (uint32_t)data->uses;
    gi.LinkEntity(item);
    T_ASSERT(G_AddItemToSlot(hero, item, (uint32_t)G_FindFreeInventorySlot(hero)));
    T_NOT_NULL(bhh_unit(BHH_FOE, gap, BHH_ENEMY, attack));
    return hero;
}

static edict_t *bhh_hero(uint32_t player, float life, float gap, unitAttack_t const *attack) {
    return bhh_hero_with(player, life, gap, attack, &bhh_potion);
}

/* `unit` made a Peasant, no Hero, that keeps its inventory: pot6 and pot7 gave their Peasants AInv by UnitAddAbility. */
static edict_t *bhh_peasant(edict_t *unit) {
    static UnitBalance_t const balance = { .speed = 190 };
    unit->class_id = MAKEFOURCC('h','p','e','a');
    unit->data.UnitBalance = &balance;
    T_ASSERT(!G_UnitIsHero(unit) && G_InventoryCapacity(unit) > 0);
    return unit;
}

/* The enemy unit of the test, the one bhh_hero_with put beside the Hero. */
static edict_t *bhh_foe(void) {
    FILTER_EDICTS(unit, unit->inuse && unit->s.player == BHH_ENEMY && (unit->svflags & SVF_MONSTER)) return unit;
    return NULL;
}

/* Potions left in `hero`'s pack. */
static uint32_t bhh_left(edict_t *hero) {
    FOR_LOOP(slot, MAX_INVENTORY)
        if (G_InventoryItem(hero, slot)) return G_ItemCharges(G_InventoryItem(hero, slot));
    return 0;
}

/* One game frame through the thinkers and the bots' own frame entry, `hero` held at `life` first when it is above 0,
 * as the probes set their Paladins' life against the potion. */
static bool bhh_frame(edict_t *hero, float life) {
    if (!level.bots[BHH_BOT].vm && !start_test_computer(BHH_BOT)) return false;
    if (life > 0.0f) hero->health.value = life;
    level.time += FRAMETIME;
    level.framenum++;
    G_RunEntities();
    CM_ProcessPathJobs(65536);
    G_BotRunFrame();
    return level.bots[BHH_BOT].vm && !jass_rterror_pending(level.bots[BHH_BOT].vm);
}

/* Share the live AI and potion fixture with secondary hit tests. */
void bhh_secondary(void (*hit)(edict_t *, edict_t *, edict_t *)) {
    slkTestData_t *abil = parse_slk_string(bhh_ability_slk), *old = bhh_install(abil);
    edict_t *hero = bhh_hero(BHH_BOT, BHH_LIFE, -160, &bhh_sword);
    edict_t *foe = bhh_foe(), *primary = bhh_unit(BHH_FOE, -60, BHH_BOT, NULL);
    T_ASSERT(bhh_frame(hero, BHH_LIFE));
    hero->unit_state->armor_value = 0;
    /* A 20-point hit crosses the threshold. Only the next hit may use the potion. */
    hero->health.value = BHH_LIFE - BHH_HEAL + 10;
    hit(foe, primary, hero);
    T_FEQ(hero->health.value, BHH_LIFE - BHH_HEAL - 10, 0.01f);
    T_EQ(bhh_left(hero), 3);
    hero->health.value = 405;
    hero->hurt_time = 0;
    hit(foe, primary, hero);
    T_EQ(bhh_left(hero), 2);
    T_FEQ(hero->health.value, 405 + BHH_HEAL - 20, 0.01f);
    bhh_restore(abil, old);
}

/* Frames until `hero` at `life` drinks, at most `limit`; true when it drank in the frame of a hit and no earlier. */
static bool bhh_drinks_on_hit(edict_t *hero, float life, uint32_t limit) {
    uint32_t const left = bhh_left(hero);
    FOR_LOOP(i, limit) {
        if (!bhh_frame(hero, life)) return false;
        if (bhh_left(hero) < left) return hero->hurt_time == level.time;
    }
    return false;
}

/* pot1, pot4: a Footman's hit on a Paladin at half its life; the potion went in that hit's frame. */
TEST(wc3_bot_items_heal_hit, drinks_as_a_sword_hit_lands) {
    slkTestData_t *abil = parse_slk_string(bhh_ability_slk), *old = bhh_install(abil);
    edict_t *hero = bhh_hero(BHH_BOT, BHH_LIFE / 2, 80, &bhh_sword);

    T_ASSERT(bhh_drinks_on_hit(hero, BHH_LIFE / 2, 50));
    T_EQ(bhh_left(hero), 2);
    bhh_restore(abil, old);
}

/* pot4: a Rifleman's missile landing did the same; the hit is the missile's impact, not the shot. */
TEST(wc3_bot_items_heal_hit, drinks_as_a_missile_lands) {
    slkTestData_t *abil = parse_slk_string(bhh_ability_slk), *old = bhh_install(abil);
    edict_t *hero = bhh_hero(BHH_BOT, BHH_LIFE / 2, 350, &bhh_rifle);
    uint32_t shot = 0;

    FOR_LOOP(i, 50) {
        T_ASSERT(bhh_frame(hero, BHH_LIFE / 2));
        FILTER_EDICTS(missile, missile->inuse && missile->missile) shot = shot ? shot : level.framenum;
        if (bhh_left(hero) < 3) break;
    }
    T_ASSERT(shot != 0);
    T_EQ(bhh_left(hero), 2);
    T_EQ(hero->hurt_time, level.time);
    T_ASSERT(level.framenum > shot);
    bhh_restore(abil, old);
}

/* The potion lands before the hit's damage, as 1.29.2's damage event read the potion's life: a hit of 11 that would
 * kill a Hero at 5 finds it at 5 + the heal. */
TEST(wc3_bot_items_heal_hit, potion_lands_before_the_damage) {
    slkTestData_t *abil = parse_slk_string(bhh_ability_slk), *old = bhh_install(abil);
    edict_t *hero = bhh_hero(BHH_BOT, 5, 80, &bhh_sword);

    T_ASSERT(bhh_drinks_on_hit(hero, 0, 50));
    T_ASSERT(!M_IsDead(hero));
    T_FEQ(hero->health.value, 5 + BHH_HEAL - 11, 0.5f);
    bhh_restore(abil, old);
}

/* pot2: a Paladin at half its life that only attacked an enemy beside it, one that never hit back, kept it 30 s. */
TEST(wc3_bot_items_heal_hit, kept_while_the_hero_only_attacks) {
    slkTestData_t *abil = parse_slk_string(bhh_ability_slk), *old = bhh_install(abil);
    edict_t *hero = bhh_hero(BHH_BOT, BHH_LIFE / 2, 80, NULL);

    FOR_LOOP(i, 50) T_ASSERT(bhh_frame(hero, BHH_LIFE / 2));
    T_ASSERT(unit_affectingcombat(hero));
    T_EQ(bhh_left(hero), 3);
    bhh_restore(abil, old);
}

/* Any damage asks the pack, before it is dealt: 1.29.2 healed before a Storm Bolt's too (#1652), as its handler stands in the
 * one function all damage goes through (0x667910). Ours asked at weapon hits and at UnitDamageTarget alone. A wound the hit
 * itself makes waits for the next one. */
TEST(wc3_bot_items_heal_hit, drinks_as_any_damage_comes_in) {
    slkTestData_t *abil = parse_slk_string(bhh_ability_slk), *old = bhh_install(abil);
    edict_t *hero = bhh_hero(BHH_BOT, BHH_LIFE - BHH_HEAL + 5, 80, NULL), *foe = bhh_foe();

    T_NOT_NULL(foe);
    T_ASSERT(bhh_frame(hero, 0));
    T_Damage(hero, foe, 11);
    T_EQ(hero->hurt_time, level.time);
    FOR_LOOP(i, 30) T_ASSERT(bhh_frame(hero, BHH_LIFE / 2));
    T_EQ(bhh_left(hero), 3);
    T_Damage(hero, foe, 11);
    T_EQ(bhh_left(hero), 2);
    T_FEQ(hero->health.value, BHH_LIFE / 2 + BHH_HEAL - 11, 0.5f);
    bhh_restore(abil, old);
}

/* A human player's Hero never drinks by itself, hit or not. */
TEST(wc3_bot_items_heal_hit, human_players_hero_keeps_it) {
    slkTestData_t *abil = parse_slk_string(bhh_ability_slk), *old = bhh_install(abil);
    edict_t *hero = bhh_hero(BHH_HUMAN, BHH_LIFE / 2, 80, &bhh_sword);
    uint32_t hit = 0;

    FOR_LOOP(i, 50) {
        T_ASSERT(bhh_frame(hero, BHH_LIFE / 2));
        if (hero->hurt_time == level.time) hit++;
    }
    T_ASSERT(hit > 0);
    T_EQ(bhh_left(hero), 3);
    bhh_restore(abil, old);
}

/* pot1, pot4: each next potion on the first hit after the cooldown; a hit 0.03 s before it ended was passed over. */
TEST(wc3_bot_items_heal_hit, next_on_the_first_hit_after_the_cooldown) {
    slkTestData_t *abil = parse_slk_string(bhh_ability_slk), *old = bhh_install(abil);
    edict_t *hero = bhh_hero(BHH_BOT, BHH_LIFE / 2, 80, &bhh_sword);
    uint32_t first, ready, hit = 0;

    T_ASSERT(bhh_drinks_on_hit(hero, BHH_LIFE / 2, 50));
    first = level.time;
    ready = first + BHH_COOL * 1000;
    while (bhh_left(hero) == 2 && level.time < ready + 5000) {
        T_ASSERT(bhh_frame(hero, BHH_LIFE / 2));
        if (!hit && hero->hurt_time == level.time && level.time >= ready) hit = level.time;
    }
    T_EQ(bhh_left(hero), 1);
    T_ASSERT(hit != 0);
    T_EQ(level.time, hit);
    bhh_restore(abil, old);
}

/* pot5: a Scroll of Healing was read in the frame of the Footman's first hit, before its damage (650 at the damage
 * event for 500 + 150), once the Hero missed its whole heal. */
TEST(wc3_bot_items_heal_hit, scroll_of_healing_read_as_a_hit_lands) {
    slkTestData_t *abil = parse_slk_string(bhh_ability_slk), *old = bhh_install(abil);
    edict_t *hero = bhh_hero_with(BHH_BOT, BHH_LIFE / 2, 80, &bhh_sword, &bhh_scroll);

    T_ASSERT(bhh_drinks_on_hit(hero, 0, 50));
    T_EQ(bhh_left(hero), 0);
    T_FEQ(hero->health.value, BHH_LIFE / 2 + BHH_SCROLL - 11, 0.5f);
    bhh_restore(abil, old);
}

/* pot5: kept 40 s by a Paladin at half its life that only attacked a paused enemy, and by one at full life while an
 * enemy hit its two Footmen at 200 of 420 beside it: the scroll counts the Hero's own wound and hits. */
TEST(wc3_bot_items_heal_hit, scroll_of_healing_kept_without_a_hit_on_the_hero) {
    slkTestData_t *abil = parse_slk_string(bhh_ability_slk), *old = bhh_install(abil);
    edict_t *hero = bhh_hero_with(BHH_BOT, BHH_LIFE / 2, 80, NULL, &bhh_scroll), *foe = bhh_foe();
    edict_t *whole = bhh_hero_with(BHH_BOT, BHH_LIFE, 1500, NULL, &bhh_scroll), *friends[2];

    FOR_LOOP(i, 2) {
        friends[i] = bhh_unit(BHH_FOE, 1500 + 60 * (float)i, BHH_BOT, NULL);
        friends[i]->health.max_value = BHH_FRIEND;
        friends[i]->health.value = 200;
    }
    FOR_LOOP(i, 30) {
        T_ASSERT(bhh_frame(hero, BHH_LIFE / 2));
        if (i % 10 == 0) FOR_LOOP(k, 2) S_ResolveAttackHit(foe, friends[k], 1);
    }
    T_EQ(bhh_left(hero), 1);
    T_EQ(bhh_left(whole), 1);
    bhh_restore(abil, old);
}

/* pot5: a Potion of Restoration at 90 life went on the Footman's first hit (590 at the damage event); ri1/ri2's
 * Heroes kept it at 101 and 105 in a fight. The life is the one before the hit's damage. */
TEST(wc3_bot_items_heal_hit, restoration_on_a_hit_under_a_hundred_life) {
    slkTestData_t *abil = parse_slk_string(bhh_ability_slk), *old = bhh_install(abil);
    edict_t *hero = bhh_hero_with(BHH_BOT, 105, 80, NULL, &bhh_resto), *foe = bhh_foe();

    T_ASSERT(bhh_frame(hero, 0));
    foe->unit_state->attack1.type = ATK_NORMAL;
    S_ResolveAttackHit(foe, hero, 1);
    T_EQ(bhh_left(hero), 1);
    hero->health.value = 90;
    FOR_LOOP(i, 30) T_ASSERT(bhh_frame(hero, 90));
    T_EQ(bhh_left(hero), 1);
    S_ResolveAttackHit(foe, hero, 1);
    T_EQ(bhh_left(hero), 0);
    T_FEQ(hero->health.value, 90 + BHH_RESTORE - 1, 0.5f);
    bhh_restore(abil, old);
}

/* pot6, pot7: a computer Peasant given an inventory drank its potion, read its Scroll of Healing and drank its
 * Restoration at 90 in the frame of the Footman's hit, as the Heroes did; the engine left a non-Hero's items alone. */
TEST(wc3_bot_items_heal_hit, non_hero_with_an_inventory_uses_them_on_a_hit) {
    slkTestData_t *abil = parse_slk_string(bhh_ability_slk), *old = bhh_install(abil);
    edict_t *peasant = bhh_peasant(bhh_hero_with(BHH_BOT, BHH_LIFE / 2, 80, &bhh_sword, &bhh_scroll));

    T_ASSERT(bhh_drinks_on_hit(peasant, 0, 50));
    T_EQ(bhh_left(peasant), 0);
    bhh_restore(abil, old);
    abil = parse_slk_string(bhh_ability_slk), old = bhh_install(abil);
    peasant = bhh_peasant(bhh_hero_with(BHH_BOT, 90, 80, &bhh_sword, &bhh_resto));
    T_ASSERT(bhh_drinks_on_hit(peasant, 90, 50));
    T_EQ(bhh_left(peasant), 0);
    bhh_restore(abil, old);
}

/* pot7: such a Peasant kept its potion at half its life while it only attacked a paused enemy, and at 90 with its
 * Restoration and no enemy near. */
TEST(wc3_bot_items_heal_hit, non_hero_keeps_them_without_a_hit) {
    slkTestData_t *abil = parse_slk_string(bhh_ability_slk), *old = bhh_install(abil);
    edict_t *peasant = bhh_peasant(bhh_hero(BHH_BOT, BHH_LIFE / 2, 80, NULL));

    FOR_LOOP(i, 30) T_ASSERT(bhh_frame(peasant, BHH_LIFE / 2));
    T_EQ(bhh_left(peasant), 3);
    bhh_restore(abil, old);
}

#endif
