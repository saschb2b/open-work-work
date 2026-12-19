#ifdef BZ_TESTS
/* Regression tests for the naval arena maps (BattleShips Allstars, Pro, Crossfire, X): ships bought at a shipyard,
 * armed with cannon items, fighting at sea. See the BattleShips section of
 * docs/games/warcraft-3/custom-map-compatibility.md. No test names a map or reads its archive. */
#include "test.h"
#include "../g_local.h"
#include <string.h>
#include <stdio.h>
#include "../skills/s_skills.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

static uint32_t naval_count_missiles(edict_t const *owner, uint32_t alias) {
    uint32_t count = 0;
    FILTER_EDICTS(ent, ent->inuse && ent->owner == owner && ent->class_id == alias && ent->currentmove) count++;
    return count;
}

/* Lands every missile the owner has in flight, as their travel would, and returns the damage they dealt. */
static float naval_land_missiles(edict_t const *owner, edict_t const *target) {
    float const before = target->health.value;
    FILTER_EDICTS(ent, ent->inuse && ent->owner == owner && ent->currentmove && ent->currentmove->endfunc &&
                  (ent->class_id == MAKEFOURCC('A','0','0','0') || ent->class_id == MAKEFOURCC('A','0','0','1')))
        ent->currentmove->endfunc(ent);
    return before - target->health.value;
}

/* A ship's weapons are cannon items, each granting its own Phoenix Fire (Apxf) alias with the cannon's range,
 * cooldown and damage. Every carried cannon fires on its own clock, and two identical cannons fire twice: that is how
 * a ship's firepower grows. The engine resolved Phoenix Fire only from the unit's own ability list and timed all of
 * it with one clock, so cannon items never fired and the ships could not fight. */
