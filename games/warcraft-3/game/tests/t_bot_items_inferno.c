#ifdef BZ_TESTS

/* Issue #580: a computer Hero kept its Inferno Stone. 1.29.2, measured on a Plunder Isle splice (player 2 a Human
 * computer with the melee AI; a Paladin given the item beside its start; docs/games/warcraft-3/player-ai.md): 0.1 s
 * after three enemy Footmen came at him, at full life, he used the Inferno Stone on the fight and the Infernal fell.
 * A person's Hero decides for itself. Each test puts the Hero into the fight through the ordinary thinkers and the
 * bots' own frame entry. */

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
    II_HERO = MAKEFOURCC('H','p','a','l'),
    II_FOE = MAKEFOURCC('h','f','o','o'),
    II_BOT = 2, // player slot of the computer player whose script runs
    II_HUMAN = 0, // player slot without a script: a person's
    II_ENEMY = 1, // player slot hostile to both
    II_LIFE = 1000, // hit points; every unit's maximum
    II_WAIT = 30, // frames; three seconds, three scans of the item policy
};

/* The Inferno Stone's AIin as 1.29.2's AbilityData.slk has it (class AUin, target list, range, Area, the Infernal),
 * except the impact damage (45, not the stock 50). */
static const char ii_ability_slk[] =
    "ID;PWXL;N;E\nB;X12;Y3;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"Cool1\"\nC;X5;K\"Rng1\"\nC;X6;K\"Area1\"\n"
    "C;X7;K\"DataA1\"\nC;X8;K\"DataB1\"\nC;X9;K\"DataC1\"\nC;X10;K\"Dur1\"\nC;X11;K\"HeroDur1\"\nC;X12;K\"UnitID1\"\n"
    "C;X1;Y2;K\"AInv\"\nC;X2;K\"AInv\"\nC;X3;K\"_\"\nC;X7;K6\nC;X8;K0\nC;X9;K1\n"
    "C;X1;Y3;K\"AIin\"\nC;X2;K\"AUin\"\nC;X3;K\"ground,structure,debris,enemy,neutral\"\nC;X4;K0\nC;X5;K900\n"
    "C;X6;K250\nC;X7;K45\nC;X8;K180\nC;X9;K1\nC;X10;K4\nC;X11;K2\nC;X12;K\"ninf\"\n"
    "E\n";

static ItemData_t ii_stone = { .abilList = "AIin", .cooldownID = "AIin", .uses = 1, .usable = true, .perishable = true };
static UnitWeapons_t const ii_weapons = { .attacksEnabled = 1 };

typedef struct { slkTestData_t *abil, *old_abil; } iiFix_t;

static iiFix_t ii_install(void) {
    iiFix_t f = { parse_slk_string(ii_ability_slk) };
    mapInfo_t *info;
    reset_entities();
    setup_test_world();
    info = (mapInfo_t *)level.mapinfo; /* players in the game, so that they are each other's enemies */
    info->players[II_HUMAN].playerType = info->players[II_ENEMY].playerType = kPlayerTypeHuman;
    info->players[II_BOT].playerType = kPlayerTypeComputer;
    memset(level.alliances, 0, sizeof(level.alliances));
    f.old_abil = G_SetSLKRows("AbilityData", f.abil);
    level.time = 5000;
    return f;
}

static void ii_restore(iiFix_t f) {
    G_BotStop(II_BOT);
    reset_entities();
    G_SetSLKRows("AbilityData", f.old_abil);
    free_slk_rows(f.abil);
}

/* A live ground unit on the ordinary thinker with a melee attack, which acquires an enemy within 600. */
static edict_t *ii_unit(uint32_t class_id, float x, float y, uint32_t player) {
    edict_t *unit = alloc_test_unit(class_id, x, y);
    unit->s.player = player;
    unit->svflags |= SVF_MONSTER;
    unit->targtype = TARG_GROUND;
    unit->health.value = unit->health.max_value = II_LIFE;
    unit->stand = unit_stand; unit->die = unit_die; unit->think = monster_think; unit->movetype = MOVETYPE_STEP;
    unit->unitinfo.MoveSpeed = 270.0f; unit->unitinfo.TurnSpeed = 1.0f;
    unit->collision = 16.0f;
    unit->runtime.acquisition_range = 600.0f;
    unit->data.UnitWeapons = &ii_weapons;
    unit->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = WPN_NORMAL, .damageBase = 10, .numberOfDice = 1, .sidesPerDie = 1, .cooldown = 1.5f, .damagePoint = 0.3f, .range = 100.0f, .targetsAllowed = WC3_TARGET_FLAG_GROUND);
    gi.LinkEntity(unit);
    unit->stand(unit);
    return unit;
}

