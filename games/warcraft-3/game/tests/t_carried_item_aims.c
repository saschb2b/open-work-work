#ifdef BZ_TESTS

/* #2995: a carried item whose ability takes a point or a unit asks for it. 1.29.2 (tools/parity/probes/item-aims.j):
 * the Wand and the Staff of Negation use the Rune of Dispel Magic's ability, and only the rune goes off where it is
 * picked up. The wand went off around the Hero at the click and spent a charge. Custom items that carry a rune's
 * ability, or a copy of the Healing Salve's under an id of their own, did the same. */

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
    CIA_WAND, // slot; the negation wand (AIdi)
    CIA_LINK, // slot; a carried item with the Rune of Spirit Link's ability (Aspp)
    CIA_WARD, // slot; a carried item with the Rune of the Watcher's ability (APwt)
    CIA_SALVE, // slot; a custom salve (A0sv, code AIrg)
    CIA_SHIELD, // slot; a carried item with the Rune of Shielding's ability (ANse)
    CIA_POTION, // slot; an Anti-magic Potion (AIxs), the one that asked for a unit it does not take
    CIA_SLOTS,
    CIA_CHARGES = 3, // charges of each carried item
};

/* The 1.29.2 shape of the rows with an area of their own. A0sv is the Healing Salve's row under a map's id:
 * its code is the family's AIrg, and DataD 0 with a range means a unit. */
static char const cia_ability_slk[] =
    "ID;PWXL;N;EBB;Y8;X13\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\nC;Y1;X4;K\"targs1\"\nC;Y1;X5;K\"Rng1\"\n"
    "C;Y1;X6;K\"Area1\"\nC;Y1;X7;K\"DataA1\"\nC;Y1;X8;K\"DataB1\"\nC;Y1;X9;K\"DataC1\"\nC;Y1;X10;K\"DataD1\"\n"
    "C;Y1;X11;K\"Dur1\"\nC;Y1;X12;K\"HeroDur1\"\nC;Y1;X13;K\"BuffID1\"\n"
    "C;Y2;X1;K\"AInv\"\nC;Y2;X2;K\"AInv\"\nC;Y2;X3;K1\nC;Y2;X4;K\"_\"\nC;Y2;X7;K6\nC;Y2;X9;K1\nC;Y2;X10;K1\n"
    "C;Y3;X1;K\"AIdi\"\nC;Y3;X2;K\"AIdi\"\nC;Y3;X3;K1\nC;Y3;X4;K\"air,ground,ward,invu,vuln,tree\"\n"
    "C;Y3;X5;K500\nC;Y3;X6;K155\n"
    "C;Y4;X1;K\"Aspp\"\nC;Y4;X2;K\"Aspl\"\nC;Y4;X3;K1\nC;Y4;X4;K\"air,ground,friend,self,organic\"\n"
    "C;Y4;X5;K700\nC;Y4;X6;K700\nC;Y4;X7;K0.5\nC;Y4;X8;K4\nC;Y4;X11;K30\nC;Y4;X12;K30\nC;Y4;X13;K\"Bspl\"\n"
    "C;Y5;X1;K\"APwt\"\nC;Y5;X2;K\"Aeye\"\nC;Y5;X3;K1\nC;Y5;X4;K\"_\"\nC;Y5;X5;K500\n"
    "C;Y6;X1;K\"A0sv\"\nC;Y6;X2;K\"AIrg\"\nC;Y6;X3;K1\nC;Y6;X4;K\"air,ground,friend,self,organic\"\nC;Y6;X5;K500\n"
    "C;Y6;X7;K400\nC;Y6;X11;K45\nC;Y6;X12;K45\nC;Y6;X13;K\"BIrg\"\n"
    "C;Y7;X1;K\"ANse\"\nC;Y7;X2;K\"ANse\"\nC;Y7;X3;K1\nC;Y7;X4;K\"air,ground,friend,invu,vuln,self\"\nC;Y7;X6;K80\n"
    "C;Y7;X13;K\"BNss\"\n"
    "C;Y8;X1;K\"AIxs\"\nC;Y8;X2;K\"Aami\"\nC;Y8;X3;K1\nC;Y8;X4;K\"air,ground\"\nC;Y8;X11;K15\nC;Y8;X12;K15\n"
    "C;Y8;X13;K\"Bams,Bam2\"\nE\n";
