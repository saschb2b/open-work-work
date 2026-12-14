#ifdef BZ_TESTS

/* An item's use is its inventory slot's order, useslot1..6 (852008 + slot), #1552. 1.29.2, measured with
 * tools/parity/probes/item-use-order.j: a script's UnitUseItemPoint issued the point order 852008 for a Flare Gun in
 * slot 1 and 852010 for one in slot 3, UnitUseItemTarget the target order, UnitUseItem of a potion the immediate one,
 * each in the call. The order was the unit's current order until the use's effect (a Wand of Illusion's walk to a
 * Footman beyond its range included) and 0 after it; an instant use read 0 at once. The engine issued no order. */

#include "../g_local.h"
#include "../skills/s_skills.h"
#include "jass/jass.h"
#include "shared/test.h"

slkTestData_t *parse_slk_string(char const *slk_text);
void free_slk_rows(slkTestData_t *rows);
void reset_entities(void);
void setup_test_world(void);
bool run_test_jass(cstring_t src);
void G_RunEntities(void);

/* t_script_item_use.c's rows: the hero's six-slot inventory (AInv), a healing potion (AIh1 of class AIhe), a Healing Salve (AIrl) on one friendly unit
 * within 50, a Flare Gun (AIfa) at a point. */
static const char iso_ability_slk[] =
    "ID;PWXL;N;EBB;Y5;X13\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\nC;Y1;X4;K\"targs1\"\nC;Y1;X5;K\"Rng1\"\n"
    "C;Y1;X6;K\"Area1\"\nC;Y1;X7;K\"DataA1\"\nC;Y1;X8;K\"DataC1\"\nC;Y1;X9;K\"DataD1\"\nC;Y1;X10;K\"DataE1\"\n"
    "C;Y1;X11;K\"Dur1\"\nC;Y1;X12;K\"HeroDur1\"\nC;Y1;X13;K\"BuffID1\"\n"
    "C;Y2;X1;K\"AInv\"\nC;Y2;X2;K\"AInv\"\nC;Y2;X3;K1\nC;Y2;X4;K\"_\"\nC;Y2;X7;K6\nC;Y2;X8;K1\nC;Y2;X9;K1\n"
    "C;Y2;X10;K1\n"
    "C;Y3;X1;K\"AIh1\"\nC;Y3;X2;K\"AIhe\"\nC;Y3;X3;K1\nC;Y3;X4;K\"_\"\nC;Y3;X7;K180\n"
    "C;Y4;X1;K\"AIrl\"\nC;Y4;X2;K\"AIrl\"\nC;Y4;X3;K1\nC;Y4;X4;K\"air,ground,friend,organic\"\nC;Y4;X5;K50\n"
    "C;Y4;X7;K400\nC;Y4;X11;K45\nC;Y4;X12;K45\nC;Y4;X13;K\"BIrg\"\n"
    "C;Y5;X1;K\"AIfa\"\nC;Y5;X2;K\"AIfa\"\nC;Y5;X3;K1\nC;Y5;X6;K100\nC;Y5;X11;K20\nE\n";
static const char iso_item_slk[] =
    "ID;PWXL;N;EBB;Y4;X6\n"
    "C;Y1;X1;K\"itemID\"\nC;Y1;X2;K\"file\"\nC;Y1;X3;K\"abilList\"\nC;Y1;X4;K\"uses\"\nC;Y1;X5;K\"usable\"\n"
    "C;Y1;X6;K\"perishable\"\n"
    "C;Y2;X1;K\"I0hp\"\nC;Y2;X2;K\"item.mdl\"\nC;Y2;X3;K\"AIh1\"\nC;Y2;X4;K1\nC;Y2;X5;K1\nC;Y2;X6;K1\n"
    "C;Y3;X1;K\"I0sv\"\nC;Y3;X2;K\"item.mdl\"\nC;Y3;X3;K\"AIrl\"\nC;Y3;X4;K3\nC;Y3;X5;K1\nC;Y3;X6;K1\n"
    "C;Y4;X1;K\"I0fg\"\nC;Y4;X2;K\"item.mdl\"\nC;Y4;X3;K\"AIfa\"\nC;Y4;X4;K3\nC;Y4;X5;K1\nC;Y4;X6;K1\nE\n";

/* The hero carries the potion in slot 1, the salve in slot 2, the flare gun in slot 3; an ally stands within the
 * salve's range, another 400 away. Each issued-order event of the hero records its kind and id. */
