#ifdef BZ_TESTS

/* Issue #580: a computer player's Hero used only its restore items and Town Portal; every other item stayed in the
 * pack. 1.29.2 measured with tools/parity/probes/ai-hero-items.j (a Paladin of a Human computer given the items,
 * then a quiet spell, a fight with four Ogres and a flight at a sixth of its life) uses its Wand of the Wind within two
 * seconds of a fight's start, at full life; drinks a Potion of Invulnerability at 100 life or less, or uses Invisibility
 * or its Staff at a fifth of its life once an enemy is at it (and not in the 25 s before, hurt as much with no enemy
 * near). What each item waits for stands in docs/games/warcraft-3/ai-item-rules.md, and bot_item_notice.inc tests the
 * scrolls and wands that need friends or a crowd (#1652). Each test puts the Hero into the situation through the ordinary
 * thinkers (acquisition, the attack loop) and the bots' own frame entry; no test calls the item policy itself. */

#include "../g_local.h"
#include "../skills/s_skills.h"
#include "jass/jass.h"
#include "shared/test.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
slkTestData_t *parse_slk_string(char const *slk_text);
void free_slk_rows(slkTestData_t *rows);
void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);
void CM_ProcessPathJobs(uint32_t work_budget);

enum {
    IC_HERO = MAKEFOURCC('H','p','a','l'),
    IC_HALL = MAKEFOURCC('h','t','o','w'),
    IC_FOE = MAKEFOURCC('n','o','g','r'),
    IC_BOT = 2, // player slot of the computer player whose script runs
    IC_HUMAN = 0, // player slot without a script: a person's
    IC_ENEMY = 1, // player slot hostile to both
    IC_LIFE = 1000, // hit points; every unit's maximum, a hundred 10-damage hits
    IC_WAIT = 60, // frames; six seconds, six scans of the item policy
};

/* The rows as 1.29.2's AbilityData.slk has them (alias and class, target lists, cooldowns, ranges, Area, durations,
 * BuffID), except two amounts: Roar's 0.30 (stock 0.25) and the Protection scroll's 3 armor (stock 2). Staff of
 * Teleportation's AImt is an alias of Mass Teleport (AHmt) with a 3 s delay; the Anti-magic Potion's AIxs one of
 * Aami. */
