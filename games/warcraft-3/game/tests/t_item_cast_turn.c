#ifdef BZ_TESTS

/* An item's use at a point turns its caster first, as a spell's cast does (#1563). 1.29.2, measured with
 * tools/parity/probes/item-use-order.j: a Paladin facing east fired a Flare Gun at a point 300 south 0.11 s after
 * UnitUseItemPoint, and one at a point ahead inside the call; its cast, effect and end came on one frame either way.
 * The engine fired the flare inside the call wherever the point lay: spell_cast_faces let every item cast face
 * anything. */

#include "../g_local.h"
#include "../skills/s_skills.h"
#include "jass/jass.h"
#include "shared/test.h"
#include "t_utils.h"

#define ICT_RATE 0.5f // turnRate; radians per retail 0.03 s update, the Paladin's in UnitData.slk
#define ICT_TOL 0.2042f // radians; 11.7 degrees, the cast facing a spell's cast waits for (spell-cast-phases.md)
#define ICT_FRAMES 3 // frames; the bound of the turn, above the one a 90 degree turn at ICT_RATE takes
#define ICT_CHARGES 3 // charges; the fixture Flare Gun's uses, one spent by each firing

void G_RunEntities(void);

/* The hero's six-slot inventory (AInv), a Flare Gun (AIfa) at a point and a healing potion (AIh1 of class AIhe),
 * t_item_slot_order.c's rows. */
static const char ict_ability_slk[] =
    "ID;PWXL;N;EBB;Y4;X11\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\nC;Y1;X4;K\"targs1\"\nC;Y1;X5;K\"Rng1\"\n"
    "C;Y1;X6;K\"Area1\"\nC;Y1;X7;K\"DataA1\"\nC;Y1;X8;K\"DataC1\"\nC;Y1;X9;K\"DataD1\"\nC;Y1;X10;K\"DataE1\"\n"
    "C;Y1;X11;K\"Dur1\"\n"
    "C;Y2;X1;K\"AInv\"\nC;Y2;X2;K\"AInv\"\nC;Y2;X3;K1\nC;Y2;X4;K\"_\"\nC;Y2;X7;K6\nC;Y2;X8;K1\nC;Y2;X9;K1\n"
    "C;Y2;X10;K1\n"
    "C;Y3;X1;K\"AIfa\"\nC;Y3;X2;K\"AIfa\"\nC;Y3;X3;K1\nC;Y3;X6;K100\nC;Y3;X11;K20\n"
    "C;Y4;X1;K\"AIh1\"\nC;Y4;X2;K\"AIhe\"\nC;Y4;X3;K1\nC;Y4;X4;K\"_\"\nC;Y4;X7;K180\nE\n";
static const char ict_item_slk[] =
    "ID;PWXL;N;EBB;Y3;X6\n"
    "C;Y1;X1;K\"itemID\"\nC;Y1;X2;K\"file\"\nC;Y1;X3;K\"abilList\"\nC;Y1;X4;K\"uses\"\nC;Y1;X5;K\"usable\"\n"
    "C;Y1;X6;K\"perishable\"\n"
    "C;Y2;X1;K\"I0fg\"\nC;Y2;X2;K\"item.mdl\"\nC;Y2;X3;K\"AIfa\"\nC;Y2;X4;K3\nC;Y2;X5;K1\nC;Y2;X6;K1\n"
    "C;Y3;X1;K\"I0hp\"\nC;Y3;X2;K\"item.mdl\"\nC;Y3;X3;K\"AIh1\"\nC;Y3;X4;K1\nC;Y3;X5;K1\nC;Y3;X6;K1\nE\n";

/* A Paladin at the origin facing east carries the Flare Gun in slot 1 and the potion in slot 2. */
static cstring_t const ict_jass =
    "globals\n"
    "  unit hero = null\n"
    "  item flare = null\n"
    "  item potion = null\n"
    "endglobals\n"
    "function main takes nothing returns nothing\n"
    "  set hero = CreateUnit(Player(0), 'Hpal', 0.0, 0.0, 0.0)\n"
    "  set flare = CreateItem('I0fg', 0.0, 0.0)\n"
    "  call BJassAssert(UnitAddItem(hero, flare), \"the hero did not take the flare gun\")\n"
    "  set potion = CreateItem('I0hp', 0.0, 0.0)\n"
    "  call BJassAssert(UnitAddItem(hero, potion), \"the hero did not take the potion\")\n"
    "endfunction\n"
    "function drink takes nothing returns nothing\n"
    "  call BJassAssert(UnitUseItem(hero, potion), \"the potion was not drunk\")\n"
    "endfunction\n"
    "function flare_south takes nothing returns nothing\n"
    "  call UnitUseItemPoint(hero, flare, 0.0, -300.0)\n"
    "endfunction\n"
    "function flare_east takes nothing returns nothing\n"
    "  call UnitUseItemPoint(hero, flare, 300.0, 0.0)\n"
    "endfunction\n";