static char const cia_item_slk[] =
    "ID;PWXL;N;EBB;Y8;X7\n"
    "C;Y1;X1;K\"itemID\"\nC;Y1;X2;K\"file\"\nC;Y1;X3;K\"abilList\"\nC;Y1;X4;K\"uses\"\nC;Y1;X5;K\"usable\"\n"
    "C;Y1;X6;K\"perishable\"\nC;Y1;X7;K\"powerup\"\n"
    "C;Y2;X1;K\"I0wn\"\nC;Y2;X2;K\"item.mdl\"\nC;Y2;X3;K\"AIdi\"\nC;Y2;X4;K3\nC;Y2;X5;K1\nC;Y2;X6;K1\nC;Y2;X7;K0\n"
    "C;Y3;X1;K\"I0lk\"\nC;Y3;X2;K\"item.mdl\"\nC;Y3;X3;K\"Aspp\"\nC;Y3;X4;K3\nC;Y3;X5;K1\nC;Y3;X6;K1\nC;Y3;X7;K0\n"
    "C;Y4;X1;K\"I0wd\"\nC;Y4;X2;K\"item.mdl\"\nC;Y4;X3;K\"APwt\"\nC;Y4;X4;K3\nC;Y4;X5;K1\nC;Y4;X6;K1\nC;Y4;X7;K0\n"
    "C;Y5;X1;K\"I0sv\"\nC;Y5;X2;K\"item.mdl\"\nC;Y5;X3;K\"A0sv\"\nC;Y5;X4;K3\nC;Y5;X5;K1\nC;Y5;X6;K1\nC;Y5;X7;K0\n"
    "C;Y6;X1;K\"I0rn\"\nC;Y6;X2;K\"item.mdl\"\nC;Y6;X3;K\"AIdi\"\nC;Y6;X4;K1\nC;Y6;X5;K1\nC;Y6;X6;K1\nC;Y6;X7;K1\n"
    "C;Y7;X1;K\"I0sh\"\nC;Y7;X2;K\"item.mdl\"\nC;Y7;X3;K\"ANse\"\nC;Y7;X4;K3\nC;Y7;X5;K1\nC;Y7;X6;K1\nC;Y7;X7;K0\n"
    "C;Y8;X1;K\"I0am\"\nC;Y8;X2;K\"item.mdl\"\nC;Y8;X3;K\"AIxs\"\nC;Y8;X4;K3\nC;Y8;X5;K1\nC;Y8;X6;K1\nC;Y8;X7;K0\nE\n";

/* The Hero carries the six items in order. An enemy stands beside it, another 400 east; a friend 100 south. */
static cstring_t const cia_jass =
    "globals\n"
    "  unit hero = null\n"
    "  unit foe = null\n"
    "  item wand = null\n"
    "  integer uses = 0\n"
    "endglobals\n"
    "function give takes integer id returns item\n"
    "  local item i = CreateItem(id, 0.0, 0.0)\n"
    "  call BJassAssert(UnitAddItem(hero, i), \"the hero did not take the item\")\n"
    "  return i\n"
    "endfunction\n"
    "function used takes nothing returns nothing\n"
    "  set uses = uses + 1\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    "  local trigger t = CreateTrigger()\n"
    "  set hero = CreateUnit(Player(0), 'Hpal', 0.0, 0.0, 0.0)\n"
    "  set foe = CreateUnit(Player(1), 'hfoo', 64.0, 0.0, 0.0)\n"
    "  call CreateUnit(Player(1), 'hfoo', 400.0, 0.0, 0.0)\n"
    "  call CreateUnit(Player(0), 'hfoo', 0.0, -100.0, 0.0)\n"
    "  set wand = give('I0wn')\n"
    "  call give('I0lk')\n"
    "  call give('I0wd')\n"
    "  call give('I0sv')\n"
    "  call give('I0sh')\n"
    "  call give('I0am')\n"
    "  call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_USE_ITEM, null)\n"
    "  call TriggerAddAction(t, function used)\n"
    "endfunction\n"
    "function no_use takes nothing returns nothing\n"
    "  call BJassAssert(uses == 0, \"the item was used\")\n"
    "endfunction\n"
    "function one_use takes nothing returns nothing\n"
    "  call BJassAssert(uses == 1, \"one use, got \" + I2S(uses))\n"
    "endfunction\n"
    "function script_none takes nothing returns nothing\n"
    "  call BJassAssert(UnitUseItem(hero, wand), \"1.29.2 answers true and leaves the wand unused\")\n"
    "endfunction\n"
    "function script_wrong_aim takes nothing returns nothing\n"
    "  call BJassAssert(not UnitUseItemTarget(hero, wand, foe), \"a point item was used on a unit\")\n"
    "endfunction\n"
    "function script_point takes nothing returns nothing\n"
    "  call UnitUseItemPoint(hero, wand, 400.0, 0.0)\n"
    "endfunction\n"
    "function take_rune takes nothing returns nothing\n"
    "  call UnitAddItem(hero, CreateItem('I0rn', 0.0, 0.0))\n"
    "endfunction\n";

typedef struct {
    slkTestData_t *abil, *items, *old_abil, *old_items;
    edict_t *clent, *hero, *beside, *distant, *friend, *carried[CIA_SLOTS];
} ciaFix_t;