static const char ic_ability_slk[] =
    "ID;PWXL;N;E\nB;X16;Y25;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"Cool1\"\nC;X5;K\"Rng1\"\nC;X6;K\"Area1\"\n"
    "C;X7;K\"DataA1\"\nC;X8;K\"DataB1\"\nC;X9;K\"DataC1\"\nC;X10;K\"DataD1\"\nC;X11;K\"DataE1\"\nC;X12;K\"Dur1\"\n"
    "C;X13;K\"HeroDur1\"\nC;X14;K\"BuffID1\"\nC;X15;K\"item\"\nC;X16;K\"UnitID1\"\n"
    "C;X1;Y2;K\"AInv\"\nC;X2;K\"AInv\"\nC;X3;K\"_\"\nC;X7;K6\nC;X8;K0\nC;X9;K1\nC;X10;K1\nC;X11;K1\n"
    "C;X1;Y3;K\"AIrr\"\nC;X2;K\"Aroa\"\nC;X3;K\"air,ground,friend,self\"\nC;X4;K0\nC;X6;K500\nC;X7;K0.3\n"
    "C;X12;K45\nC;X13;K45\nC;X14;K\"Broa\"\n"
    "C;X1;Y4;K\"AIda\"\nC;X2;K\"AIda\"\nC;X3;K\"ground,air,friend,self,invu,vuln\"\nC;X4;K0\nC;X5;K250\n"
    "C;X6;K600\nC;X7;K3\nC;X12;K30\nC;X13;K30\nC;X14;K\"Bdef\"\n"
    "C;X1;Y5;K\"AIcy\"\nC;X2;K\"Acyc\"\nC;X3;K\"ground,enemy,neutral\"\nC;X4;K0\nC;X5;K600\nC;X7;K1\n"
    "C;X12;K20\nC;X13;K5.6\nC;X14;K\"Bcyc,Bcy2\"\n"
    "C;X1;Y6;K\"AIvu\"\nC;X2;K\"AIvu\"\nC;X3;K\"vuln,invu\"\nC;X4;K45\nC;X12;K15\nC;X13;K15\nC;X14;K\"Bvul\"\n"
    "C;X1;Y7;K\"AIv1\"\nC;X2;K\"AIvi\"\nC;X3;K\"_\"\nC;X4;K0\nC;X12;K120\nC;X13;K120\nC;X14;K\"Binv\"\n"
    "C;X1;Y8;K\"AImt\"\nC;X2;K\"AHmt\"\nC;X3;K\"ground,structure,vuln,invu,player,neutral,ally\"\nC;X4;K90\n"
    "C;X5;K99999\nC;X6;K50\nC;X7;K1\nC;X8;K3\nC;X9;K1\n"
    "C;X1;Y9;K\"AIxs\"\nC;X2;K\"Aami\"\nC;X3;K\"air,ground\"\nC;X4;K30\nC;X7;K0\nC;X8;K10\nC;X12;K15\nC;X13;K15\n"
    "C;X14;K\"Bams,Bam2\"\n"
    "C;X1;Y10;K\"AIsp\"\nC;X2;K\"AIsp\"\nC;X3;K\"_\"\nC;X4;K0\nC;X7;K0.6\nC;X12;K45\nC;X13;K45\nC;X14;K\"Bspe\"\n"
    "C;X1;Y11;K\"AIsa\"\nC;X2;K\"AIsa\"\nC;X3;K\"air,ground,friend,self,vuln,invu\"\nC;X4;K60\nC;X6;K600\nC;X7;K2\n"
    "C;X12;K10\nC;X13;K10\nC;X14;K\"Bspe\"\n"
    "C;X1;Y12;K\"AIls\"\nC;X2;K\"Alsh\"\nC;X3;K\"ground,friend,enemy,neutral\"\nC;X4;K10\nC;X5;K600\nC;X6;K160\n"
    "C;X7;K20\nC;X12;K20\nC;X13;K20\nC;X14;K\"Blsh,Blsa\"\nC;X15;K1\n"
    "C;X1;Y13;K\"AIin\"\nC;X2;K\"AUin\"\nC;X3;K\"ground,structure,debris,enemy,neutral\"\nC;X4;K20\nC;X5;K900\n"
    "C;X6;K250\nC;X7;K50\nC;X8;K180\nC;X9;K1\nC;X12;K4\nC;X13;K2\nC;X14;K\"BNin\"\nC;X15;K1\nC;X16;K\"ninf\"\n"
    "C;X1;Y14;K\"AIil\"\nC;X2;K\"AIil\"\nC;X3;K\"ground,air,friend,self\"\nC;X4;K0\nC;X5;K500\nC;X6;K200\n"
    "C;X7;K0\nC;X8;K2\nC;X12;K60\nC;X13;K60\nC;X14;K\"BIil\"\nC;X15;K1\n"
    "C;X1;Y15;K\"AIso\"\nC;X2;K\"AIso\"\nC;X3;K\"enemy,hero\"\nC;X4;K0\nC;X5;K500\nC;X15;K1\n"
    "C;X1;Y16;K\"AIdi\"\nC;X2;K\"AIdi\"\nC;X3;K\"air,ground,ward,invu,vuln,tree\"\nC;X4;K0\nC;X5;K500\nC;X6;K200\n"
    "C;X7;K0\nC;X8;K200\nC;X15;K1\n"
    "C;X1;Y17;K\"AIfd\"\nC;X2;K\"AIfs\"\nC;X3;K\"_\"\nC;X4;K20\nC;X6;K200\nC;X7;K1\nC;X9;K\"nrdr\"\nC;X12;K180\n"
    "C;X13;K180\nC;X14;K\"BFig\"\nC;X15;K1\n"
    "C;X1;Y18;K\"ANpr\"\nC;X2;K\"ANpr\"\nC;X3;K\"ground,air,vuln,invu,player,neutral\"\nC;X4;K30\nC;X5;K700\nC;X7;K15\n"
    "C;X15;K1\n"
    "C;X1;Y19;K\"Aste\"\nC;X2;K\"Aste\"\nC;X3;K\"notself\"\nC;X4;K10\nC;X5;K650\nC;X7;K50\nC;X8;K0\nC;X9;K1\nC;X10;K1\n"
    "C;X11;K1\nC;X15;K1\n"
    "C;X1;Y20;K\"AIdc\"\nC;X2;K\"AIdc\"\nC;X3;K\"air,ground,friend,self,enemy,invu,vuln\"\nC;X4;K0\nC;X5;K700\n"
    "C;X6;K400\nC;X9;K8\nC;X15;K1\n"
    "C;X1;Y21;K\"AIpv\"\nC;X2;K\"AIpv\"\nC;X3;K\"air,ground,enemy,organic\"\nC;X4;K60\nC;X7;K12\nC;X8;K0.75\nC;X12;K20\n"
    "C;X13;K20\nC;X14;K\"BIpv\"\nC;X15;K1\n"
    "C;X1;Y22;K\"AIct\"\nC;X2;K\"AIct\"\nC;X3;K\"_\"\nC;X4;K70\nC;X12;K30\nC;X13;K30\nC;X15;K1\n"
    "C;X1;Y23;K\"AIfg\"\nC;X2;K\"Aclf\"\nC;X3;K\"vuln,invu,structure\"\nC;X4;K15\nC;X5;K1000\nC;X6;K300\nC;X7;K2\n"
    "C;X12;K30\nC;X13;K30\nC;X14;K\"Bclf\"\nC;X15;K1\n"
    "C;X1;Y24;K\"AIco\"\nC;X2;K\"AIco\"\nC;X3;K\"air,ground,nonhero,enemy,neutral\"\nC;X4;K0\nC;X5;K750\nC;X7;K5\nC;X15;K1\n"
    "C;X1;Y25;K\"Asou\"\nC;X2;K\"Asou\"\nC;X3;K\"_\"\n" /* a Soul Gem's bond, on the Hero it took and on its carrier */
    "E\n";
