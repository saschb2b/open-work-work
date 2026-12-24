#ifdef BZ_TESTS

/* 1.29.2's AI scripts make a computer player's heroes take and buy items (common.ai: SetHeroesTakeItems(true),
 * SetHeroesBuyItems(not isNewbie), "gold_buffer = 0 // usually for potion money") and contain no call that uses one:
 * drinking the potion is the engine's part. The engine only picked up and bought, so a computer hero died with its
 * potions and with six items left every tome on the ground. Retail kept Town Portal through six flights
 * but used it to defend a town (#1653). */

#include "../g_local.h"
#include "../skills/s_skills.h"
#include "jass/jass.h"
#include "shared/test.h"
#include "t_step_rows.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
slkTestData_t *parse_slk_string(char const *slk_text);
void free_slk_rows(slkTestData_t *rows);
void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);

enum {
    BI_HERO = MAKEFOURCC('H','p','a','l'),
    BI_HALL = MAKEFOURCC('h','t','o','w'),
    BI_FOE = MAKEFOURCC('o','g','r','u'),
    BI_BOT = 2, // player slot of the computer player whose script runs
    BI_HUMAN = 0, // player slot without a script: a person's
    BI_ENEMY = 1, // player slot hostile to both
    BI_HEAL = 180, // hit points; the fixture potion's DataA, not the stock 250
    BI_MANA = 90, // mana; the fixture potion's DataA, not the stock 150
    BI_LIFE = 1000, // hit points; the fixture hero's maximum
    BI_POOL = 400, // mana; the fixture hero's maximum
};

/* 1.29.2's shape of the rows: a potion's alias (AIh1, AIm1) is not its class (AIhe, AIma), the potions name no
 * targets, and Town Portal is a 99999 range unit spell on structures. The restored amounts are not the stock ones. */
static const char bi_ability_slk[] =
    "ID;PWXL;N;EBB;Y6;X13\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\nC;Y1;X4;K\"targs1\"\nC;Y1;X5;K\"Cool1\"\n"
    "C;Y1;X6;K\"Rng1\"\nC;Y1;X7;K\"Area1\"\nC;Y1;X8;K\"DataA1\"\nC;Y1;X9;K\"DataB1\"\nC;Y1;X10;K\"DataC1\"\n"
    "C;Y1;X11;K\"DataD1\"\nC;Y1;X12;K\"DataE1\"\nC;Y1;X13;K\"Cast1\"\n"
    "C;Y2;X1;K\"AInv\"\nC;Y2;X2;K\"AInv\"\nC;Y2;X3;K1\nC;Y2;X4;K\"_\"\nC;Y2;X8;K6\nC;Y2;X9;K0\nC;Y2;X10;K1\n"
    "C;Y2;X11;K1\nC;Y2;X12;K1\n"
    "C;Y3;X1;K\"AIh1\"\nC;Y3;X2;K\"AIhe\"\nC;Y3;X3;K1\nC;Y3;X4;K\"_\"\nC;Y3;X5;K20\nC;Y3;X6;K100\nC;Y3;X8;K180\n"
    "C;Y4;X1;K\"AIm1\"\nC;Y4;X2;K\"AIma\"\nC;Y4;X3;K1\nC;Y4;X4;K\"_\"\nC;Y4;X5;K20\nC;Y4;X6;K100\nC;Y4;X8;K90\n"
    "C;Y5;X1;K\"AItp\"\nC;Y5;X2;K\"AItp\"\nC;Y5;X3;K1\nC;Y5;X4;K\"structure,vuln,invu\"\nC;Y5;X6;K99999\n"
    "C;Y5;X7;K1100\nC;Y5;X8;K90\nC;Y5;X9;K1\nC;Y5;X13;K5\n"
    "C;Y6;X1;K\"AIsm\"\nC;Y6;X2;K\"AIsm\"\nC;Y6;X3;K1\nC;Y6;X4;K\"_\"\nC;Y6;X8;K0\nC;Y6;X9;K0\nC;Y6;X10;K1\nE\n";