static edict_t *cia_unit(uint32_t player, uint32_t class_id, float x) {
    FILTER_EDICTS(e, e->inuse && e->class_id == class_id && e->s.player == player && e->s.origin2.x == x) return e;
    return NULL;
}

/* Each enemy is slowed, so the area a dispel reached shows in which of them lost Bslo. */
static bool cia_install(ciaFix_t *f) {
    memset(f, 0, sizeof(*f));
    reset_entities();
    setup_test_world();
    memset(level.alliances, 0, sizeof(level.alliances));
    level.time = 5000;
    f->abil = parse_slk_string(cia_ability_slk);
    f->items = parse_slk_string(cia_item_slk);
    f->old_abil = G_SetSLKRows("AbilityData", f->abil);
    f->old_items = G_SetSLKRows("ItemData", f->items);
    f->clent = &g_edicts[0];
    f->clent->client->ps.number = 0;
    if (!run_test_jass(cia_jass)) return false;
    f->hero = cia_unit(0, MAKEFOURCC('H','p','a','l'), 0.0f);
    f->beside = cia_unit(1, MAKEFOURCC('h','f','o','o'), 64.0f);
    f->distant = cia_unit(1, MAKEFOURCC('h','f','o','o'), 400.0f);
    f->friend = cia_unit(0, MAKEFOURCC('h','f','o','o'), 0.0f);
    if (!f->hero || !f->beside || !f->distant || !f->friend) return false;
    for (edict_t **u = &f->hero; u <= &f->friend; u++) {
        (*u)->targtype = TARG_GROUND;
        (*u)->health.value = 400.0f, (*u)->health.max_value = 500.0f;
    }
    S_SpellApplyTimedStatus(f->beside, "Bslo", 1, 60.0f);
    S_SpellApplyTimedStatus(f->distant, "Bslo", 1, 60.0f);
    FOR_LOOP(slot, CIA_SLOTS)
        if (!(f->carried[slot] = G_InventoryItem(f->hero, slot))) return false;
    G_SelectEntity(f->clent->client, f->hero);
    return true;
}

static void cia_restore(ciaFix_t *f) {
    reset_entities();
    G_SetSLKRows("ItemData", f->old_items);
    G_SetSLKRows("AbilityData", f->old_abil);
    free_slk_rows(f->items);
    free_slk_rows(f->abil);
}

static bool cia_slowed(edict_t *unit) { return unit_findstatus(unit, MAKEFOURCC('B','s','l','o')) != NULL; }

static bool cia_call(cstring_t fn) {
    jass_callbyname(level.vm, fn, false);
    if (!jass_rterror_pending(level.vm)) return true;
    fprintf(stderr, "JASS test error: %s\n", jass_rterror_message(level.vm));
    return false;
}

static void cia_click_slot(ciaFix_t *f, uint32_t slot) {
    char number[8];
    snprintf(number, sizeof(number), "%u", (unsigned)slot);
    G_ClientCommand(f->clent, 2, (cstring_t[]){ "inventory", number });
}

static void cia_run(void) {
    FOR_LOOP(i, 30) {
        level.time += FRAMETIME;
        G_RunEntities();
        G_RunEvents();
    }
}

/* The click on the slot asks for a point and spends nothing; Escape leaves it so. */
TEST(wc3_carried_item_aims, wand_of_negation_asks_for_a_point) {
    ciaFix_t f;
    T_ASSERT(cia_install(&f));
    cia_click_slot(&f, CIA_WAND);
    T_ASSERT(S_SpellPointTargetMode(f.clent));
    T_EQ(G_ItemCharges(f.carried[CIA_WAND]), CIA_CHARGES);
    T_ASSERT(cia_slowed(f.beside));
    G_CancelTargetMode(f.clent);
    cia_run();
    T_ASSERT(!S_SpellPointTargetMode(f.clent));
    T_EQ(G_ItemCharges(f.carried[CIA_WAND]), CIA_CHARGES);
    T_ASSERT(cia_slowed(f.beside));
    T_ASSERT(cia_call("no_use"));
    cia_restore(&f);
}

/* The clicked point is dispelled, not the ground around the Hero, for one charge and one use event. */
TEST(wc3_carried_item_aims, wand_of_negation_dispels_the_clicked_point) {
    ciaFix_t f;
    T_ASSERT(cia_install(&f));
    cia_click_slot(&f, CIA_WAND);
    G_ClientCommand(f.clent, 3, (cstring_t[]){ "point", "400", "0" });
    cia_run();
    T_EQ(G_ItemCharges(f.carried[CIA_WAND]), CIA_CHARGES - 1);
    T_ASSERT(!cia_slowed(f.distant));
    T_ASSERT(cia_slowed(f.beside));
    T_ASSERT(cia_call("one_use"));
    cia_restore(&f);
}