/* The primary hall the Staff of Teleportation aims at. */
static const char ic_units_slk[] =
    "ID;PWXL;N;EBB;Y2;X2\n"
    "C;Y1;X1;K\"unitID\"\nC;Y1;X2;K\"buffType\"\n"
    "C;Y2;X1;K\"htow\"\nC;Y2;X2;K\"townhall\"\nE\n";

/* The items as ItemData.slk has them: abilities, cooldown groups, charges. */
#define IC_CHARGED(a, g, n) { .abilList = a, .cooldownID = g, .uses = n, .usable = true, .perishable = true }
static ItemData_t ic_beast = IC_CHARGED("AIrr", "Aroa", 1);
static ItemData_t ic_guard = IC_CHARGED("AIda", "AIda", 1);
static ItemData_t ic_wind = IC_CHARGED("AIcy", "Acyc", 3);
static ItemData_t ic_invul = IC_CHARGED("AIvu", "AIvu", 1);
static ItemData_t ic_invis = IC_CHARGED("AIv1", "AIvi", 1);
static ItemData_t ic_staff = { .abilList = "AImt", .cooldownID = "AHmt", .usable = true, .droppable = true };
static ItemData_t ic_magic = IC_CHARGED("AIxs", "AIxs", 1);
static ItemData_t ic_speed = IC_CHARGED("AIsp", "AIsp", 1);
static ItemData_t ic_haste = IC_CHARGED("AIsa", "AIsp", 1);
static ItemData_t ic_shield = IC_CHARGED("AIls", "AIls", 2);

static UnitWeapons_t const ic_weapons = { .attacksEnabled = 1 };

/* The swapped-in tables of one test and what they replaced. */
typedef struct { slkTestData_t *abil, *units, *old_abil, *old_units; } icFix_t;

