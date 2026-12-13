#ifdef BZ_TESTS
/*
 * t_entangled_mine_enum.c — GroupEnumUnitsInRange and GroupEnumUnitsInRect skip hidden units, as 1.29.2 does (issue
 * #769, tools/parity/probes/entangled-mine.j). In 1.29.2 a Gold Mine a Tree of Life entangles keeps its handle and
 * type, alive and hidden, and the range and rect enums round it list the Entangled Gold Mine but not it; a Footman
 * hidden with ShowUnit(false) is skipped the same way. GroupEnumUnitsOfPlayer still lists both. The enums listed
 * every live unit, hidden or not.
 */
#include "test.h"
#include "../g_local.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void setup_test_world(void);
void reset_entities(void);
bool run_test_jass(cstring_t src);

/* Counts what a group holds and how many of those are plain Gold Mines. */
#define EME_HEAD \
    "globals\n" \
    "  integer mines = 0\n" \
    "  integer all = 0\n" \
    "endglobals\n" \
    "function CountOne takes nothing returns nothing\n" \
    "  set all = all + 1\n" \
    "  if GetUnitTypeId(GetEnumUnit()) == 'ngol' then\n" \
    "    set mines = mines + 1\n" \
    "  endif\n" \
    "endfunction\n" \
    "function Look takes group g returns nothing\n" \
    "  set mines = 0\n" \
    "  set all = 0\n" \
    "  call ForGroup(g, function CountOne)\n" \
    "endfunction\n"

static UnitAbilities_t const eme_gold_mine = { .abilList = "Agld" };
static UnitAbilities_t const eme_entangled_mine = { .abilList = "Aenc,Aegm" };

/* The neutral Gold Mine at (832, 512) under player 0's Entangled Gold Mine: only the overlay is enumerated there. */
TEST(wc3_entangled_mine_enum, range_and_rect_skip_the_gold_mine_under_an_entangled_one) {
    edict_t *mine, *overlay;
    reset_entities();
    setup_test_world();
    mine = alloc_test_unit(MAKEFOURCC('n','g','o','l'), 832.0f, 512.0f);
    mine->s.player = PLAYER_NEUTRAL_PASSIVE, mine->data.UnitAbilities = &eme_gold_mine, mine->svflags |= SVF_MONSTER;
    overlay = alloc_test_unit(MAKEFOURCC('e','g','o','l'), 832.0f, 512.0f);
    overlay->s.player = 0, overlay->data.UnitAbilities = &eme_entangled_mine, overlay->svflags |= SVF_MONSTER;
    T_ASSERT(S_MineOverlayBind(overlay, mine));
    T_ASSERT(mine->s.renderfx & RF_HIDDEN);
    T_ASSERT(!M_IsDead(mine));
    T_ASSERT(run_test_jass(EME_HEAD
        "function main takes nothing returns nothing\n"
        "  local group g = CreateGroup()\n"
        "  call GroupEnumUnitsInRange(g, 832.0, 512.0, 900.0, null)\n"
        "  call Look(g)\n"
        "  call BJassAssert(mines == 0 and all == 1, \"InRange: the Entangled Gold Mine, not the mine under it\")\n"
        "  call GroupEnumUnitsInRect(g, Rect(0.0, 0.0, 1600.0, 1024.0), null)\n"
        "  call Look(g)\n"
        "  call BJassAssert(mines == 0 and all == 1, \"InRect: the Entangled Gold Mine, not the mine under it\")\n"
        "endfunction\n"));
    reset_entities();
}

/* ShowUnit(false) hides a Footman from the range and rect enums but not from its player's; ShowUnit(true) brings it
 * back. */
TEST(wc3_entangled_mine_enum, a_hidden_unit_is_only_in_its_players_enum) {
    reset_entities();
    setup_test_world();
    T_ASSERT(run_test_jass(EME_HEAD
        "function main takes nothing returns nothing\n"
        "  local group g = CreateGroup()\n"
        "  local unit u = CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 0.0)\n"
        "  local rect r = Rect(-100.0, -100.0, 100.0, 100.0)\n"
        "  call ShowUnit(u, false)\n"
        "  call GroupEnumUnitsInRange(g, 0.0, 0.0, 100.0, null)\n"
        "  call BJassAssert(not IsUnitInGroup(u, g), \"InRange skips a hidden unit\")\n"
        "  call GroupEnumUnitsInRangeOfLoc(g, Location(0.0, 0.0), 100.0, null)\n"
        "  call BJassAssert(not IsUnitInGroup(u, g), \"InRangeOfLoc skips a hidden unit\")\n"
        "  call GroupEnumUnitsInRect(g, r, null)\n"
        "  call BJassAssert(not IsUnitInGroup(u, g), \"InRect skips a hidden unit\")\n"
        "  call GroupEnumUnitsOfPlayer(g, Player(0), null)\n"
        "  call BJassAssert(IsUnitInGroup(u, g), \"OfPlayer lists a hidden unit\")\n"
        "  call ShowUnit(u, true)\n"
        "  call GroupEnumUnitsInRange(g, 0.0, 0.0, 100.0, null)\n"
        "  call BJassAssert(IsUnitInGroup(u, g), \"InRange lists it once shown\")\n"
        "  call GroupEnumUnitsInRect(g, r, null)\n"
        "  call BJassAssert(IsUnitInGroup(u, g), \"InRect lists it once shown\")\n"
        "endfunction\n"));
    reset_entities();
}
#endif
