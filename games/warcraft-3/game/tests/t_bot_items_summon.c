#ifdef BZ_TESTS

/* #580. A Human computer's Paladins on a 1.29.2 probe map spent their figurines and Book of the Dead
 * against three nearby enemies at full life, but kept them against two even at 20% life. */
#include "test.h"
#include "../skills/s_skills.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
slkTestData_t *parse_slk_string(char const *slk_text);
void free_slk_rows(slkTestData_t *rows);
void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);

enum {
    BIS_BOT = 2,
    BIS_ENEMY = 1,
    BIS_HUMAN = 0,
};

/* The Book's two types and the Egg's one share cooldownID AIfs. Shorten the Egg's cooldown to exercise
 * the second use with its first summon still alive. */
static char const bis_rows[] =
    "ID;PWXL;N;E\nB;X9;Y4;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"Cool1\"\nC;X5;K\"Dur1\"\n"
    "C;X6;K\"DataA1\"\nC;X7;K\"DataB1\"\nC;X8;K\"DataC1\"\nC;X9;K\"DataD1\"\n"
    "C;X1;Y2;K\"AInv\"\nC;X2;K\"AInv\"\nC;X3;K\"_\"\nC;X6;K6\nC;X7;K0\nC;X8;K1\n"
    "C;X1;Y3;K\"AIfs\"\nC;X2;K\"AIfs\"\nC;X3;K\"_\"\nC;X4;K20\nC;X5;K120\n"
    "C;X6;K4\nC;X7;K4\nC;X8;K\"nsce\"\nC;X9;K\"nsca\"\n"
    "C;X1;Y4;K\"AIfd\"\nC;X2;K\"AIfs\"\nC;X3;K\"_\"\nC;X4;K3\nC;X5;K180\nC;X6;K1\nC;X8;K\"nrdr\"\nE\n";
static ItemData_t bis_book = { .abilList = "AIfs", .cooldownID = "AIfs", .uses = 1, .usable = true, .perishable = true };
static ItemData_t bis_egg = { .abilList = "AIfd", .cooldownID = "AIfs", .uses = 1, .usable = true, .perishable = true };

/* A stationary fight keeps the head count fixed across the bot's one-second inventory scans. */
static edict_t *bis_unit(uint32_t player, float x) {
    edict_t *unit = alloc_test_unit(MAKEFOURCC('h','f','o','o'), x, 0);
    unit->s.player = player;
    unit->svflags |= SVF_MONSTER;
    unit->targtype = TARG_GROUND;
    unit->health.value = unit->health.max_value = 1000;
    unit->stand = unit_stand;
    unit->think = monster_think;
    unit->movetype = MOVETYPE_STEP;
    unit->unit_state->attack1.type = ATK_NONE;
    gi.LinkEntity(unit);
    unit_stand(unit);
    return unit;
}

static void bis_give(edict_t *hero, ItemData_t *data, uint32_t slot) {
    edict_t *item = alloc_test_unit(MAKEFOURCC('I','0','0','0'), 0, 0);
    item->targtype = TARG_ITEM;
    item->movetype = MOVETYPE_NONE;
    item->data.ItemData = data;
    G_AddItem(item);
    G_GetItem(item)->inventory_slot = -1;
    G_GetItem(item)->in_world = true;
    G_GetItem(item)->charges = 1;
    gi.LinkEntity(item);
    T_ASSERT(G_AddItemToSlot(hero, item, slot));
}

static void bis_run(unsigned frames) {
    FOR_LOOP(i, frames) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
        G_BotRunFrame();
    }
}

static edict_t *bis_carrier(uint32_t owner) {
    static UnitAbilities_t const abilities = { .abilList = "AInv", .heroAbilList = "" };
    static UnitBalance_t const balance = { .strength = 20 };
    edict_t *hero = bis_unit(owner, 0);
    hero->class_id = MAKEFOURCC('H','p','a','l');
    hero->data.UnitAbilities = &abilities;
    hero->data.UnitBalance = &balance;
    return hero;
}

#include "bot_figurine_hit.inc"

/* The computer script runs in both cases. Player zero's Hero must keep both items. */
static void bis_scene(uint32_t owner) {
    slkTestData_t *rows = parse_slk_string(bis_rows), *old;
    edict_t *hero;
    reset_entities();
    setup_test_world();
    old = G_SetSLKRows("AbilityData", rows);
    memset(level.alliances, 0, sizeof(level.alliances));
    level.time = 5000;
    game.clients[BIS_BOT].ps.number = BIS_BOT;
    T_ASSERT(G_BotStart(&game.clients[BIS_BOT].ps, "test_idle.ai", BOT_MELEE));
    hero = bis_carrier(owner);
    /* Retail spent the last pickup. Keep the Egg in slot zero so its short cooldown runs first. */
    bis_give(hero, &bis_book, 1);
    bis_give(hero, &bis_egg, 0);
    edict_t *foe = bis_unit(BIS_ENEMY, 90);
    unit_entercombat(hero, foe);
    bis_unit(BIS_ENEMY, 140);
    bis_unit(BIS_ENEMY, 650);
    hero->health.value = 200;
    S_ResolveAttackHit(foe, hero, 1);
    bis_run(11);
    T_NOT_NULL(G_InventoryItem(hero, 0));
    hero->health.value = 1000;
    bis_unit(BIS_ENEMY, 300);
    bis_unit(owner, -100);
    bis_unit(owner, -150);
    edict_t *ally = bis_unit(owner, -200);
    S_ResolveAttackHit(foe, hero, 1);
    bis_run(11);
    T_NOT_NULL(G_InventoryItem(hero, 0));
    G_FreeEdict(ally);
    S_ResolveAttackHit(foe, hero, 1);
    bis_run(11);
    T_EQ(G_InventoryItem(hero, 0) == NULL, owner == BIS_BOT);
    T_NOT_NULL(G_InventoryItem(hero, 1));
    bis_unit(BIS_ENEMY, 200);
    bis_run(10);
    S_ResolveAttackHit(foe, hero, 1);
    T_NOT_NULL(G_InventoryItem(hero, 1));
    bis_run(30);
    S_ResolveAttackHit(foe, hero, 1);
    T_EQ(G_InventoryItem(hero, 1) == NULL, owner == BIS_BOT);
    G_BotStop(BIS_BOT);
    reset_entities();
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

TEST(wc3_bot_items_summon, three_enemies_and_a_shared_cooldown) { bis_scene(BIS_BOT); }
TEST(wc3_bot_items_summon, human_keeps_both_items) { bis_scene(BIS_HUMAN); }

#endif
