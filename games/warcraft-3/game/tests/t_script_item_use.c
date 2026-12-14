#ifdef BZ_TESTS

/* common.j's UnitUseItem, UnitUseItemPoint and UnitUseItemTarget order a unit to use an item it carries, with no
 * target, at a point or on a widget, and return whether the order was taken. Retail scripts call them: Monolith's
 * "Computer Ally Gets Shard" makes a computer hero use the shard it picked up (UnitUseItem), and UndeadX01's paladins
 * read a Scroll of Town Portal at a point (Blizzard.j's UnitUseItemPointLoc). The three natives returned false and
 * used nothing. */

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

enum {
    SIU_LIFE = 1000, // hit points; the hero's maximum in these tests
    SIU_HURT = 300, // hit points the hero is left with before it drinks
    SIU_HEAL = 180, // hit points; the potion row's DataA
};

/* The 1.29.2 shape of the rows: a healing potion whose alias (AIh1) is not its class (AIhe) and names no target, a
 * Healing Salve (AIrl) cast on one friendly unit within 50, and a Flare Gun (AIfa) cast at a point. */
static const char siu_ability_slk[] =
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
/* I0hp potion, I0sv salve, I0fg flare gun, I0rg a ring with nothing to use. */
static const char siu_item_slk[] =
    "ID;PWXL;N;EBB;Y5;X6\n"
    "C;Y1;X1;K\"itemID\"\nC;Y1;X2;K\"file\"\nC;Y1;X3;K\"abilList\"\nC;Y1;X4;K\"uses\"\nC;Y1;X5;K\"usable\"\n"
    "C;Y1;X6;K\"perishable\"\n"
    "C;Y2;X1;K\"I0hp\"\nC;Y2;X2;K\"item.mdl\"\nC;Y2;X3;K\"AIh1\"\nC;Y2;X4;K1\nC;Y2;X5;K1\nC;Y2;X6;K1\n"
    "C;Y3;X1;K\"I0sv\"\nC;Y3;X2;K\"item.mdl\"\nC;Y3;X3;K\"AIrl\"\nC;Y3;X4;K3\nC;Y3;X5;K1\nC;Y3;X6;K1\n"
    "C;Y4;X1;K\"I0fg\"\nC;Y4;X2;K\"item.mdl\"\nC;Y4;X3;K\"AIfa\"\nC;Y4;X4;K3\nC;Y4;X5;K1\nC;Y4;X6;K1\n"
    "C;Y5;X1;K\"I0rg\"\nC;Y5;X2;K\"item.mdl\"\nC;Y5;X3;K\"\"\nC;Y5;X4;K0\nC;Y5;X5;K0\nC;Y5;X6;K0\nE\n";

/* The hero carries the four items in slots 0 to 3; `other` is a second hero of the same player carrying nothing, an
 * ally stands within the salve's range and another one out of it, a foe of player 1 beside the hero. */