typedef struct { slkTestData_t *abil, *items, *old_abil, *old_items; UnitData_t data; edict_t *hero, *flare; } ictFix_t;

static bool ict_install(ictFix_t *f) {
    memset(f, 0, sizeof(*f));
    reset_entities();
    setup_test_world();
    memset(level.alliances, 0, sizeof(level.alliances));
    level.time = 5000;
    f->abil = parse_slk_string(ict_ability_slk);
    f->items = parse_slk_string(ict_item_slk);
    f->old_abil = G_SetSLKRows("AbilityData", f->abil);
    f->old_items = G_SetSLKRows("ItemData", f->items);
    g_edicts[0].client->ps.number = 0;
    if (!run_test_jass(ict_jass)) return false;
    FOR_LOOP(i, globals.num_edicts)
        if (g_edicts[i].inuse && g_edicts[i].class_id == MAKEFOURCC('H','p','a','l')) f->hero = &g_edicts[i];
    if (!f->hero || !f->hero->data.UnitData) return false;
    f->data = *f->hero->data.UnitData;
    f->data.turnRate = ICT_RATE;
    f->hero->data.UnitData = &f->data;
    f->hero->unitinfo.TurnSpeed = ICT_RATE; /* what spawn takes from the row */
    f->hero->facing = 0.0f;
    f->hero->health.value = f->hero->health.max_value * 0.5f; /* a potion is refused at full life */
    f->flare = G_InventoryItem(f->hero, 0);
    return f->flare && G_ItemCharges(f->flare) == ICT_CHARGES && G_InventoryItem(f->hero, 1);
}

static void ict_restore(ictFix_t *f) {
    reset_entities();
    G_SetSLKRows("ItemData", f->old_items);
    G_SetSLKRows("AbilityData", f->old_abil);
    free_slk_rows(f->items);
    free_slk_rows(f->abil);
}

static bool ict_call(cstring_t fn) {
    jass_callbyname(level.vm, fn, false);
    if (jass_rterror_pending(level.vm)) {
        fprintf(stderr, "JASS test error: %s\n", jass_rterror_message(level.vm));
        return false;
    }
    G_RunEventsNow();
    return true;
}

/* Frames until the flare is fired (a charge spent), or ICT_FRAMES + 1 when it never is. */
static uint32_t ict_fire_frame(edict_t *flare) {
    FOR_LOOP(i, ICT_FRAMES) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
        if (G_ItemCharges(flare) < ICT_CHARGES) return i + 1;
    }
    return ICT_FRAMES + 1;
}

/* A point 90 degrees off: the Paladin turns first, from the frame after the order, and fires on the frame its facing
 * comes within 11.7 degrees. */
TEST(wc3_item_cast_turn, a_flare_to_the_side_turns_first) {
    ictFix_t f;
    T_ASSERT(ict_install(&f));
    if (f.flare) {
        T_ASSERT(ict_call("flare_south"));
        T_EQ(ICT_CHARGES, G_ItemCharges(f.flare)); /* not inside the call */
        G_RunEntities(); /* the rest of the order's frame, as when a timer's script ordered it: no turn yet */
        T_EQ(ICT_CHARGES, G_ItemCharges(f.flare));
        T_ASSERT(f.hero->facing == 0.0f);
        T_EQ(1, ict_fire_frame(f.flare));
        T_ASSERT(cosf(f.hero->facing + (float)M_PI_2) >= cosf(ICT_TOL));
    }
    ict_restore(&f);
}

/* A point ahead: the Paladin already faces it and fires inside the call, as before. */
TEST(wc3_item_cast_turn, a_flare_ahead_fires_at_once) {
    ictFix_t f;
    T_ASSERT(ict_install(&f));
    if (f.flare) {
        T_ASSERT(ict_call("flare_east"));
        T_EQ(ICT_CHARGES - 1, G_ItemCharges(f.flare));
    }
    ict_restore(&f);
}

/* A potion takes no target, so nothing to turn to: it is drunk inside the call whichever way the hero faces
 * (item-use-order.j: 1.29.2's order read 0 at once). */
TEST(wc3_item_cast_turn, a_potion_is_drunk_at_once) {
    ictFix_t f;
    T_ASSERT(ict_install(&f));
    if (f.flare) {
        float const life = f.hero->health.value;
        f.hero->facing = (float)M_PI;
        T_ASSERT(ict_call("drink"));
        T_NULL(G_InventoryItem(f.hero, 1));
        T_ASSERT(f.hero->health.value > life);
    }
    ict_restore(&f);
}

#endif
