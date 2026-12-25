#ifdef BZ_TESTS

/* Issue #580: a computer player's Hero never placed its Healing Wards. 1.29.2 measured with build/retail resto*.j
 * (a lone Paladin of 1000 life of a Human computer under the melee AI, the item in its pack, life held or falling
 * under a Footman's blows): wards went down only in a fight and only under about four fifths of its life, at 780,
 * 776, 775, 600, 588, 500 and 300; never at full life beside three wounded Footmen of its own, never with no enemy
 * near, at 500 or 800. Each test puts the Hero into the situation through the ordinary thinkers and the bots' own
 * frame entry; no test calls the item policy itself. */

#include "t_utils.h"
#include "../skills/s_skills.h"
#include "jass/jass.h"

void G_RunEntities(void);
void CM_ProcessPathJobs(uint32_t work_budget);

enum {
    BW_HERO = MAKEFOURCC('H','p','a','l'),
    BW_FOE = MAKEFOURCC('n','o','g','r'),
    BW_BOT = 2, // player slot of the computer player whose script runs
    BW_HUMAN = 0, // player slot without a script: a person's
    BW_ENEMY = 1, // player slot hostile to both
    BW_LIFE = 1000, // hit points; every unit's maximum, as the measured Paladin's
    BW_WAIT = 60, // frames; six seconds, six scans of the item policy
};

/* The rows as 1.29.2's AbilityData.slk has them (AIhw, an item alias of Healing Ward: no target list, no cooldown,
 * 500 range, a 30 s ward; Aoar, the ward's aura), except the ward's unit: a Footman, a unit type the fixture data has
 * (it has no ohwd), which UnitAbilities below gives the ward's Aoar so that the live ward reaches the Hero. */
static const char bw_ability_slk[] =
    "ID;PWXL;N;E\nB;X15;Y4;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"Cool1\"\nC;X5;K\"Rng1\"\nC;X6;K\"DataA1\"\n"
    "C;X7;K\"Dur1\"\nC;X8;K\"HeroDur1\"\nC;X9;K\"BuffID1\"\nC;X10;K\"UnitID1\"\nC;X11;K\"DataB1\"\nC;X12;K\"DataC1\"\n"
    "C;X13;K\"DataD1\"\nC;X14;K\"DataE1\"\nC;X15;K\"Area1\"\n"
    "C;X1;Y2;K\"AInv\"\nC;X2;K\"AInv\"\nC;X3;K\"_\"\nC;X6;K6\nC;X11;K0\nC;X12;K1\nC;X13;K1\nC;X14;K1\n"
    "C;X1;Y3;K\"AIhw\"\nC;X2;K\"Ahwd\"\nC;X3;K\"_\"\nC;X4;K0\nC;X5;K500\nC;X7;K30\nC;X8;K30\nC;X9;K\"Bhwd\"\n"
    "C;X10;K\"hfoo\"\n"
    "C;X1;Y4;K\"Aoar\"\nC;X2;K\"Aoar\"\nC;X3;K\"ground,air,organic,vuln,invu,friend,neutral\"\nC;X6;K0.02\n"
    "C;X9;K\"Boar\"\nC;X11;K1\nC;X15;K500\n"
    "E\n";

static const char bw_unit_slk[] =
    "ID;PWXL;N;E\nB;X3;Y2;D0\n"
    "C;X1;Y1;K\"unitAbilID\"\nC;X2;K\"auto\"\nC;X3;K\"abilList\"\n"
    "C;X1;Y2;K\"hfoo\"\nC;X2;K\"_\"\nC;X3;K\"Aoar\"\n"
    "E\n";

/* Healing Wards as ItemData.slk has them: three charges, cooldown group Ahwd. */
static ItemData_t bw_wards = { .abilList = "AIhw", .cooldownID = "Ahwd", .uses = 3, .usable = true, .perishable = true };

static UnitWeapons_t const bw_weapons = { .attacksEnabled = 1 };

/* The swapped-in table of one test and what it replaced. */
typedef struct { slkTestData_t *abil, *units, *old_abil, *old_units; } bwFix_t;