static cstring_t const siu_jass =
    "globals\n"
    "  unit hero = null\n"
    "  unit other = null\n"
    "  unit ally = null\n"
    "  unit far = null\n"
    "  unit foe = null\n"
    "  item potion = null\n"
    "  item salve = null\n"
    "  item flare = null\n"
    "  item ring = null\n"
    "endglobals\n"
    "function give takes integer id returns item\n"
    "  local item i = CreateItem(id, 0.0, 0.0)\n"
    "  call BJassAssert(UnitAddItem(hero, i), \"the hero did not take the item\")\n"
    "  return i\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    "  set hero = CreateUnit(Player(0), 'Hpal', 0.0, 0.0, 0.0)\n"
    "  set other = CreateUnit(Player(0), 'Hpal', 0.0, 300.0, 0.0)\n"
    "  set ally = CreateUnit(Player(0), 'hfoo', 32.0, 0.0, 0.0)\n"
    "  set far = CreateUnit(Player(0), 'hfoo', 400.0, 0.0, 0.0)\n"
    "  set foe = CreateUnit(Player(1), 'hfoo', -64.0, 0.0, 0.0)\n"
    "  set potion = give('I0hp')\n"
    "  set salve = give('I0sv')\n"
    "  set flare = give('I0fg')\n"
    "  set ring = give('I0rg')\n"
    "endfunction\n"
    "function use_potion takes nothing returns nothing\n"
    "  call BJassAssert(not UnitUseItem(other, potion), \"a unit used an item it does not carry\")\n"
    "  call BJassAssert(not UnitUseItem(hero, ring), \"an item with nothing to use was used\")\n"
    "  call BJassAssert(UnitUseItem(hero, salve), \"1.29.2 answers true for a unit-target item, unused\")\n"
    "  call BJassAssert(UnitUseItem(hero, flare), \"1.29.2 answers true for a point-target item, unused\")\n"
    "  call BJassAssert(UnitUseItem(hero, potion), \"the potion was not drunk\")\n"
    "endfunction\n"
    "function salve_on_foe takes nothing returns nothing\n"
    "  call BJassAssert(not UnitUseItemTarget(hero, salve, foe), \"the salve was used on an enemy\")\n"
    "endfunction\n"
    "function salve_on_ally takes nothing returns nothing\n"
    "  call BJassAssert(not UnitUseItemTarget(other, salve, ally), \"a unit used an item it does not carry\")\n"
    "  call BJassAssert(not UnitUseItemTarget(hero, potion, ally), \"a no-target item was used on a unit\")\n"
    "  call BJassAssert(UnitUseItemTarget(hero, salve, ally), \"the salve was not used on the ally\")\n"
    "endfunction\n"
    "function salve_on_far_ally takes nothing returns nothing\n"
    "  call BJassAssert(UnitUseItemTarget(hero, salve, far), \"the walk to the far ally was refused\")\n"
    "endfunction\n"
    "function flare_at_point takes nothing returns nothing\n"
    "  call BJassAssert(not UnitUseItemPoint(other, flare, 128.0, 128.0), \"a unit used an item it does not carry\")\n"
    "  call BJassAssert(not UnitUseItemPoint(hero, salve, 128.0, 128.0), \"a unit-target item was used at a point\")\n"
    "  call BJassAssert(not UnitUseItemPoint(hero, potion, 128.0, 128.0), \"a no-target item was used at a point\")\n"
    "  call BJassAssert(not UnitUseItemPoint(hero, flare, 128.0, 128.0), \"1.29.2 answers false, fired or not\")\n"
    "endfunction\n";

typedef struct {
    slkTestData_t *abil, *items, *old_abil, *old_items;
    edict_t *hero, *ally, *far, *foe, *potion, *salve, *flare;
} siuFix_t;

static edict_t *siu_find(uint32_t class_id, uint32_t player, float x) {
    FOR_LOOP(i, globals.num_edicts) {
        edict_t *e = &g_edicts[i];
        if (e->inuse && e->class_id == class_id && e->s.player == player && e->s.origin2.x == x &&
            (e->targtype == TARG_ITEM || !G_GetItem(e))) return e;
    }
    return NULL;
}

static edict_t *siu_carried(edict_t *hero, uint32_t class_id) {
    FOR_LOOP(slot, MAX_INVENTORY) {
        edict_t *item = hero ? G_InventoryItem(hero, slot) : NULL;
        if (item && item->class_id == class_id) return item;
    }
    return NULL;
}

static bool siu_install(siuFix_t *f) {
    memset(f, 0, sizeof(*f));
    reset_entities();
    setup_test_world();
    memset(level.alliances, 0, sizeof(level.alliances));
    level.time = 5000;
    f->abil = parse_slk_string(siu_ability_slk);
    f->items = parse_slk_string(siu_item_slk);
    f->old_abil = G_SetSLKRows("AbilityData", f->abil);
    f->old_items = G_SetSLKRows("ItemData", f->items);
    g_edicts[0].client->ps.number = 0;
    if (!run_test_jass(siu_jass)) return false;
    f->hero = siu_find(MAKEFOURCC('H','p','a','l'), 0, 0.0f);
    f->ally = siu_find(MAKEFOURCC('h','f','o','o'), 0, 32.0f);
    f->far = siu_find(MAKEFOURCC('h','f','o','o'), 0, 400.0f);
    f->foe = siu_find(MAKEFOURCC('h','f','o','o'), 1, -64.0f);
    f->potion = siu_carried(f->hero, MAKEFOURCC('I','0','h','p'));
    f->salve = siu_carried(f->hero, MAKEFOURCC('I','0','s','v'));
    f->flare = siu_carried(f->hero, MAKEFOURCC('I','0','f','g'));
    /* the fixture's UnitBalance has no targType column: the footmen are ground units as in 1.29.2; the salve's
     * cast refuses a unit at full life, so they are hurt */
    for (edict_t **u = &f->ally; u <= &f->foe; u++)
        if (*u) (*u)->targtype = TARG_GROUND, G_SetHealth(*u, (*u)->health.max_value * 0.5f);
    return f->hero && f->ally && f->far && f->foe && f->potion && f->salve && f->flare;
}

