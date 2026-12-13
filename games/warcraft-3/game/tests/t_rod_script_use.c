#ifdef BZ_TESTS

/* A script cannot use a Rod of Necromancy (#710). 1.29.2, measured with probe ims4.j (raise-dead.md, "Script
 * orders"): UnitUseItem of a Rod carried by a Paladin with a Footman corpse at 300 returned false and raised nothing,
 * as the unit spells that pick their own corpse refuse a script's order. The inventory click still raises. */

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

#define RSU_CHARGES 3 // uses; the fixture Rod's, 1.29.2's rnec
#define RSU_FRAMES 20 // frames; 2 s, past the rod's cast

/* AIrd as 1.29.2's AbilityData.slk has it (2 Skeleton Warriors for 65 s, 22 s cooldown) and AInv for the
 * inventory; I0rn a Rod of Necromancy with three uses. */
static const char rsu_ability_slk[] =
    "ID;PWXL;N;EBB;Y3;X12\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\nC;Y1;X4;K\"targs1\"\nC;Y1;X5;K\"Rng1\"\n"
    "C;Y1;X6;K\"Area1\"\nC;Y1;X7;K\"DataA1\"\nC;Y1;X8;K\"DataC1\"\nC;Y1;X9;K\"Dur1\"\nC;Y1;X10;K\"HeroDur1\"\n"
    "C;Y1;X11;K\"Cool1\"\nC;Y1;X12;K\"UnitID1\"\n"
    "C;Y2;X1;K\"AInv\"\nC;Y2;X2;K\"AInv\"\nC;Y2;X3;K1\nC;Y2;X4;K\"_\"\nC;Y2;X7;K6\nC;Y2;X8;K1\n"
    "C;Y3;X1;K\"AIrd\"\nC;Y3;X2;K\"AIrd\"\nC;Y3;X3;K1\nC;Y3;X4;K\"dead\"\nC;Y3;X5;K600\nC;Y3;X6;K900\n"
    "C;Y3;X7;K2\nC;Y3;X8;K\"uske\"\nC;Y3;X9;K65\nC;Y3;X10;K65\nC;Y3;X11;K22\nC;Y3;X12;K\"uske\"\nE\n";
static const char rsu_item_slk[] =
    "ID;PWXL;N;EBB;Y2;X6\n"
    "C;Y1;X1;K\"itemID\"\nC;Y1;X2;K\"file\"\nC;Y1;X3;K\"abilList\"\nC;Y1;X4;K\"uses\"\nC;Y1;X5;K\"usable\"\n"
    "C;Y1;X6;K\"perishable\"\n"
    "C;Y2;X1;K\"I0rn\"\nC;Y2;X2;K\"item.mdl\"\nC;Y2;X3;K\"AIrd\"\nC;Y2;X4;K3\nC;Y2;X5;K1\nC;Y2;X6;K1\nE\n";

/* A Paladin of player 0 carrying the Rod, and a Footman of player 0 killed 300 away: the corpse. */
static cstring_t const rsu_jass =
    "globals\n"
    "  unit hero = null\n"
    "  item rod = null\n"
    "endglobals\n"
    "function main takes nothing returns nothing\n"
    "  set hero = CreateUnit(Player(0), 'Hpal', 0.0, 0.0, 0.0)\n"
    "  set rod = CreateItem('I0rn', 0.0, 0.0)\n"
    "  call BJassAssert(UnitAddItem(hero, rod), \"the hero did not take the rod\")\n"
    "  call KillUnit(CreateUnit(Player(0), 'hfoo', 300.0, 0.0, 0.0))\n"
    "endfunction\n"
    "function use_rod takes nothing returns nothing\n"
    "  call BJassAssert(not UnitUseItem(hero, rod), \"a script used the Rod of Necromancy\")\n"
    "endfunction\n";

static UnitData_t const rsu_dead = { .deathType = 3 };
static UnitWeapons_t const rsu_reach = { .acquisitionRange = 500.0f };

typedef struct { slkTestData_t *abil, *items, *old_abil, *old_items; edict_t *hero, *rod; } rsuFix_t;

static bool rsu_install(rsuFix_t *f) {
    memset(f, 0, sizeof(*f));
    reset_entities();
    setup_test_world();
    memset(level.alliances, 0, sizeof(level.alliances));
    level.time = 5000;
    f->abil = parse_slk_string(rsu_ability_slk);
    f->items = parse_slk_string(rsu_item_slk);
    f->old_abil = G_SetSLKRows("AbilityData", f->abil);
    f->old_items = G_SetSLKRows("ItemData", f->items);
    g_edicts[0].client->ps.number = 0;
    if (!run_test_jass(rsu_jass)) return false;
    FOR_LOOP(i, globals.num_edicts) {
        edict_t *e = &g_edicts[i];
        if (e->inuse && e->class_id == MAKEFOURCC('H', 'p', 'a', 'l')) f->hero = e, e->data.UnitWeapons = &rsu_reach;
        /* the fixture's tables have no deathType or acquire column: the Footman leaves a raisable corpse and the
         * Paladin searches his 1.29.2 acquisition range for it (raise_dead_search_range) */
        if (e->inuse && e->class_id == MAKEFOURCC('h', 'f', 'o', 'o')) e->data.UnitData = &rsu_dead;
    }
    f->rod = f->hero ? G_InventoryItem(f->hero, 0) : NULL;
    return f->hero && f->rod;
}

static void rsu_restore(rsuFix_t *f) {
    reset_entities();
    G_SetSLKRows("ItemData", f->old_items);
    G_SetSLKRows("AbilityData", f->old_abil);
    free_slk_rows(f->items);
    free_slk_rows(f->abil);
}

/* The Skeleton Warriors the rod raised (the fixture has no life for them, so they do not stay). */
static uint32_t rsu_skeletons(void) {
    uint32_t count = 0;
    FOR_LOOP(i, globals.num_edicts)
        if (g_edicts[i].inuse && g_edicts[i].class_id == MAKEFOURCC('u', 's', 'k', 'e') &&
            g_edicts[i].summon_ability == MAKEFOURCC('A', 'I', 'r', 'd')) count++;
    return count;
}

static void rsu_run(void) {
    FOR_LOOP(i, RSU_FRAMES) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
    }
}

/* UnitUseItem returns false and leaves the charges and the corpse; the inventory click then raises. */
TEST(wc3_rod_script_use, script_cannot_use_a_rod_of_necromancy) {
    rsuFix_t f;
    cstring_t click[] = { "inventory", "0" };
    T_ASSERT(rsu_install(&f));
    if (f.hero) {
        jass_callbyname(level.vm, "use_rod", false);
        T_ASSERT(!jass_rterror_pending(level.vm));
        rsu_run();
        T_EQ(G_ItemCharges(f.rod), RSU_CHARGES);
        T_EQ(rsu_skeletons(), 0);
        G_SelectEntity(g_edicts[0].client, f.hero);
        G_ClientCommand(&g_edicts[0], 2, click);
        rsu_run();
        T_EQ(G_ItemCharges(f.rod), RSU_CHARGES - 1);
        T_EQ(rsu_skeletons(), 2);
    }
    rsu_restore(&f);
}

#endif