/* Town Portal accepts a completed UNIT_TYPE_TOWNHALL structure (UnitBalance/UnitData type "TownHall"). */
static const char bi_units_slk[] =
    "ID;PWXL;N;EBB;Y2;X2\n"
    "C;Y1;X1;K\"unitID\"\nC;Y1;X2;K\"type\"\n"
    "C;Y2;X1;K\"htow\"\nC;Y2;X2;K\"TownHall\"\nE\n";

static ItemData_t bi_heal = { .abilList = "AIh1", .cooldownID = "AIhe", .uses = 1, .usable = true, .perishable = true };
static ItemData_t bi_mana = { .abilList = "AIm1", .cooldownID = "AIma", .uses = 1, .usable = true, .perishable = true };
static ItemData_t bi_portal = { .abilList = "AItp", .cooldownID = "AItp", .uses = 1, .usable = true, .perishable = true };
static ItemData_t bi_tome = { .abilList = "AIsm", .uses = 1, .usable = true, .perishable = true, .powerup = true };
static ItemData_t bi_ring = { .abilList = "", .droppable = true }; /* a carried item with nothing to use */

/* The swapped-in tables of one test and what they replaced. */
typedef struct { slkTestData_t *abil, *units, *old_abil, *old_units; } biFix_t;

static biFix_t bi_install(void) {
    biFix_t f = { parse_slk_string(bi_ability_slk), parse_slk_string(bi_units_slk) };
    reset_entities();
    setup_test_world();
    memset(level.alliances, 0, sizeof(level.alliances));
    f.old_abil = G_SetSLKRows("AbilityData", f.abil);
    f.old_units = G_SetSLKRows("UnitData", f.units);
    level.time = 5000;
    return f;
}

static void bi_restore(biFix_t f) {
    G_BotStop(BI_BOT);
    reset_entities();
    G_SetSLKRows("UnitData", f.old_units);
    G_SetSLKRows("AbilityData", f.old_abil);
    free_slk_rows(f.units);
    free_slk_rows(f.abil);
}

static edict_t *bi_unit(uint32_t class_id, float x, uint32_t player) {
    edict_t *unit = alloc_test_unit(class_id, x, 0);
    unit->s.player = player;
    unit->svflags |= SVF_MONSTER;
    unit->targtype = TARG_GROUND;
    unit->health.value = unit->health.max_value = BI_LIFE;
    unit->stand = unit_stand; unit->think = monster_think; unit->movetype = MOVETYPE_STEP;
    unit->unitinfo.MoveSpeed = 270.0f; unit->unitinfo.TurnSpeed = 1.0f;
    unit->collision = 16.0f;
    unit->unit_state->attack1.type = ATK_NORMAL;
    gi.LinkEntity(unit);
    return unit;
}

static edict_t *bi_hero(float x, uint32_t player) {
    static UnitAbilities_t const abilities = { .abilList = "AInv", .heroAbilList = "" };
    static UnitBalance_t const balance = { .strength = 20 };
    edict_t *hero = bi_unit(BI_HERO, x, player);
    hero->data.UnitAbilities = &abilities;
    hero->data.UnitBalance = &balance;
    hero->facing = M_PI; /* west, where the halls stand: a portal's cast turns first */
    hero->mana.value = hero->mana.max_value = BI_POOL;
    unit_stand(hero);
    return hero;
}

static edict_t *bi_hall(float x, uint32_t player) {
    static UnitBalance_t const balance = { .type = "TownHall" };
    edict_t *hall = bi_unit(BI_HALL, x, player);
    hall->data.UnitBalance = &balance;
    hall->s.flags |= EF_BUILDING; hall->aiflags |= AI_IMMOBILE; hall->movetype = MOVETYPE_NONE;
    return hall;
}

static edict_t *bi_item(ItemData_t *data, float x) {
    edict_t *item = alloc_test_unit(MAKEFOURCC('I','0','0','0'), x, 0);
    item->targtype = TARG_ITEM;
    item->movetype = MOVETYPE_NONE;
    item->data.ItemData = data;
    G_AddItem(item);
    G_GetItem(item)->inventory_slot = -1;
    G_GetItem(item)->in_world = true;
    G_GetItem(item)->charges = (uint32_t)data->uses;
    gi.LinkEntity(item);
    return item;
}