TEST(wc3_custom_maps, every_carried_phoenix_fire_item_fires_on_its_own_cooldown) {
    static cstring_t const abilities =
        "ID;PWXL;N;EBB;Y4;X10\n"
        "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\nC;Y1;X4;K\"targs1\"\nC;Y1;X5;K\"Area1\"\n"
        "C;Y1;X6;K\"Cool1\"\nC;Y1;X7;K\"DataA1\"\nC;Y1;X8;K\"Dur1\"\nC;Y1;X9;K\"HeroDur1\"\nC;Y1;X10;K\"DataC1\"\n"
        "C;Y2;X1;K\"AInv\"\nC;Y2;X2;K\"AInv\"\nC;Y2;X3;K1\nC;Y2;X7;K6\nC;Y2;X10;K1\n"
        "C;Y3;X1;K\"A000\"\nC;Y3;X2;K\"Apxf\"\nC;Y3;X3;K1\nC;Y3;X4;K\"air,enemies,ground,structure,vulnerable\"\n"
        "C;Y3;X5;K700\nC;Y3;X6;K1.5\nC;Y3;X7;K25\nC;Y3;X8;K0.01\nC;Y3;X9;K0.01\n"
        "C;Y4;X1;K\"A001\"\nC;Y4;X2;K\"Apxf\"\nC;Y4;X3;K1\nC;Y4;X4;K\"air,enemies,ground,structure,vulnerable\"\n"
        "C;Y4;X5;K500\nC;Y4;X6;K1\nC;Y4;X7;K8\nC;Y4;X8;K0.01\nC;Y4;X9;K0.01\nE\n";
    static cstring_t const items =
        "ID;PWXL;N;EBB;Y4;X3\n"
        "C;Y1;X1;K\"itemID\"\nC;Y1;X2;K\"abilList\"\nC;Y1;X3;K\"droppable\"\n"
        "C;Y2;X1;K\"ratf\"\nC;Y2;X2;K\"A000\"\nC;Y2;X3;K\"true\"\n"
        "C;Y3;X1;K\"rde2\"\nC;Y3;X2;K\"A000\"\nC;Y3;X3;K\"true\"\n"
        "C;Y4;X1;K\"spro\"\nC;Y4;X2;K\"A001,A001\"\nC;Y4;X3;K\"true\"\nE\n";
    static UnitAbilities_t const inventory = { .abilList = "AInv" };
    uint32_t const codes[] = { MAKEFOURCC('r','a','t','f'), MAKEFOURCC('r','d','e','2'), MAKEFOURCC('s','p','r','o') };
    uint32_t const big = MAKEFOURCC('A','0','0','0'), small = MAKEFOURCC('A','0','0','1');
    slkTestData_t *arows = parse_slk_string(abilities), *old_abilities = G_SetSLKRows("AbilityData", arows);
    slkTestData_t *irows = parse_slk_string(items), *old_items = G_SetSLKRows("ItemData", irows);
    edict_t *ship, *enemy, *cannons[3];

    reset_entities(); setup_test_world();
    memset(level.alliances, 0, sizeof(level.alliances));
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    ship =alloc_test_unit(MAKEFOURCC('H','p','a','l'), 0.0f, 0.0f);
    enemy = alloc_test_unit(MAKEFOURCC('H','p','a','l'), 400.0f, 0.0f);
    ship->data.UnitAbilities = &inventory;
    ship->s.player = 0; enemy->s.player = 1;
    ship->svflags |= SVF_MONSTER; enemy->svflags |= SVF_MONSTER;
    ship->targtype = enemy->targtype = TARG_GROUND;
    ship->think = enemy->think = monster_think;
    enemy->health.value = enemy->health.max_value = 1000.0f;
    enemy->unit_state->armor_value = 0.0f;
    FOR_LOOP(i, 3) {
        cannons[i] = alloc_test_unit(codes[i], 0.0f, 0.0f);
        cannons[i]->targtype = TARG_ITEM;
        G_AddItem(cannons[i]);
        G_GetItem(cannons[i])->in_world = true;
        G_GetItem(cannons[i])->inventory_slot = -1;
        T_ASSERT(G_AddItemToSlot(ship, cannons[i], i));
        /* the clocks have run up: a cannon's first beat comes a cooldown after it came aboard (#3113) */
        FOR_LOOP(j, 2) G_GetItem(cannons[i])->phoenix_fire_next_ms[j] = 1000;
    }

    level.time = 1000; G_RunEntities();
    T_EQ(naval_count_missiles(ship, big), 2u); /* both identical cannons */
    T_EQ(naval_count_missiles(ship, small), 2u); /* the item listing A001 twice */
    T_FEQ(naval_land_missiles(ship, enemy), 2 * 25.0f + 2 * 8.0f, 0.001f);

    /* The clocks live on the cannons and survive a save. */
    {
        cstring_t path = Test_TempPath("naval-cannon-clocks.bin");
        uint32_t const ship_index = ship->s.number, enemy_index = enemy->s.number;
        T_ASSERT(WriteGame(path));
        T_ASSERT(ReadGame(path));
        remove(path);
        ship = g_edicts + ship_index; enemy = g_edicts + enemy_index;
    }
    level.time = 1400; G_RunEntities(); /* every cannon is still cooling down */
    T_EQ(naval_count_missiles(ship, big) + naval_count_missiles(ship, small), 0u);

    level.time = 2000; G_RunEntities(); /* the small cannon's 1 s cooldown is over, the big ones' 1.5 s is not */
    T_EQ(naval_count_missiles(ship, big), 0u);
    T_EQ(naval_count_missiles(ship, small), 2u);
    T_FEQ(naval_land_missiles(ship, enemy), 2 * 8.0f, 0.001f);
    level.time = 2500; G_RunEntities();
    T_EQ(naval_count_missiles(ship, big), 2u);
    T_FEQ(naval_land_missiles(ship, enemy), 2 * 25.0f, 0.001f);

    /* A cannon taken out of the hold stops firing; the others keep their own clocks. */
    T_ASSERT(G_DropItem(ship, 1));
    level.time = 4000; G_RunEntities();
    T_EQ(naval_count_missiles(ship, big), 1u);

    reset_entities();
    G_SetSLKRows("ItemData", old_items); free_slk_rows(irows);
    G_SetSLKRows("AbilityData", old_abilities); free_slk_rows(arows);
}

#endif