static void siu_restore(siuFix_t *f) {
    reset_entities();
    G_SetSLKRows("ItemData", f->old_items);
    G_SetSLKRows("AbilityData", f->old_abil);
    free_slk_rows(f->items);
    free_slk_rows(f->abil);
}

static bool siu_call(cstring_t fn) {
    jass_callbyname(level.vm, fn, false);
    if (!jass_rterror_pending(level.vm)) return true;
    fprintf(stderr, "JASS test error: %s\n", jass_rterror_message(level.vm));
    return false;
}

/* UnitUseItem drinks the potion as the slot's click does: the charge is gone and the row's life is restored. It
 * refuses an item the unit does not carry and an item with nothing to use. Items that need a target are not used,
 * yet 1.29.2 answers true for them (#1525, tools/parity/probes/unit-use-item-salve.j); this answered false. */
TEST(wc3_script_item_use, unit_use_item_drinks_a_healing_potion) {
    siuFix_t f;
    T_ASSERT(siu_install(&f));
    if (f.hero) {
        f.hero->health.max_value = SIU_LIFE;
        f.hero->health.value = SIU_HURT;
        T_ASSERT(siu_call("use_potion"));
        T_ASSERT(siu_carried(f.hero, MAKEFOURCC('I','0','h','p')) == NULL);
        T_FEQ(f.hero->health.value, (float)(SIU_HURT + SIU_HEAL), 0.001f);
        T_EQ(G_ItemCharges(f.salve), 3);
        T_EQ(G_ItemCharges(f.flare), 3);
    }
    siu_restore(&f);
}

/* UnitUseItemTarget casts the salve on a friendly unit in range at once and refuses an enemy, which the row's
 * targets exclude, without spending a charge. */
TEST(wc3_script_item_use, unit_use_item_target_checks_the_target) {
    siuFix_t f;
    T_ASSERT(siu_install(&f));
    if (f.hero) {
        T_ASSERT(siu_call("salve_on_foe"));
        T_EQ(G_ItemCharges(f.salve), 3);
        T_NULL(unit_findstatus(f.foe, MAKEFOURCC('B','I','r','g')));
        T_ASSERT(siu_call("salve_on_ally"));
        T_EQ(G_ItemCharges(f.salve), 2);
        T_NOT_NULL(unit_findstatus(f.ally, MAKEFOURCC('B','I','r','g')));
        T_ASSERT(siu_carried(f.hero, MAKEFOURCC('I','0','h','p')) == f.potion);
    }
    siu_restore(&f);
}

/* A target out of range is an accepted order: the hero walks to it and uses the charge on arrival. */
TEST(wc3_script_item_use, unit_use_item_target_walks_into_range) {
    siuFix_t f;
    uint32_t frames = 0;
    T_ASSERT(siu_install(&f));
    if (f.hero) {
        T_ASSERT(siu_call("salve_on_far_ally"));
        T_EQ(G_ItemCharges(f.salve), 3);
        while (frames++ < 100 && G_ItemCharges(f.salve) == 3) {
            level.time += FRAMETIME;
            G_RunEntities();
        }
        T_EQ(G_ItemCharges(f.salve), 2);
        T_ASSERT(f.hero->s.origin2.x > 200.0f);
        T_NOT_NULL(unit_findstatus(f.far, MAKEFOURCC('B','I','r','g')));
    }
    siu_restore(&f);
}

/* UnitUseItemPoint (which Blizzard.j's UnitUseItemPointLoc calls) fires the flare gun at the point; items that take
 * a unit or nothing are refused at a point. 1.29.2 answers false either way (#1525,
 * tools/parity/probes/unit-use-item-more.j); this answered true for the flare gun. */
TEST(wc3_script_item_use, unit_use_item_point_fires_at_the_point) {
    siuFix_t f;
    T_ASSERT(siu_install(&f));
    if (f.hero) {
        T_ASSERT(siu_call("flare_at_point"));
        T_EQ(G_ItemCharges(f.flare), 2);
        T_EQ(G_ItemCharges(f.salve), 3);
        T_ASSERT(siu_carried(f.hero, MAKEFOURCC('I','0','h','p')) == f.potion);
        bool flared = false;
        FILTER_EDICTS(thinker, thinker->inuse && thinker->owner == f.hero &&
                      thinker->class_id == MAKEFOURCC('A','I','f','a')) {
            flared = thinker->s.origin2.x == 128.0f && thinker->s.origin2.y == 128.0f;
        }
        T_ASSERT(flared);
    }
    siu_restore(&f);
}

#endif