static edict_t *bi_give(edict_t *hero, ItemData_t *data) {
    edict_t *item = bi_item(data, hero->s.origin2.x);
    return G_AddItemToSlot(hero, item, (uint32_t)G_FindFreeInventorySlot(hero)) ? item : NULL;
}

/* An idle script for the computer player, with the policies stock common.ai turns on, then `frames` game frames
 * through the bots' own frame entry. */
static bool bi_run(uint32_t frames) {
    if (!level.bots[BI_BOT].vm) {
        if (!G_BotStart(&game.clients[BI_BOT].ps, "test_idle.ai", BOT_MELEE)) return false;
        level.bots[BI_BOT].flags |= BOT_HEROES_FLEE | BOT_HEROES_TAKE_ITEM;
    }
    FOR_LOOP(i, frames) {
        level.time += FRAMETIME;
        G_RunEntities();
        G_BotRunFrame();
    }
    return level.bots[BI_BOT].vm && !jass_rterror_pending(level.bots[BI_BOT].vm);
}

static bool bi_carries(edict_t *hero, edict_t *item) {
    FOR_LOOP(slot, MAX_INVENTORY)
        if (G_InventoryItem(hero, slot) == item && G_ItemCharges(item)) return true;
    return false;
}

/* A hero at a fifth of its life drinks the potion it carries in the middle of a fight, as an enemy's weapon hit lands
 * (1.29.2's moment, t_bot_items_heal_hit.c; the take and buy policies wait for the fight to end); the amount is the
 * ability row's, given before the hit's damage of 1. */
TEST(wc3_bot_items, hurt_hero_drinks_its_healing_potion) {
    biFix_t f = bi_install();
    edict_t *hero = bi_hero(0, BI_BOT), *potion = bi_give(hero, &bi_heal), *foe = bi_unit(BI_FOE, 100, BI_ENEMY);

    T_NOT_NULL(potion);
    hero->health.value = BI_LIFE * 0.2f;
    hero->combatentity = foe;
    T_ASSERT(unit_affectingcombat(hero));
    T_ASSERT(bi_run(12));
    T_ASSERT(bi_carries(hero, potion));
    S_ResolveAttackHit(foe, hero, 1);
    T_ASSERT(!bi_carries(hero, potion));
    T_FEQ(hero->health.value, BI_LIFE * 0.2f + BI_HEAL - 1, 0.001f);
    bi_restore(f);
}

/* A potion is not spent on a hero that is whole or only scratched, and a healing potion not on an empty mana pool. */
TEST(wc3_bot_items, healthy_hero_keeps_its_potions) {
    biFix_t f = bi_install();
    edict_t *hero = bi_hero(0, BI_BOT), *scratched = bi_hero(200, BI_BOT), *dry = bi_hero(400, BI_BOT);
    edict_t *potion = bi_give(hero, &bi_heal), *mana = bi_give(hero, &bi_mana);
    edict_t *spare = bi_give(scratched, &bi_heal), *wrong = bi_give(dry, &bi_heal);

    scratched->health.value = BI_LIFE * 0.9f;
    dry->mana.value = 0;
    T_ASSERT(bi_run(12));
    T_ASSERT(bi_carries(hero, potion));
    T_ASSERT(bi_carries(hero, mana));
    T_ASSERT(bi_carries(scratched, spare));
    T_ASSERT(bi_carries(dry, wrong));
    T_FEQ(scratched->health.value, BI_LIFE * 0.9f, 0.001f);
    bi_restore(f);
}

/* A hero out of mana keeps its mana potion, as 1.29.2's lone Mountain Kings and Paladins did at 5% mana; the engine
 * drank it under a quarter of its mana until #580's measurement (t_bot_items_restore.c has the fight). */
