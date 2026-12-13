#ifdef BZ_TESTS

/* How far a computer player's idle hero goes for an item on the ground (#869). 1.29.2, measured on Plunder Isle with a
 * Human computer's idle Mountain King (collision 32): a Potion of Healing moved 1190 west of him, then 20 closer every
 * 3 s, was left at 1050 and taken at 1030, ordered on the AI's next 1 s tick; items 1200, 1500 and 2000 away were left
 * 20 s each. That is 1000 from the hero's edge. The engine looked 600 from his centre. */

#include "../g_local.h"
#include "jass/jass.h"
#include "shared/test.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
slkTestData_t *parse_slk_string(char const *slk_text);
void free_slk_rows(slkTestData_t *rows);
void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);

enum {
    PR_HERO = MAKEFOURCC('H','m','k','g'),
    PR_BOT = 2, // player slot of the computer player whose script runs
    PR_EDGE = 32, // world units; the Mountain King's collision in 1.29.2's UnitBalance
    PR_TICKS = 40, // frames; 4 s, past the AI's 1 s item tick three times over
};

/* The hero's inventory as 1.29.2's AbilityData.slk has it. */
static const char pr_ability_slk[] =
    "ID;PWXL;N;EBB;Y2;X12\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\nC;Y1;X4;K\"targs1\"\nC;Y1;X8;K\"DataA1\"\n"
    "C;Y1;X9;K\"DataB1\"\nC;Y1;X10;K\"DataC1\"\nC;Y1;X11;K\"DataD1\"\nC;Y1;X12;K\"DataE1\"\n"
    "C;Y2;X1;K\"AInv\"\nC;Y2;X2;K\"AInv\"\nC;Y2;X3;K1\nC;Y2;X4;K\"_\"\nC;Y2;X8;K6\nC;Y2;X9;K0\nC;Y2;X10;K1\n"
    "C;Y2;X11;K1\nC;Y2;X12;K1\nE\n";

static ItemData_t pr_potion = { .abilList = "", .droppable = true };

typedef struct { slkTestData_t *abil, *old; } prFix_t;

static prFix_t pr_install(void) {
    prFix_t f = { parse_slk_string(pr_ability_slk) };
    reset_entities();
    setup_test_world();
    memset(level.alliances, 0, sizeof(level.alliances));
    f.old = G_SetSLKRows("AbilityData", f.abil);
    level.time = 5000;
    return f;
}

static void pr_restore(prFix_t f) {
    G_BotStop(PR_BOT);
    reset_entities();
    G_SetSLKRows("AbilityData", f.old);
    free_slk_rows(f.abil);
}

/* An idle computer Mountain King at the origin. */
static edict_t *pr_hero(void) {
    static UnitAbilities_t const abilities = { .abilList = "AInv", .heroAbilList = "" };
    static UnitBalance_t const balance = { .strength = 20 };
    edict_t *hero = alloc_test_unit(PR_HERO, 0, 0);
    hero->s.player = PR_BOT;
    hero->svflags |= SVF_MONSTER;
    hero->targtype = TARG_GROUND;
    hero->health.value = hero->health.max_value = 1000;
    hero->stand = unit_stand; hero->think = monster_think; hero->movetype = MOVETYPE_STEP;
    hero->unitinfo.MoveSpeed = 270.0f; hero->unitinfo.TurnSpeed = 1.0f;
    hero->collision = PR_EDGE;
    hero->data.UnitAbilities = &abilities;
    hero->data.UnitBalance = &balance;
    gi.LinkEntity(hero);
    unit_stand(hero);
    return hero;
}

static edict_t *pr_item(float x) {
    edict_t *item = alloc_test_unit(MAKEFOURCC('p','h','e','a'), x, 0);
    item->targtype = TARG_ITEM;
    item->movetype = MOVETYPE_NONE;
    item->data.ItemData = &pr_potion;
    G_AddItem(item);
    G_GetItem(item)->inventory_slot = -1;
    G_GetItem(item)->in_world = true;
    gi.LinkEntity(item);
    return item;
}

/* An idle script for the computer player with heroes taking items (common.ai's SetHeroesTakeItems), then PR_TICKS
 * frames through the bots' own frame entry: was the hero sent for `item`? */
static bool pr_goes_for(edict_t *hero, edict_t *item) {
    if (!level.bots[PR_BOT].vm) {
        if (!G_BotStart(&game.clients[PR_BOT].ps, "test_idle.ai", BOT_MELEE)) return false;
        level.bots[PR_BOT].flags |= BOT_HEROES_TAKE_ITEM;
    }
    FOR_LOOP(i, PR_TICKS) {
        level.time += FRAMETIME;
        G_RunEntities();
        G_BotRunFrame();
        if (hero->goalentity == item || !G_GetItem(item)->in_world) return true;
    }
    return false;
}

/* 1030 from his centre, inside 1000 of his edge: retail's taken item. */
TEST(wc3_bot_item_pickup_reach, hero_goes_for_an_item_1030_away) {
    prFix_t f = pr_install();
    edict_t *hero = pr_hero();
    T_ASSERT(pr_goes_for(hero, pr_item(-1030)));
    pr_restore(f);
}

/* 1050 from his centre is past it: retail's hero left it through three ticks. */
TEST(wc3_bot_item_pickup_reach, hero_leaves_an_item_1050_away) {
    prFix_t f = pr_install();
    edict_t *hero = pr_hero();
    T_ASSERT(!pr_goes_for(hero, pr_item(-1050)));
    T_FEQ(hero->s.origin2.x, 0.0f, 0.001f);
    pr_restore(f);
}

#endif