static cstring_t const iso_jass =
    "globals\n"
    "  unit hero = null\n"
    "  unit ally = null\n"
    "  unit far = null\n"
    "  item potion = null\n"
    "  item salve = null\n"
    "  item flare = null\n"
    "  string kind = \"\"\n"
    "  integer id = 0\n"
    "  integer events = 0\n"
    "  integer after = -1\n"
    "endglobals\n"
    "function give takes integer t returns item\n"
    "  local item i = CreateItem(t, 0.0, 0.0)\n"
    "  call BJassAssert(UnitAddItem(hero, i), \"the hero did not take the item\")\n"
    "  return i\n"
    "endfunction\n"
    "function seen takes string k returns nothing\n"
    "  if GetTriggerUnit() == hero then\n"
    "    set kind = k\n"
    "    set id = GetIssuedOrderId()\n"
    "    set events = events + 1\n"
    "  endif\n"
    "endfunction\n"
    "function on_imm takes nothing returns nothing\n"
    "  call seen(\"imm\")\n"
    "endfunction\n"
    "function on_point takes nothing returns nothing\n"
    "  call seen(\"point\")\n"
    "endfunction\n"
    "function on_target takes nothing returns nothing\n"
    "  call seen(\"target\")\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    "  local trigger a = CreateTrigger()\n"
    "  local trigger b = CreateTrigger()\n"
    "  local trigger c = CreateTrigger()\n"
    "  set hero = CreateUnit(Player(0), 'Hpal', 0.0, 0.0, 0.0)\n"
    "  set ally = CreateUnit(Player(0), 'hfoo', 32.0, 0.0, 0.0)\n"
    "  set far = CreateUnit(Player(0), 'hfoo', 400.0, 0.0, 0.0)\n"
    "  set potion = give('I0hp')\n"
    "  set salve = give('I0sv')\n"
    "  set flare = give('I0fg')\n"
    "  call TriggerRegisterPlayerUnitEvent(a, Player(0), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)\n"
    "  call TriggerAddAction(a, function on_imm)\n"
    "  call TriggerRegisterPlayerUnitEvent(b, Player(0), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)\n"
    "  call TriggerAddAction(b, function on_point)\n"
    "  call TriggerRegisterPlayerUnitEvent(c, Player(0), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)\n"
    "  call TriggerAddAction(c, function on_target)\n"
    "endfunction\n"
    "function use_potion takes nothing returns nothing\n"
    "  call BJassAssert(UnitUseItem(hero, potion), \"the potion was not drunk\")\n"
    "  set after = GetUnitCurrentOrder(hero)\n"
    "endfunction\n"
    "function use_flare takes nothing returns nothing\n"
    "  call UnitUseItemPoint(hero, flare, 128.0, 128.0)\n"
    "  set after = GetUnitCurrentOrder(hero)\n"
    "endfunction\n"
    "function use_salve takes nothing returns nothing\n"
    "  call BJassAssert(UnitUseItemTarget(hero, salve, ally), \"the salve was not used on the ally\")\n"
    "  set after = GetUnitCurrentOrder(hero)\n"
    "endfunction\n"
    "function use_salve_far takes nothing returns nothing\n"
    "  call BJassAssert(UnitUseItemTarget(hero, salve, far), \"the walk to the far ally was refused\")\n"
    "  set after = GetUnitCurrentOrder(hero)\n"
    "endfunction\n"
    "function read_order takes nothing returns nothing\n"
    "  set after = GetUnitCurrentOrder(hero)\n"
    "endfunction\n"
    "function check_potion takes nothing returns nothing\n"
    "  call BJassAssert(events == 1 and kind == \"imm\", \"one immediate order, got \" + kind)\n"
    "  call BJassAssert(id == 852008, \"slot 1's order 852008, got \" + I2S(id))\n"
    "  call BJassAssert(after == 0, \"the drink is instant: order 0, got \" + I2S(after))\n"
    "endfunction\n"
    "function check_flare takes nothing returns nothing\n"
    "  call BJassAssert(events == 1 and kind == \"point\", \"one point order, got \" + kind)\n"
    "  call BJassAssert(id == 852010, \"slot 3's order 852010, got \" + I2S(id))\n"
    "endfunction\n"
    "function check_salve takes nothing returns nothing\n"
    "  call BJassAssert(events == 1 and kind == \"target\", \"one target order, got \" + kind)\n"
    "  call BJassAssert(id == 852009, \"slot 2's order 852009, got \" + I2S(id))\n"
    "endfunction\n"
    "function check_no_order takes nothing returns nothing\n"
    "  call BJassAssert(after == 0, \"no current order, got \" + I2S(after))\n"
    "endfunction\n"
    "function check_slot2_order takes nothing returns nothing\n"
    "  call BJassAssert(after == 852009, \"current order 852009, got \" + I2S(after))\n"
    "endfunction\n";

typedef struct {
    slkTestData_t *abil, *items, *old_abil, *old_items;
    edict_t *hero, *ally, *far, *salve;
} isoFix_t;