static bwFix_t bw_install(void) {
    bwFix_t f = { parse_slk_string(bw_ability_slk), parse_slk_string(bw_unit_slk) };
    mapInfo_t *info;
    reset_entities();
    setup_test_world();
    info = (mapInfo_t *)level.mapinfo; /* players in the game, so that they are each other's enemies */
    info->players[BW_HUMAN].playerType = info->players[BW_ENEMY].playerType = kPlayerTypeHuman;
    info->players[BW_BOT].playerType = kPlayerTypeComputer;
    memset(level.alliances, 0, sizeof(level.alliances));
    f.old_abil = G_SetSLKRows("AbilityData", f.abil);
    f.old_units = G_SetSLKRows("UnitAbilities", f.units);
    level.time = 5000;
    return f;
}

static void bw_restore(bwFix_t f) {
    G_BotStop(BW_BOT);
    reset_entities();
    G_SetSLKRows("UnitAbilities", f.old_units);
    G_SetSLKRows("AbilityData", f.old_abil);
    free_slk_rows(f.units);
    free_slk_rows(f.abil);
}

/* A live ground unit on the ordinary thinker with a melee attack of 10, which acquires an enemy within 600. */
static edict_t *bw_unit(uint32_t class_id, float x, uint32_t player) {
    edict_t *unit = alloc_test_unit(class_id, x, 0);
    unit->s.player = player;
    unit->svflags |= SVF_MONSTER;
    unit->targtype = TARG_GROUND;
    unit->health.value = unit->health.max_value = BW_LIFE;
    unit->stand = unit_stand; unit->die = unit_die; unit->think = monster_think; unit->movetype = MOVETYPE_STEP;
    unit->unitinfo.MoveSpeed = 270.0f; unit->unitinfo.TurnSpeed = 1.0f;
    unit->collision = 16.0f;
    unit->runtime.acquisition_range = 600.0f;
    unit->data.UnitWeapons = &bw_weapons;
    unit->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = WPN_NORMAL, .damageBase = 10, .numberOfDice = 1, .sidesPerDie = 1, .cooldown = 1.5f, .damagePoint = 0.3f, .range = 100.0f, .targetsAllowed = WC3_TARGET_FLAG_GROUND);
    gi.LinkEntity(unit);
    unit->stand(unit);
    return unit;
}

/* A Paladin of `player` at `x` at `life` of its hit points, carrying Healing Wards. */
static edict_t *bw_hero(float x, uint32_t player, float life) {
    static UnitAbilities_t const abilities = { .abilList = "AInv", .heroAbilList = "" };
    static UnitBalance_t const balance = { .strength = 20 };
    edict_t *hero = bw_unit(BW_HERO, x, player), *item = alloc_test_unit(MAKEFOURCC('I','0','0','0'), x, 0);
    hero->data.UnitAbilities = &abilities;
    hero->data.UnitBalance = &balance;
    hero->mana.value = hero->mana.max_value = 155;
    hero->health.value = BW_LIFE * life;
    item->targtype = TARG_ITEM;
    item->movetype = MOVETYPE_NONE;
    item->data.ItemData = &bw_wards;
    G_AddItem(item);
    G_GetItem(item)->inventory_slot = -1;
    G_GetItem(item)->in_world = true;
    G_GetItem(item)->charges = (uint32_t)bw_wards.uses;
    gi.LinkEntity(item);
    T_ASSERT(G_AddItemToSlot(hero, item, (uint32_t)G_FindFreeInventorySlot(hero)));
    return hero;
}

/* An idle script for the computer player, with the policies stock common.ai turns on, then `frames` game frames
 * through the thinkers and the bots' own frame entry. */
static bool bw_run(uint32_t frames) {
    if (!level.bots[BW_BOT].vm) {
        if (!start_test_computer(BW_BOT)) return false;
        level.bots[BW_BOT].flags |= BOT_HEROES_FLEE | BOT_HEROES_TAKE_ITEM;
    }
    FOR_LOOP(i, frames) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
        CM_ProcessPathJobs(65536);
        G_BotRunFrame();
    }
    return level.bots[BW_BOT].vm && !jass_rterror_pending(level.bots[BW_BOT].vm);
}