TEST(wc3_bot_items, hero_low_on_mana_keeps_its_mana_potion) {
    biFix_t f = bi_install();
    edict_t *hero = bi_hero(0, BI_BOT), *potion = bi_give(hero, &bi_heal), *mana = bi_give(hero, &bi_mana);

    hero->mana.value = BI_POOL * 0.1f;
    T_ASSERT(bi_run(12));
    T_ASSERT(bi_carries(hero, potion));
    T_ASSERT(bi_carries(hero, mana));
    T_FEQ(hero->mana.value, BI_POOL * 0.1f, 0.001f);
    bi_restore(f);
}

/* Two potions of one cooldown group are not emptied in one go in a fight: the second waits for the group's cooldown,
 * through a hit three seconds after the first of the row's twenty. */
TEST(wc3_bot_items, second_potion_waits_for_the_cooldown_group) {
    biFix_t f = bi_install();
    edict_t *hero = bi_hero(0, BI_BOT), *first = bi_give(hero, &bi_heal), *second = bi_give(hero, &bi_heal);
    edict_t *foe = bi_unit(BI_FOE, 100, BI_ENEMY);

    hero->health.value = BI_LIFE * 0.1f;
    hero->combatentity = foe;
    T_ASSERT(unit_affectingcombat(hero));
    T_ASSERT(bi_run(1));
    S_ResolveAttackHit(foe, hero, 1);
    T_ASSERT(bi_run(30));
    S_ResolveAttackHit(foe, hero, 1);
    T_ASSERT(bi_carries(hero, first) != bi_carries(hero, second));
    T_FEQ(hero->health.value, BI_LIFE * 0.1f + BI_HEAL - 2, 0.001f);
    bi_restore(f);
}

#include "bot_nonhero_portal.inc"
#include "bot_portal_hit.inc"

/* A blow at a computer's Hero with a fifth of his life left, which sends him far away (ai-unit-flee.md), and what comes of
 * it `frames` later. */
static bool bi_struck(edict_t *hero, edict_t *foe, uint32_t frames) {
    step_rows(hero, true);
    step_rows(foe, false);
    hero->health.value = BI_LIFE * 0.2f;
    if (!bi_run(1)) return false;
    S_ResolveAttackHit(foe, hero, 1);
    return bi_run(frames);
}

/* The hero-flee policy walks a badly hurt hero away from the enemy, here toward its hall (#868). With a Town Portal
 * scroll in its pack it still walks and keeps the scroll: 1.29.2's Paladin did at a fifth of its life 1990 from its
 * hall with four Ogres at it. */
TEST(wc3_bot_items, fleeing_hero_keeps_its_town_portal_scroll) {
    biFix_t f = bi_install();
    edict_t *hall = bi_hall(-1600, BI_BOT), *hero = bi_hero(600, BI_BOT), *foe = bi_unit(BI_FOE, 700, BI_ENEMY);
    edict_t *scroll = bi_give(hero, &bi_portal);

    T_NOT_NULL(scroll);
    T_NOT_NULL(foe);
    T_ASSERT(bi_struck(hero, foe, 30));
    T_ASSERT(!G_GetChannel(hero) || !G_GetChannel(hero)->code);
    T_NOT_NULL(hero->currentmove);
    if (hero->currentmove) T_EQ(hero->currentmove->proc, CAbilityMove);
    T_NOT_NULL(hero->goalentity);
    if (hero->goalentity) T_ASSERT(hero->goalentity->s.origin2.x < hero->s.origin2.x - 300.0f); /* away, homeward */
    T_NOT_NULL(hall);
    T_ASSERT(bi_carries(hero, scroll));
    bi_restore(f);
}

/* Without a scroll the hero walks away the same way. */
TEST(wc3_bot_items, fleeing_hero_without_a_scroll_walks_away) {
    biFix_t f = bi_install();
    edict_t *hall = bi_hall(-800, BI_BOT), *hero = bi_hero(600, BI_BOT), *foe = bi_unit(BI_FOE, 700, BI_ENEMY);

    T_NOT_NULL(foe);
    T_ASSERT(bi_struck(hero, foe, 3));
    T_NOT_NULL(hero->currentmove);
    if (hero->currentmove) T_EQ(hero->currentmove->proc, CAbilityMove);
    T_NOT_NULL(hero->goalentity);
    if (hero->goalentity) T_ASSERT(hero->goalentity->s.origin2.x < hero->s.origin2.x - 300.0f); /* away, homeward */
    T_NOT_NULL(hall);
    bi_restore(f);
}