static icFix_t ic_install(void) {
    icFix_t f = { parse_slk_string(ic_ability_slk), parse_slk_string(ic_units_slk) };
    mapInfo_t *info;
    reset_entities();
    setup_test_world();
    info = (mapInfo_t *)level.mapinfo; /* players in the game, so that they are each other's enemies */
    info->players[IC_HUMAN].playerType = info->players[IC_ENEMY].playerType = kPlayerTypeHuman;
    info->players[IC_BOT].playerType = kPlayerTypeComputer;
    game.clients[IC_BOT].jass.controller = 1; /* MAP_CONTROL_COMPUTER, which a map's load makes of the type */
    memset(level.alliances, 0, sizeof(level.alliances));
    f.old_abil = G_SetSLKRows("AbilityData", f.abil);
    f.old_units = G_SetSLKRows("UnitData", f.units);
    level.time = 5000;
    return f;
}

static void ic_restore(icFix_t f) {
    G_BotStop(IC_BOT);
    game.clients[IC_BOT].jass.controller = 0;
    reset_entities();
    G_SetSLKRows("UnitData", f.old_units);
    G_SetSLKRows("AbilityData", f.old_abil);
    free_slk_rows(f.units);
    free_slk_rows(f.abil);
}

/* A live ground unit on the ordinary thinker with a melee attack, which acquires an enemy within 600. */
static edict_t *ic_unit(uint32_t class_id, float x, uint32_t player) {
    edict_t *unit = alloc_test_unit(class_id, x, 0);
    unit->s.player = player;
    unit->svflags |= SVF_MONSTER;
    unit->targtype = TARG_GROUND;
    unit->health.value = unit->health.max_value = IC_LIFE;
    unit->stand = unit_stand; unit->die = unit_die; unit->think = monster_think; unit->movetype = MOVETYPE_STEP;
    unit->unitinfo.MoveSpeed = 270.0f; unit->unitinfo.TurnSpeed = 1.0f;
    unit->collision = 16.0f;
    unit->runtime.acquisition_range = 600.0f;
    unit->data.UnitWeapons = &ic_weapons;
    unit->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = WPN_NORMAL, .damageBase = 10, .numberOfDice = 1, .sidesPerDie = 1, .cooldown = 1.5f, .damagePoint = 0.3f, .range = 100.0f, .targetsAllowed = WC3_TARGET_FLAG_GROUND);
    gi.LinkEntity(unit);
    unit->stand(unit);
    return unit;
}

/* A Paladin of `player` at `x` with an inventory, at `life` of its hit points. */
static edict_t *ic_hero(float x, uint32_t player, float life) {
    static UnitAbilities_t const abilities = { .abilList = "AInv", .heroAbilList = "" };
    static UnitBalance_t const balance = { .strength = 20 };
    edict_t *hero = ic_unit(IC_HERO, x, player);
    hero->data.UnitAbilities = &abilities;
    hero->data.UnitBalance = &balance;
    hero->mana.value = hero->mana.max_value = 300;
    hero->health.value = IC_LIFE * life;
    return hero;
}

static edict_t *ic_hall(float x, uint32_t player) {
    static UnitBalance_t const balance = { .type = "TownHall" };
    edict_t *hall = ic_unit(IC_HALL, x, player);
    hall->data.UnitBalance = &balance;
    hall->data.UnitWeapons = NULL;
    hall->unit_state->attack1.type = ATK_NONE;
    hall->s.flags |= EF_BUILDING; hall->aiflags |= AI_IMMOBILE; hall->movetype = MOVETYPE_NONE;
    return hall;
}

static edict_t *ic_give(edict_t *hero, ItemData_t *data) {
    edict_t *item = alloc_test_unit(MAKEFOURCC('I','0','0','0'), hero->s.origin2.x, 0);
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

/* `frames` game frames through the thinkers and the bots' own frame entry. */
static void ic_frames(uint32_t frames) {
    game.clients[IC_BOT].ps.number = IC_BOT;
    FOR_LOOP(i, frames) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
        CM_ProcessPathJobs(65536);
        G_BotRunFrame();
    }
}