/* A whole Paladin of `player` at the origin with an Inferno Stone, and three enemy Footmen at him. */
static edict_t *ii_scene(uint32_t player, edict_t **stone) {
    static UnitAbilities_t const abilities = { .abilList = "AInv", .heroAbilList = "" };
    static UnitBalance_t const balance = { .strength = 20 };
    edict_t *hero = ii_unit(II_HERO, 0, 0, player), *item = alloc_test_unit(MAKEFOURCC('I','0','0','0'), 0, 0);
    hero->data.UnitAbilities = &abilities;
    hero->data.UnitBalance = &balance;
    item->targtype = TARG_ITEM, item->movetype = MOVETYPE_NONE, item->data.ItemData = &ii_stone;
    G_AddItem(item);
    G_GetItem(item)->inventory_slot = -1, G_GetItem(item)->in_world = true, G_GetItem(item)->charges = 1;
    gi.LinkEntity(item);
    *stone = G_AddItemToSlot(hero, item, (uint32_t)G_FindFreeInventorySlot(hero)) ? item : NULL;
    FOR_LOOP(i, 3) ii_unit(II_FOE, 90, -60.0f + 60.0f * i, II_ENEMY);
    return hero;
}

/* An idle script for the computer player, then `frames` game frames through the thinkers and the bots' frame. */
static bool ii_run(uint32_t frames) {
    if (!level.bots[II_BOT].vm) {
        game.clients[II_BOT].ps.number = II_BOT;
        if (!G_BotStart(&game.clients[II_BOT].ps, "test_idle.ai", BOT_MELEE)) return false;
    }
    FOR_LOOP(i, frames) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
        CM_ProcessPathJobs(65536);
        G_BotRunFrame();
    }
    return level.bots[II_BOT].vm && !jass_rterror_pending(level.bots[II_BOT].vm);
}

/* How many units of the enemy have lost `at_least` hit points. */
static uint32_t ii_hurt(float at_least) {
    uint32_t n = 0;
    FILTER_EDICTS(unit, unit->inuse && unit->s.player == II_ENEMY && unit->health.value <= II_LIFE - at_least) n++;
    return n;
}

/* Does `hero` still carry `item`? */
static bool ii_carries(edict_t *hero, edict_t *item) {
    FOR_LOOP(slot, MAX_INVENTORY) if (G_InventoryItem(hero, slot) == item) return true;
    return false;
}

/* The computer's whole Paladin uses the stone as the Footmen come at him; its blast, a second later, hits them all
 * (he swings at one). */
TEST(wc3_bot_items_inferno, fighting_hero_drops_an_infernal) {
    iiFix_t f = ii_install();
    edict_t *stone, *hero = ii_scene(II_BOT, &stone);
    T_NOT_NULL(stone);
    FOR_LOOP(i, II_WAIT) {
        if (!ii_carries(hero, stone)) break;
        T_ASSERT(ii_run(1));
    }
    T_ASSERT(!ii_carries(hero, stone));
    T_ASSERT(hero->health.value > II_LIFE * 0.9f);
    T_ASSERT(ii_run(II_WAIT));
    T_EQ(ii_hurt(40.0f), 3); /* the fixture's impact of 45 (not the stock 50), less a Footman's armor */
    ii_restore(f);
}

/* A person's Paladin keeps it. */
TEST(wc3_bot_items_inferno, human_players_hero_keeps_it) {
    iiFix_t f = ii_install();
    edict_t *stone, *hero = ii_scene(II_HUMAN, &stone);
    T_ASSERT(ii_run(II_WAIT));
    T_ASSERT(ii_carries(hero, stone));
    ii_restore(f);
}

#endif