/* A script's UnitUseItem answers true and uses nothing, on a unit it answers false, at a point the wand goes off. */
TEST(wc3_carried_item_aims, scripts_give_the_wand_its_point) {
    ciaFix_t f;
    T_ASSERT(cia_install(&f));
    T_ASSERT(cia_call("script_none"));
    T_ASSERT(cia_call("script_wrong_aim"));
    cia_run();
    T_EQ(G_ItemCharges(f.carried[CIA_WAND]), CIA_CHARGES);
    T_ASSERT(cia_slowed(f.beside));
    T_ASSERT(cia_call("script_point"));
    cia_run();
    T_EQ(G_ItemCharges(f.carried[CIA_WAND]), CIA_CHARGES - 1);
    T_ASSERT(!cia_slowed(f.distant));
    T_ASSERT(cia_slowed(f.beside));
    cia_restore(&f);
}

/* The rune keeps going off around the unit that takes it. */
TEST(wc3_carried_item_aims, rune_of_dispel_magic_goes_off_at_the_pickup) {
    ciaFix_t f;
    T_ASSERT(cia_install(&f));
    T_ASSERT(cia_call("take_rune"));
    T_ASSERT(!S_SpellPointTargetMode(f.clent));
    T_ASSERT(!cia_slowed(f.beside));
    T_ASSERT(cia_slowed(f.distant));
    cia_restore(&f);
}

/* The other runes whose ability takes an aim, carried: Spirit Link a unit, the Watcher's ward and Shielding a point.
 * The shield goes to the friends around that point, not around the Hero. */
TEST(wc3_carried_item_aims, carried_rune_abilities_ask_for_their_aim) {
    ciaFix_t f;
    T_ASSERT(cia_install(&f));
    cia_click_slot(&f, CIA_LINK);
    T_ASSERT(f.clent->client->menu.on_entity_selected != NULL);
    T_EQ(G_ItemCharges(f.carried[CIA_LINK]), CIA_CHARGES);
    G_CancelTargetMode(f.clent);
    cia_click_slot(&f, CIA_WARD);
    T_ASSERT(S_SpellPointTargetMode(f.clent));
    T_EQ(G_ItemCharges(f.carried[CIA_WARD]), CIA_CHARGES);
    G_CancelTargetMode(f.clent);
    cia_click_slot(&f, CIA_SHIELD);
    T_ASSERT(S_SpellPointTargetMode(f.clent));
    G_ClientCommand(f.clent, 3, (cstring_t[]){ "point", "0", "-100" });
    cia_run();
    T_EQ(G_ItemCharges(f.carried[CIA_SHIELD]), CIA_CHARGES - 1);
    T_NOT_NULL(unit_findstatus(f.friend, MAKEFOURCC('B','N','s','s')));
    T_NULL(unit_findstatus(f.hero, MAKEFOURCC('B','N','s','s')));
    cia_restore(&f);
}

/* A map's own copy of the Healing Salve heals the clicked friend, not the Hero. */
TEST(wc3_carried_item_aims, custom_salve_asks_for_a_unit) {
    ciaFix_t f;
    char number[16];
    T_ASSERT(cia_install(&f));
    cia_click_slot(&f, CIA_SALVE);
    T_ASSERT(f.clent->client->menu.on_entity_selected != NULL);
    T_EQ(G_ItemCharges(f.carried[CIA_SALVE]), CIA_CHARGES);
    snprintf(number, sizeof(number), "%u", (unsigned)f.friend->s.number);
    G_ClientCommand(f.clent, 2, (cstring_t[]){ "select", number });
    cia_run();
    T_EQ(G_ItemCharges(f.carried[CIA_SALVE]), CIA_CHARGES - 1);
    T_NOT_NULL(unit_findstatus(f.friend, MAKEFOURCC('B','I','r','g')));
    T_NULL(unit_findstatus(f.hero, MAKEFOURCC('B','I','r','g')));
    cia_restore(&f);
}

/* The other way round: 1.29.2 drinks the Anti-magic Potion at the click. It asked for a unit. */
TEST(wc3_carried_item_aims, anti_magic_potion_is_drunk_at_once) {
    ciaFix_t f;
    T_ASSERT(cia_install(&f));
    cia_click_slot(&f, CIA_POTION);
    T_ASSERT(!f.clent->client->menu.on_entity_selected);
    cia_run();
    T_EQ(G_ItemCharges(f.carried[CIA_POTION]), CIA_CHARGES - 1);
    T_ASSERT(S_UnitSpellImmune(f.hero));
    T_ASSERT(cia_call("one_use"));
    cia_restore(&f);
}

#endif