/* The same with an idle script for the computer player and the policies stock common.ai turns on. */
static bool ic_run(uint32_t frames) {
    if (!level.bots[IC_BOT].vm) {
        game.clients[IC_BOT].ps.number = IC_BOT;
        if (!G_BotStart(&game.clients[IC_BOT].ps, "test_idle.ai", BOT_MELEE)) return false;
        level.bots[IC_BOT].flags |= BOT_HEROES_FLEE | BOT_HEROES_TAKE_ITEM;
    }
    ic_frames(frames);
    return level.bots[IC_BOT].vm && !jass_rterror_pending(level.bots[IC_BOT].vm);
}

/* Charges `item` has left in `hero`'s pack, 0 once it is used up or gone; a staff without charges counts 1. */
static uint32_t ic_left(edict_t *hero, edict_t *item) {
    FOR_LOOP(slot, MAX_INVENTORY)
        if (G_InventoryItem(hero, slot) == item) return item->data.ItemData->uses ? G_ItemCharges(item) : 1;
    return 0;
}

/* Does `unit` carry a status whose retail buff is `buff`? */
static bool ic_buffed(edict_t const *unit, uint32_t buff) {
    FOR_LOOP(i, MAX_UNIT_STATUSES)
        if (unit->unit_state->statuses[i].level && G_UnitStatusBuffCode(unit->unit_state->statuses + i) == buff)
            return true;
    return false;
}

/* Runs until `item` has fewer than `charges` left, IC_WAIT frames at most, and says whether it got there. */
static bool ic_spent(edict_t *hero, edict_t *item, uint32_t charges) {
    FOR_LOOP(i, IC_WAIT) {
        if (ic_left(hero, item) < charges) return true;
        T_ASSERT(ic_run(1));
    }
    return ic_left(hero, item) < charges;
}

#include "bot_item_notice.inc"

/* Alone a Hero keeps the Scrolls of the Beast and of Protection, which are for a group and for a friend (guard-alone and
 * beast-two in ai-item-rules.j). Ours read both for itself. */
TEST(wc3_bot_items_combat, a_lone_hero_keeps_its_buff_scrolls) {
    icFix_t f = ic_install();
    edict_t *hero = ic_hero(0, IC_BOT, 1.0f), *beast = ic_give(hero, &ic_beast), *guard = ic_give(hero, &ic_guard);

    T_NOT_NULL(ic_unit(IC_FOE, 90, IC_ENEMY));
    T_ASSERT(ic_run(IC_WAIT));
    T_ASSERT(hero->health.value < IC_LIFE);
    T_EQ(ic_left(hero, beast), 1);
    T_EQ(ic_left(hero, guard), 1);
    ic_restore(f);
}

#include "bot_speed_hit.inc"

/* The Scroll of Speed against a faster foe. The Wand of Lightning Shield never goes on its carrier (shield-round-hero):
 * ours shielded the Hero with it. */
TEST(wc3_bot_items_combat, fighting_hero_hastens_and_keeps_its_shield) {
    icFix_t f = ic_install();
    edict_t *hero = ic_hero(0, IC_BOT, 1.0f), *haste = ic_give(hero, &ic_haste), *wand = ic_give(hero, &ic_shield);

    edict_t *foe = ic_unit(IC_FOE, 90, IC_ENEMY);
    T_NOT_NULL(foe);
    foe->unitinfo.MoveSpeed = 350;
    T_ASSERT(ic_spent(hero, haste, 1));
    FOR_LOOP(i, 2) T_NOT_NULL(ic_unit(IC_FOE, 60.0f - 120.0f * (float)i, IC_ENEMY));
    T_ASSERT(ic_run(IC_WAIT));
    T_EQ(ic_left(hero, wand), 2);
    T_ASSERT(!ic_buffed(hero, MAKEFOURCC('B','l','s','h')));
    ic_restore(f);
}