static edict_t *iso_find(uint32_t class_id, float x) {
    FOR_LOOP(i, globals.num_edicts) {
        edict_t *e = &g_edicts[i];
        if (e->inuse && e->class_id == class_id && e->s.origin2.x == x && !G_GetItem(e)) return e;
    }
    return NULL;
}

static bool iso_install(isoFix_t *f) {
    memset(f, 0, sizeof(*f));
    reset_entities();
    setup_test_world();
    memset(level.alliances, 0, sizeof(level.alliances));
    level.time = 5000;
    f->abil = parse_slk_string(iso_ability_slk);
    f->items = parse_slk_string(iso_item_slk);
    f->old_abil = G_SetSLKRows("AbilityData", f->abil);
    f->old_items = G_SetSLKRows("ItemData", f->items);
    g_edicts[0].client->ps.number = 0;
    if (!run_test_jass(iso_jass)) return false;
    f->hero = iso_find(MAKEFOURCC('H','p','a','l'), 0.0f);
    f->ally = iso_find(MAKEFOURCC('h','f','o','o'), 32.0f);
    f->far = iso_find(MAKEFOURCC('h','f','o','o'), 400.0f);
    f->salve = f->hero ? G_InventoryItem(f->hero, 1) : NULL;
    /* the fixture's UnitBalance has no targType column, and the salve refuses a unit at full life */
    for (edict_t **u = &f->ally; u <= &f->far; u++)
        if (*u) (*u)->targtype = TARG_GROUND, G_SetHealth(*u, (*u)->health.max_value * 0.5f);
    if (f->hero) f->hero->health.value = f->hero->health.max_value * 0.5f;
    return f->hero && f->ally && f->far && f->salve;
}

static void iso_restore(isoFix_t *f) {
    reset_entities();
    G_SetSLKRows("ItemData", f->old_items);
    G_SetSLKRows("AbilityData", f->old_abil);
    free_slk_rows(f->items);
    free_slk_rows(f->abil);
}

/* Calls the script's `fn` and runs the events it published, as the frame's event pass would. */
static bool iso_call(cstring_t fn) {
    jass_callbyname(level.vm, fn, false);
    if (jass_rterror_pending(level.vm)) {
        fprintf(stderr, "JASS test error: %s\n", jass_rterror_message(level.vm));
        return false;
    }
    G_RunEventsNow();
    return true;
}

bool check_jass(cstring_t func);

/* A potion's use is the immediate order of its slot, slot 1's 852008; the drink is instant, so the order reads 0. */
TEST(wc3_item_slot_order, a_potion_issues_its_slots_immediate_order) {
    isoFix_t f;
    T_ASSERT(iso_install(&f));
    if (f.hero) {
        T_ASSERT(iso_call("use_potion"));
        T_ASSERT(check_jass("check_potion"));
    }
    iso_restore(&f);
}

/* A Flare Gun in slot 3 issues 852010 at its point. */
TEST(wc3_item_slot_order, a_point_item_issues_its_slots_point_order) {
    isoFix_t f;
    T_ASSERT(iso_install(&f));
    if (f.hero) {
        T_ASSERT(iso_call("use_flare"));
        T_ASSERT(check_jass("check_flare"));
    }
    iso_restore(&f);
}

/* A salve on an ally in range is slot 2's target order, 852009, and an instant use: 0 right after the call. */
TEST(wc3_item_slot_order, an_instant_target_use_reads_no_order_after_it) {
    isoFix_t f;
    T_ASSERT(iso_install(&f));
    if (f.hero) {
        T_ASSERT(iso_call("use_salve"));
        T_ASSERT(check_jass("check_salve"));
        T_ASSERT(check_jass("check_no_order"));
    }
    iso_restore(&f);
}

/* An ally beyond the salve's range: the hero walks under 852009, its current order, and reads 0 once the charge is
 * spent on arrival. */
TEST(wc3_item_slot_order, the_slot_order_lasts_until_the_use) {
    isoFix_t f;
    uint32_t frames = 0;
    T_ASSERT(iso_install(&f));
    if (f.hero) {
        T_ASSERT(iso_call("use_salve_far"));
        T_ASSERT(check_jass("check_salve"));
        T_ASSERT(check_jass("check_slot2_order"));
        while (frames++ < 100 && G_ItemCharges(f.salve) == 3) {
            level.time += FRAMETIME;
            G_RunEntities();
            T_ASSERT(iso_call("read_order"));
            if (G_ItemCharges(f.salve) == 3) T_ASSERT(check_jass("check_slot2_order"));
        }
        T_EQ(G_ItemCharges(f.salve), 2);
        T_ASSERT(check_jass("check_no_order"));
    }
    iso_restore(&f);
}

#endif
