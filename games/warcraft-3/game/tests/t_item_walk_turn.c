#ifdef BZ_TESTS
#include "../g_local.h"
#include "t_utils.h"
#include "shared/test.h"

void G_RunEntities(void);
bool check_jass(cstring_t func);

/* Item-use-order.j (#1563) gives a Paladin a point 200 south. The summoned unit is immaterial here. */
static char const iwt_abil[] =
    "ID;PWXL;N;EBB;Y3;X8\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\nC;Y1;X4;K\"Rng1\"\n"
    "C;Y1;X5;K\"DataA1\"\nC;Y1;X6;K\"DataC1\"\nC;Y1;X7;K\"UnitID1\"\nC;Y1;X8;K\"targs1\"\n"
    "C;Y2;X1;K\"AInv\"\nC;Y2;X2;K\"AInv\"\nC;Y2;X3;K1\nC;Y2;X5;K6\nC;Y2;X6;K1\n"
    "C;Y3;X1;K\"AIpm\"\nC;Y3;X2;K\"AIpm\"\nC;Y3;X3;K1\nC;Y3;X4;K100\nC;Y3;X7;K\"hfoo\"\nC;Y3;X8;K\"ground\"\nE\n";
static char const iwt_items[] =
    "ID;PWXL;N;EBB;Y2;X5\n"
    "C;Y1;X1;K\"itemID\"\nC;Y1;X2;K\"file\"\nC;Y1;X3;K\"abilList\"\nC;Y1;X4;K\"uses\"\nC;Y1;X5;K\"usable\"\n"
    "C;Y2;X1;K\"gobm\"\nC;Y2;X2;K\"item.mdl\"\nC;Y2;X3;K\"AIpm\"\nC;Y2;X4;K4\nC;Y2;X5;K1\nE\n";
static char const iwt_script[] =
    "globals\n  unit hero = null\n  item mine = null\nendglobals\n"
    "function main takes nothing returns nothing\n"
    "  set hero = CreateUnit(Player(0), 'Hpal', 0.0, 0.0, 0.0)\n"
    "  set mine = UnitAddItemById(hero, 'gobm')\nendfunction\n"
    "function go takes nothing returns nothing\n"
    "  call UnitUseItemPoint(hero, mine, 0.0, -200.0)\nendfunction\n";

/* Retail starts at 1.02 facing south, or 1.05 after turning from east. Both spend a charge by 1.41. */
static void iwt_walk(float facing, float south) {
    reset_entities();
    setup_test_world();
    level.time = 1000;
    slkTestData_t *abil = parse_slk_string(iwt_abil), *items = parse_slk_string(iwt_items);
    slkTestData_t *old = G_SetSLKRows("AbilityData", abil), *prior = G_SetSLKRows("ItemData", items);
    edict_t *hero = NULL;
    T_ASSERT(run_test_jass(iwt_script));
    FILTER_EDICTS(u, u->inuse && u->class_id == MAKEFOURCC('H','p','a','l')) hero = u;
    T_NOT_NULL(hero);
    if (hero && G_InventoryItem(hero, 0)) {
        edict_t *mine = G_InventoryItem(hero, 0);
        hero->unitinfo.MoveSpeed = 290;
        hero->unitinfo.TurnSpeed = 0.6f;
        hero->unitinfo.PropWindow = DEG2RAD(60);
        hero->facing = DEG2RAD(facing);
        T_ASSERT(check_jass("go"));
        G_RunEntities();
        T_FEQ(hero->s.origin2.y, 0, 0.01f);
        for (int i = 1; i <= 4; i++) {
            level.time += FRAMETIME;
            G_RunEntities();
            if (i == 1) T_FEQ(-hero->s.origin2.y, south, 1.0f);
            T_EQ(G_ItemCharges(mine), i < 4 ? 4 : 3);
        }
    } else {
        T_ASSERT(false);
    }
    reset_entities();
    G_SetSLKRows("ItemData", prior);
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(items);
    free_slk_rows(abil);
}

TEST(wc3_item_walk_turn, a_point_to_the_side_costs_a_turn) { iwt_walk(0, 13.91f); }
TEST(wc3_item_walk_turn, a_point_ahead_starts_on_the_first_update) { iwt_walk(270, 23.20f); }
#endif