/* Out of a fight the scrolls stay in the pack, hurt or not. */
TEST(wc3_bot_items_combat, quiet_hero_keeps_its_buff_scrolls) {
    icFix_t f = ic_install();
    edict_t *hero = ic_hero(0, IC_BOT, 0.5f), *beast = ic_give(hero, &ic_beast), *guard = ic_give(hero, &ic_guard);

    T_ASSERT(ic_run(IC_WAIT));
    T_EQ(ic_left(hero, beast), 1);
    T_EQ(ic_left(hero, guard), 1);
    ic_restore(f);
}

/* The Wand of the Wind goes on the enemy the Hero fights: retail spent a charge 0.2 s into the fight. */
TEST(wc3_bot_items_combat, fighting_hero_blows_its_foe_away) {
    icFix_t f = ic_install();
    edict_t *hero = ic_hero(0, IC_BOT, 1.0f), *wand = ic_give(hero, &ic_wind), *foe = ic_unit(IC_FOE, 90, IC_ENEMY);

    T_ASSERT(ic_spent(hero, wand, 3));
    T_ASSERT(ic_buffed(foe, MAKEFOURCC('B','c','y','c')) || ic_buffed(foe, MAKEFOURCC('B','c','y','2')));
    ic_restore(f);
}

/* Start at a fifth of life. The first blow must land before the next one prompts a drink (#1651). */
TEST(wc3_bot_items_combat, hurt_hero_under_attack_drinks_invulnerability) {
    icFix_t f = ic_install();
    edict_t *hero = ic_hero(0, IC_BOT, 0.2f), *potion = ic_give(hero, &ic_invul);

    edict_t *foe = ic_unit(IC_FOE, 90, IC_ENEMY);
    T_NOT_NULL(foe);
    foe->unit_state->attack1.damageBase = 110;
    T_ASSERT(ic_spent(hero, potion, 1));
    T_ASSERT(hero->health.value > 0 && hero->health.value <= 100);
    T_ASSERT(ic_buffed(hero, MAKEFOURCC('B','v','u','l')));
    ic_restore(f);
}

/* Hurt as much with no enemy near, or only lightly hurt in a fight, it keeps its escape potions: retail's Paladin
 * walked 25 s at 14% to 20% of its life with them. */
TEST(wc3_bot_items_combat, hero_out_of_danger_keeps_its_escape_potions) {
    icFix_t f = ic_install();
    edict_t *alone = ic_hero(0, IC_BOT, 0.2f), *fighting = ic_hero(3000, IC_BOT, 0.6f);
    edict_t *invul = ic_give(alone, &ic_invul), *invis = ic_give(alone, &ic_invis);
    edict_t *spare = ic_give(fighting, &ic_invul), *hidden = ic_give(fighting, &ic_invis);

    T_NOT_NULL(ic_unit(IC_FOE, 3090, IC_ENEMY));
    T_ASSERT(ic_run(IC_WAIT));
    T_EQ(ic_left(alone, invul), 1);
    T_EQ(ic_left(alone, invis), 1);
    T_EQ(ic_left(fighting, spare), 1);
    T_EQ(ic_left(fighting, hidden), 1);
    ic_restore(f);
}

#include "bot_invisibility_hit.inc"
#include "bot_invulnerability_hit.inc"
#include "bot_staff_quiet.inc"
#include "bot_staff_hit.inc"
#include "bot_staff_defend.inc"

/* The Potion of Invisibility is the Hero's only escape. */
TEST(wc3_bot_items_combat, hurt_hero_under_attack_drinks_invisibility) {
    icFix_t f = ic_install();
    edict_t *hero = ic_hero(0, IC_BOT, 0.2f), *potion = ic_give(hero, &ic_invis);

    T_NOT_NULL(ic_unit(IC_FOE, 90, IC_ENEMY));
    T_ASSERT(ic_spent(hero, potion, 1));
    T_ASSERT(ic_buffed(hero, MAKEFOURCC('B','i','n','v')));
    ic_restore(f);
}

/* An invisible Hero keeps its Potion of Invulnerability: retail's drank Invisibility at 20% of its life and
 * Invulnerability 44 s later at 15%, once it was found again. */
