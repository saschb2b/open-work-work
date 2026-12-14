#ifdef BZ_TESTS

/* A computer player's Paladin pays a Holy Light with a mana item (#580). 1.29.2, measured on Plunder Isle with a Human
 * computer's Paladin at full life and 5 mana beside its Knight held at 700 of 1000 with an enemy Footman hitting it
 * (tools/parity/probes/ai-hero-restoration.j, runs 3 and 4): with a Scroll of Restoration, a Potion of Mana, Potion of
 * Greater Mana, Scroll of Mana, Mana Stone or Potion of Restoration in its pack it used the item with its order
 * already Holy Light and lit the Knight 0.54-0.6 s later. It kept a Clarity Potion and lit nobody; with 70 mana, more
 * than the light's 65, it lit the Knight and kept its Scroll; with nobody near hit (the Knight's Footman gone, the
 * Paladin alone with its own) it used nothing. The engine never cast a spell it could not pay for and kept every item.
 * The tests run the computer's AI script and the ordinary thinkers. */

#include "test.h"
#include "../skills/s_skills.h"

#define CMI(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define CMI_LIGHT CMI('A', 'H', 'h', 'b')
#define CMI_BOT 2 // player slot; the computer player whose AI script runs
#define CMI_FOE 1 // player slot; the human enemy
#define CMI_LIFE 1000.0f // hit points; the Paladin's and the Knight's maximum
#define CMI_HURT 700.0f // hit points; the probe's Knight
#define CMI_POOL 155.0f // mana; the probe's Paladin
#define CMI_DRY 5.0f // mana; the probe's Paladin, less than the light's cost
#define CMI_COST 67.0f // mana; the fixture's Holy Light, not the stock 65
#define CMI_REGEN 3.0f // mana; more than the Paladin's own regeneration over CMI_WAIT
#define CMI_WAIT 40 // frames; 4 s, the probe's item came 0.65 s into the scene

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);
void CM_ProcessPathJobs(uint32_t work_budget);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

/* Holy Light and the mana items as 1.29.2's AbilityData.slk has them, except the amounts: a potion's alias (AIm1) is
 * not its class (AIma), Restoration gives DataB mana, the inventory lets its carrier use items (DataC), Clarity (AIpr) is AIrg with Dispel On Attack. */
static char const cmi_abilities[] =
    "ID;PWXL;N;E\nB;X14;Y8;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"Cost1\"\nC;X5;K\"Cool1\"\nC;X6;K\"Rng1\"\n"
    "C;X7;K\"Area1\"\nC;X8;K\"DataA1\"\nC;X9;K\"DataB1\"\nC;X10;K\"levels\"\nC;X11;K\"DataE1\"\nC;X12;K\"Dur1\"\nC;X13;K\"DataC1\"\n"
    "C;X14;K\"DataD1\"\n"
    "C;X1;Y2;K\"AHhb\"\nC;X2;K\"AHhb\"\nC;X3;K\"air,ground,organic,notself,invu,vuln,nonancient\"\n"
    "C;X4;K67\nC;X5;K5\nC;X6;K800\nC;X7;K0\nC;X8;K210\nC;X9;K0\nC;X10;K3\n"
    "C;X1;Y3;K\"AInv\"\nC;X2;K\"AInv\"\nC;X3;K\"_\"\nC;X8;K6\nC;X9;K0\nC;X10;K1\nC;X13;K1\nC;X14;K1\n"
    "C;X1;Y4;K\"AIra\"\nC;X2;K\"AIra\"\nC;X3;K\"ground,air,friend,self,organic,vuln,invu\"\nC;X5;K40\nC;X7;K600\n"
    "C;X8;K290\nC;X9;K140\nC;X10;K1\n"
    "C;X1;Y5;K\"AIm1\"\nC;X2;K\"AIma\"\nC;X3;K\"_\"\nC;X8;K130\nC;X10;K1\n"
    "C;X1;Y6;K\"AImr\"\nC;X2;K\"AImr\"\nC;X3;K\"ground,air,friend,self,organic,vuln,invu\"\nC;X7;K600\nC;X8;K95\n"
    "C;X10;K1\n"
    "C;X1;Y7;K\"AIre\"\nC;X2;K\"AIre\"\nC;X3;K\"_\"\nC;X5;K40\nC;X8;K470\nC;X9;K190\nC;X10;K1\n"
    "C;X1;Y8;K\"AIpr\"\nC;X2;K\"AIrg\"\nC;X3;K\"_\"\nC;X8;K0\nC;X9;K190\nC;X10;K1\nC;X11;K1\nC;X12;K45\n"
    "E\n";