/* A hero that flees inside its own base keeps the scroll and walks the rest. */
TEST(wc3_bot_items, fleeing_hero_at_home_keeps_its_scroll) {
    biFix_t f = bi_install();
    edict_t *hall = bi_hall(0, BI_BOT), *hero = bi_hero(500, BI_BOT), *foe = bi_unit(BI_FOE, 600, BI_ENEMY);
    edict_t *scroll = bi_give(hero, &bi_portal);

    T_NOT_NULL(hall);
    T_NOT_NULL(foe);
    T_ASSERT(bi_struck(hero, foe, 3));
    T_ASSERT(bi_carries(hero, scroll));
    T_ASSERT(!G_GetChannel(hero) || !G_GetChannel(hero)->code);
    T_NOT_NULL(hero->currentmove);
    if (hero->currentmove) T_EQ(hero->currentmove->proc, CAbilityMove);
    bi_restore(f);
}

/* A tome is used up where it is picked up and needs no slot: six carried items do not keep the hero from it. An
 * ordinary item beside it does need one and stays. */
TEST(wc3_bot_items, hero_with_six_items_still_takes_a_tome) {
    biFix_t f = bi_install();
    edict_t *hero = bi_hero(0, BI_BOT), *tome, *ring;
    uint32_t frames = 0;

    FOR_LOOP(i, CLASSIC_INVENTORY) T_NOT_NULL(bi_give(hero, &bi_ring));
    T_ASSERT(G_FindFreeInventorySlot(hero) < 0);
    ring = bi_item(&bi_ring, 100);
    T_ASSERT(bi_run(12));
    T_ASSERT(!hero->currentmove || hero->currentmove->proc != CAbilityInventory);
    tome = bi_item(&bi_tome, 200);
    while (frames++ < 100 && G_GetItem(tome)->in_world)
        T_ASSERT(bi_run(1));
    /* Used up, not carried: a used-up tome keeps its charge as in 1.29.2 (#1759), so charges no longer say so. */
    T_ASSERT(!G_GetItem(tome)->in_world && G_GetItem(tome)->pending_use_removal);
    T_ASSERT(G_GetItem(ring)->in_world);
    T_ASSERT(G_FindFreeInventorySlot(hero) < 0);
    bi_restore(f);
}

/* A person's hero in the same three situations is left alone, whatever script runs for another player. */
TEST(wc3_bot_items, human_players_hero_is_left_alone) {
    biFix_t f = bi_install();
    edict_t *hall = bi_hall(-800, BI_HUMAN), *hero = bi_hero(600, BI_HUMAN), *foe = bi_unit(BI_FOE, 700, BI_ENEMY);
    edict_t *potion = bi_give(hero, &bi_heal), *mana = bi_give(hero, &bi_mana), *scroll = bi_give(hero, &bi_portal);
    edict_t *tome = bi_item(&bi_tome, 500);

    T_NOT_NULL(hall);
    T_NOT_NULL(foe);
    hero->health.value = BI_LIFE * 0.2f;
    hero->mana.value = 0;
    T_ASSERT(bi_run(30));
    T_ASSERT(bi_carries(hero, potion));
    T_ASSERT(bi_carries(hero, mana));
    T_ASSERT(bi_carries(hero, scroll));
    T_ASSERT(G_GetItem(tome)->in_world);
    T_FEQ(hero->health.value, BI_LIFE * 0.2f, 0.001f);
    T_FEQ(hero->s.origin2.x, 600.0f, 0.001f);
    T_ASSERT(!G_GetChannel(hero) || !G_GetChannel(hero)->code);
    bi_restore(f);
}

#endif