/* Charges left on the Healing Wards in `hero`'s pack, 0 once they are used up. */
static uint32_t bw_left(edict_t *hero) {
    FOR_LOOP(slot, MAX_INVENTORY)
        if (G_InventoryItem(hero, slot)) return G_ItemCharges(G_InventoryItem(hero, slot));
    return 0;
}

/* The live wards `hero` placed. */
static uint32_t bw_wards_out(edict_t const *hero) {
    uint32_t count = 0;
    FILTER_EDICTS(ward, ward->inuse && ward->owner == hero && ward->summon_ability && !M_IsDead(ward)) count++;
    return count;
}

/* Under four fifths of its life in a fight the Hero places a ward, and no second while the first lives: retail's
 * Paladin placed one at 780 of 1000 three seconds into the fight and its life climbed back to 924. The look round ends at the
 * first friend who needs one, so the enemy has to be met before him, west of him here (ward-enemy-first). */
TEST(wc3_bot_items_ward, hurt_fighting_hero_places_one_ward) {
    bwFix_t f = bw_install();
    edict_t *hero = bw_hero(0, BW_BOT, 0.7f);

    T_NOT_NULL(bw_unit(BW_FOE, -90, BW_ENEMY));
    T_ASSERT(bw_run(BW_WAIT));
    T_EQ(bw_left(hero), 2);
    T_EQ(bw_wards_out(hero), 1);
    hero->health.value = BW_LIFE * 0.5f;
    T_ASSERT(bw_run(BW_WAIT));
    T_EQ(bw_left(hero), 2); /* the live ward, reaching the Hero, holds the next one back */
    bw_restore(f);
}

/* ward-friend-first: with the wounded Hero met before its enemy the look round ends without one. Ours placed it. */
TEST(wc3_bot_items_ward, hero_met_before_its_enemy_keeps_its_wards) {
    bwFix_t f = bw_install();
    edict_t *hero = bw_hero(0, BW_BOT, 0.7f), *foe = bw_unit(BW_FOE, 290, BW_ENEMY);

    hero->runtime.acquisition_range = foe->runtime.acquisition_range = 0;
    T_ASSERT(bw_run(BW_WAIT + 5));
    T_EQ(bw_left(hero), 3);
    bw_restore(f);
}

/* At 85% of its life in the same fight it keeps them, as retail's at 800 held for 14 s. */
TEST(wc3_bot_items_ward, lightly_hurt_fighting_hero_keeps_its_wards) {
    bwFix_t f = bw_install();
    edict_t *hero = bw_hero(0, BW_BOT, 0.85f);

    T_NOT_NULL(bw_unit(BW_FOE, 90, BW_ENEMY));
    T_ASSERT(bw_run(BW_WAIT));
    T_EQ(bw_left(hero), 3);
    T_EQ(bw_wards_out(hero), 0);
    bw_restore(f);
}

/* With no enemy near it keeps them at half its life, as retail's at 500 for 14 s. */
TEST(wc3_bot_items_ward, quiet_hurt_hero_keeps_its_wards) {
    bwFix_t f = bw_install();
    edict_t *hero = bw_hero(0, BW_BOT, 0.5f);

    T_ASSERT(bw_run(BW_WAIT));
    T_EQ(bw_left(hero), 3);
    bw_restore(f);
}

/* A person's Hero is never helped. */
TEST(wc3_bot_items_ward, human_players_hero_keeps_its_wards) {
    bwFix_t f = bw_install();
    edict_t *hero = bw_hero(0, BW_HUMAN, 0.5f);

    T_NOT_NULL(bw_unit(BW_FOE, 90, BW_ENEMY));
    T_ASSERT(bw_run(BW_WAIT));
    T_EQ(bw_left(hero), 3);
    bw_restore(f);
}

#endif