static ItemData_t cmi_resto = { .abilList = "AIra", .cooldownID = "AIra", .uses = 1, .usable = true, .perishable = true };
static ItemData_t cmi_potion = { .abilList = "AIm1", .cooldownID = "AIma", .uses = 1, .usable = true, .perishable = true };
static ItemData_t cmi_scroll = { .abilList = "AImr", .cooldownID = "AImr", .uses = 1, .usable = true, .perishable = true };
static ItemData_t cmi_restore = { .abilList = "AIre", .cooldownID = "AIre", .uses = 1, .usable = true, .perishable = true };
static ItemData_t cmi_clarity = { .abilList = "AIpr", .cooldownID = "AIpr", .uses = 1, .usable = true, .perishable = true };

static UnitAbilities_t const cmi_pack = { .abilList = "AInv", .heroAbilList = "" };
static UnitWeapons_t const cmi_weapons = { .attacksEnabled = 1 };
static UnitBalance_t const cmi_stats = { .strength = 20, .agility = 10, .intelligence = 15 };

typedef struct { slkTestData_t *rows, *old; } cmiWorld_t;

/* Player CMI_BOT is a computer whose AI script runs, CMI_FOE a human enemy. */
static cmiWorld_t cmi_begin(void) {
    cmiWorld_t w = { parse_slk_string(cmi_abilities), NULL };
    reset_entities();
    setup_test_world();
    level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[CMI_BOT].playerType = kPlayerTypeComputer;
    ((mapInfo_t *)level.mapinfo)->players[CMI_FOE].playerType = kPlayerTypeHuman;
    memset(level.alliances, 0, sizeof(level.alliances));
    w.old = G_SetSLKRows("AbilityData", w.rows);
    game.clients[CMI_BOT].ps.number = CMI_BOT;
    T_ASSERT(G_BotStart(&game.clients[CMI_BOT].ps, "test_idle.ai", BOT_MELEE));
    return w;
}

static void cmi_end(cmiWorld_t w) {
    G_BotStop(CMI_BOT);
    reset_entities();
    G_SetSLKRows("AbilityData", w.old);
    free_slk_rows(w.rows);
}

/* A live ground unit of `player` on the ordinary thinker, with a melee attack when `armed`. */
static edict_t *cmi_unit(uint32_t class_id, float x, float y, uint32_t player, bool armed) {
    edict_t *unit = alloc_test_unit(class_id, x, y);
    unit->s.player = player;
    unit->svflags |= SVF_MONSTER;
    unit->stand = unit_stand; unit->die = unit_die; unit->think = monster_think;
    unit->movetype = MOVETYPE_STEP;
    unit->unitinfo.MoveSpeed = 270.0f;
    unit->collision = 16.0f;
    unit->targtype = TARG_GROUND;
    unit->health.value = unit->health.max_value = player == CMI_FOE ? 20000.0f : CMI_LIFE;
    unit->runtime.acquisition_range = 600.0f;
    if (armed) unit->data.UnitWeapons = &cmi_weapons;
    unit->unit_state->attack1 = MAKE(unitAttack_t, .type = armed ? ATK_NORMAL : ATK_NONE, .weapon = armed ? WPN_NORMAL : WPN_NONE, .damageBase = 10, .numberOfDice = 1, .sidesPerDie = 1, .cooldown = 1.5f, .damagePoint = 0.3f, .range = 100.0f, .targetsAllowed = WC3_TARGET_FLAG_GROUND);
    gi.LinkEntity(unit); /* acquisition finds units through the area grid */
    unit->stand(unit);
    return unit;
}

/* Puts an item of `data` into the unit's first free slot. */
static edict_t *cmi_give(edict_t *unit, ItemData_t *data) {
    edict_t *item = alloc_test_unit(CMI('I', '0', '0', '0'), 0, 0);
    item->targtype = TARG_ITEM;
    item->movetype = MOVETYPE_NONE;
    item->data.ItemData = data;
    G_AddItem(item);
    G_GetItem(item)->inventory_slot = -1;
    G_GetItem(item)->in_world = true;
    G_GetItem(item)->charges = (uint32_t)data->uses;
    gi.LinkEntity(item);
    return G_AddItemToSlot(unit, item, (uint32_t)G_FindFreeInventorySlot(unit)) ? item : NULL;
}