TEST(wc3_bot_items_combat, invisible_hero_keeps_its_invulnerability) {
    icFix_t f = ic_install();
    edict_t *hero = ic_hero(0, IC_BOT, 0.2f), *invis = ic_give(hero, &ic_invis), *invul = ic_give(hero, &ic_invul);

    T_NOT_NULL(ic_hall(-3000, IC_BOT)); /* the flee policy walks it home instead of on with its attack */
    T_NOT_NULL(ic_unit(IC_FOE, 90, IC_ENEMY));
    T_ASSERT(ic_spent(hero, invis, 1) != ic_spent(hero, invul, 1));
    T_ASSERT(ic_run(IC_WAIT));
    T_EQ(ic_left(hero, invis) + ic_left(hero, invul), 1);
    ic_restore(f);
}

/* With the Staff of Teleportation the hurt Hero teleports to its hall instead of walking 3000 through the enemy, and
 * the flee policy's walk order does not break the teleport's delay. */
TEST(wc3_bot_items_combat, hurt_hero_under_attack_teleports_home) {
    icFix_t f = ic_install();
    edict_t *hall = ic_hall(-3000, IC_BOT), *hero = ic_hero(0, IC_BOT, 0.2f), *staff = ic_give(hero, &ic_staff);
    uint32_t frames = 0;

    T_NOT_NULL(staff);
    edict_t *foe = ic_unit(IC_FOE, 90, IC_ENEMY);
    T_NOT_NULL(foe);
    /* Keep the fleeing Hero in range through the first windup so the three-second channel fits in IC_WAIT. */
    foe->unit_state->attack1.range = 500;
    T_ASSERT(ic_run(0));
    G_BotCreateCaptains(&game.clients[IC_BOT].ps);
    while (frames++ < IC_WAIT && Vector2_distance(&hero->s.origin2, &hall->s.origin2) > 400.0f)
        T_ASSERT(ic_run(1));
    T_ASSERT(hero->health.value < IC_LIFE * 0.2f);
    T_ASSERT(Vector2_distance(&hero->s.origin2, &hall->s.origin2) <= 400.0f);
    T_EQ(ic_left(hero, staff), 1);
    ic_restore(f);
}

/* The Anti-magic Potion and the Potion of Speed stay in the pack through a fight, as retail's did. */
TEST(wc3_bot_items_combat, fighting_hero_keeps_anti_magic_and_speed_potions) {
    icFix_t f = ic_install();
    edict_t *hero = ic_hero(0, IC_BOT, 0.2f), *magic = ic_give(hero, &ic_magic), *speed = ic_give(hero, &ic_speed);

    T_NOT_NULL(ic_unit(IC_FOE, 90, IC_ENEMY));
    T_ASSERT(ic_run(IC_WAIT));
    T_EQ(ic_left(hero, magic), 1);
    T_EQ(ic_left(hero, speed), 1);
    ic_restore(f);
}

/* A person's Hero in the same fight, hurt as much, uses none of them, whatever script runs for another player. */
TEST(wc3_bot_items_combat, human_players_hero_uses_none) {
    icFix_t f = ic_install();
    edict_t *hall = ic_hall(-3000, IC_HUMAN), *hero = ic_hero(0, IC_HUMAN, 0.2f);
    edict_t *beast = ic_give(hero, &ic_beast), *wand = ic_give(hero, &ic_wind), *invul = ic_give(hero, &ic_invul);
    edict_t *staff = ic_give(hero, &ic_staff);

    T_NOT_NULL(hall);
    T_NOT_NULL(ic_unit(IC_FOE, 90, IC_ENEMY));
    T_ASSERT(ic_run(IC_WAIT));
    T_EQ(ic_left(hero, beast), 1);
    T_EQ(ic_left(hero, wand), 3);
    T_EQ(ic_left(hero, invul), 1);
    T_EQ(ic_left(hero, staff), 1);
    T_ASSERT(Vector2_distance(&hero->s.origin2, &hall->s.origin2) > 2000.0f);
    ic_restore(f);
}

#endif