/* The probe's scene: the Paladin at the origin with Holy Light, `mana` and an item of `data`, its Knight 150 south at
 * CMI_HURT; an enemy Footman attacks the Knight when `hit`, else the Paladin. Returns the Paladin, the item in `item`. */
static edict_t *cmi_scene(ItemData_t *data, float mana, bool hit, edict_t **item) {
    edict_t *paladin = cmi_unit(CMI('H', 'p', 'a', 'l'), 0, 0, CMI_BOT, true);
    edict_t *knight = cmi_unit(CMI('h', 'k', 'n', 'i'), 0, -150, CMI_BOT, false);
    edict_t *foe = cmi_unit(CMI('h', 'f', 'o', 'o'), 0, hit ? -250 : 100, CMI_FOE, true);
    paladin->data.UnitAbilities = &cmi_pack;
    paladin->data.UnitBalance = &cmi_stats;
    unit_learnability(paladin, CMI_LIGHT);
    paladin->mana.max_value = CMI_POOL;
    paladin->mana.value = mana;
    knight->health.value = CMI_HURT;
    *item = cmi_give(paladin, data);
    T_ASSERT(*item != NULL);
    T_ASSERT(unit_issuetargetorder(foe, "attack", hit ? knight : paladin));
    return paladin;
}

/* Runs CMI_WAIT frames or until Holy Light's cooldown starts: whether the Paladin cast it. */
static bool cmi_lit(edict_t *paladin) {
    FOR_LOOP(i, CMI_WAIT) {
        if (!S_SpellCooldownReady(paladin, CMI_LIGHT)) break;
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
        G_BotRunFrame();
        CM_ProcessPathJobs(65536);
    }
    return !S_SpellCooldownReady(paladin, CMI_LIGHT);
}

/* The item of `data` pays the light: used, then the light cast, the Paladin left with its 5 + `gain` (up to its pool) less the cost. */
static void cmi_pays(ItemData_t *data, float gain) {
    cmiWorld_t w = cmi_begin();
    edict_t *item, *paladin = cmi_scene(data, CMI_DRY, true, &item);
    T_ASSERT(cmi_lit(paladin));
    T_EQ(G_InventoryItem(paladin, 0) == item ? G_ItemCharges(item) : 0, 0);
    T_FEQ(paladin->mana.value, MIN(CMI_DRY + gain, CMI_POOL) - CMI_COST, CMI_REGEN);
    cmi_end(w);
}

TEST(wc3_ai_cast_mana_item, scroll_of_restoration_pays_the_light) { cmi_pays(&cmi_resto, 140.0f); }
TEST(wc3_ai_cast_mana_item, potion_of_mana_pays_the_light) { cmi_pays(&cmi_potion, 130.0f); }
TEST(wc3_ai_cast_mana_item, scroll_of_mana_pays_the_light) { cmi_pays(&cmi_scroll, 95.0f); }
TEST(wc3_ai_cast_mana_item, potion_of_restoration_pays_the_light) { cmi_pays(&cmi_restore, 190.0f); }

/* A Clarity Potion gives its mana over time: it stays in the pack and nobody is lit. */
TEST(wc3_ai_cast_mana_item, clarity_is_kept) {
    cmiWorld_t w = cmi_begin();
    edict_t *item, *paladin = cmi_scene(&cmi_clarity, CMI_DRY, true, &item);
    T_ASSERT(!cmi_lit(paladin));
    T_EQ(G_ItemCharges(item), 1);
    cmi_end(w);
}

/* With the light's mana the Paladin lights the Knight and keeps its Scroll of Restoration. */
TEST(wc3_ai_cast_mana_item, enough_mana_keeps_the_scroll) {
    cmiWorld_t w = cmi_begin();
    edict_t *item, *paladin = cmi_scene(&cmi_resto, CMI_COST + 3.0f, true, &item);
    T_ASSERT(cmi_lit(paladin));
    T_EQ(G_ItemCharges(item), 1);
    cmi_end(w);
}

/* Nobody near is hit but the Paladin at full life: the Scroll stays and nobody is lit. */
TEST(wc3_ai_cast_mana_item, nothing_used_with_no_friend_hit) {
    cmiWorld_t w = cmi_begin();
    edict_t *item, *paladin = cmi_scene(&cmi_resto, CMI_DRY, false, &item);
    T_ASSERT(!cmi_lit(paladin));
    T_EQ(G_ItemCharges(item), 1);
    cmi_end(w);
}

#endif
