#ifdef BZ_TESTS
/*
 * t_widget_death_events.c - TriggerRegisterDeathEvent, and how a tree ends (docs/games/warcraft-3/widget-death-events.md).
 * 1.29.2 has an event of its own for a widget's death, id 89: it names the widget alone, no dying unit and no killer,
 * and comes before the unit's two events. Ours took EVENT_UNIT_DEATH for it. A tree's came after the script that ended
 * the tree had gone on, and none came for a tree or a unit that a script removed. The probes are widget-death-event.j,
 * tree-death-more.j, death-ways.j and remove-unit-events.j in tools/parity/probes/.
 */
#include "t_utils.h"
#include "../g_save.h"

/* An event in the log: its id, then T or F for a trigger unit, a dying unit, a tree and a killer. */
#define WDE_SCRIPT                                                                                                       \
    "globals\n  string log = \"\"\n  unit foot = null\n  unit killer = null\n  item it = null\n"                         \
    "  destructable tree = null\n  trigger heard = null\n  integer depth = 0\nendglobals\n"                             \
    "function B takes boolean b returns string\n  if b then\n    return \"T\"\n  endif\n  return \"F\"\nendfunction\n"    \
    "function Note takes nothing returns nothing\n"                                                                      \
    "  set log = log + I2S(GetHandleId(GetTriggerEventId())) + B(GetTriggerUnit() != null) + B(GetDyingUnit() != null)\n" \
    "  set log = log + B(GetTriggerDestructable() != null) + B(GetKillingUnit() != null) + \" \"\n"                      \
    "  call BJassAssert(GetTriggerWidget() != null, \"the event names its widget\")\n"                                   \
    "  call BJassAssert(GetWidgetLife(GetTriggerWidget()) == 0.0, \"which has no life left\")\n"                         \
    "endfunction\n"                                                                                                      \
    "function Is takes string want, string what returns nothing\n"                                                       \
    "  call BJassAssert(log == want, what + \" gave \" + log)\n  set log = \"\"\nendfunction\n"                          \
    "function Fresh takes nothing returns nothing\n"                                                                     \
    "  if heard != null then\n    call DestroyTrigger(heard)\n  endif\n  set heard = CreateTrigger()\n"                  \
    "  call TriggerAddAction(heard, function Note)\n  set log = \"\"\nendfunction\n"                                     \
    "function Foot takes nothing returns nothing\n"                                                                      \
    "  call Fresh()\n  set foot = CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 0.0)\n"                                        \
    "  call TriggerRegisterUnitEvent(heard, foot, EVENT_UNIT_DEATH)\n"                                                   \
    "  call TriggerRegisterPlayerUnitEvent(heard, Player(0), EVENT_PLAYER_UNIT_DEATH, null)\n"                           \
    "  call TriggerRegisterDeathEvent(heard, foot)\nendfunction\n"                                                       \
    "function Tree takes nothing returns nothing\n"                                                                      \
    "  call Fresh()\n  set tree = CreateDestructable('B0WD', 256.0, 256.0, 0.0, 1.0, 0)\n"                               \
    "  call TriggerRegisterDeathEvent(heard, tree)\nendfunction\n"                                                       \
    "function Life takes real life, real most, string what returns nothing\n"                                            \
    "  call BJassAssert(GetDestructableLife(tree) == life and GetDestructableMaxLife(tree) == most, what + \" gave \"\n" \
    "    + R2S(GetDestructableLife(tree)) + \" of \" + R2S(GetDestructableMaxLife(tree)))\nendfunction\n"

static bool wde_ok(cstring_t name) {
    if (!jass_rterror_pending(level.vm)) return true;
    fprintf(stderr, "t_widget_death_events %s: %s\n", name, jass_rterror_message(level.vm));
    jass_rterror_clear(level.vm);
    return false;
}

static bool wde_call(cstring_t function) {
    jass_callbyname(level.vm, function, false);
    return wde_ok(function);
}

static slkTestData_t *wde_trees, *wde_items, *wde_stock[2];

/* A test starts with a world of its own, a kind of tree with 50 life and an item with 75, which wde_end takes away. */
static bool wde_start(cstring_t script) {
    reset_test_state();
    setup_test_world();
    wde_trees = parse_slk_string(
        "ID;PWXL;N;E\n"
        "C;Y1;X1;K\"ID\"\nC;Y1;X2;K\"file\"\nC;Y1;X3;K\"targType\"\nC;Y1;X4;K\"HP\"\nC;Y1;X5;K\"radius\"\n"
        "C;Y2;X1;K\"B0WD\"\nC;Y2;X2;K\"Doodads\\Test\\Test\"\nC;Y2;X3;K\"debris\"\nC;Y2;X4;K50\nC;Y2;X5;K16\n"
        "E\n");
    wde_items = parse_slk_string(
        "ID;PWXL;N;E\n"
        "C;Y1;X1;K\"itemID\"\nC;Y1;X2;K\"file\"\nC;Y1;X3;K\"HP\"\nC;Y1;X4;K\"droppable\"\n"
        "C;Y2;X1;K\"ratf\"\nC;Y2;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\nC;Y2;X3;K75\nC;Y2;X4;K1\n"
        "E\n");
    wde_stock[0] = G_SetSLKRows("DestructableData", wde_trees);
    wde_stock[1] = G_SetSLKRows("ItemData", wde_items);
    return run_test_jass(script) && wde_ok("main");
}

static void wde_end(void) {
    reset_entities(); /* before its data goes */
    G_SetSLKRows("DestructableData", wde_stock[0]);
    G_SetSLKRows("ItemData", wde_stock[1]);
    free_slk_rows(wde_trees);
    free_slk_rows(wde_items);
}

static void wde_frames(uint32_t count) {
    level.started = level.scriptsStarted = true;
    FOR_LOOP(i, count) {
        level.time += FRAMETIME;
        globals.RunFrame();
    }
}

static edict_t *wde_find(uint32_t class_id) {
    FOR_LOOP(i, globals.num_edicts) if (g_edicts[i].inuse && g_edicts[i].class_id == class_id) return &g_edicts[i];
    return NULL;
}

/* death-ways.j: every way a unit dies gives 89, 20 and 53, whatever was registered first, and only the last two know
 * the killer. Ours gave 53, 53 and 20 for a blow and 20, 53 and 53 from a native, each with the killer. */
TEST(wc3_widget_death_events, a_units_widget_is_heard_first_and_names_no_killer) {
    T_ASSERT(wde_start(WDE_SCRIPT
        "function main takes nothing returns nothing\n"
        "  set killer = CreateUnit(Player(1), 'hfoo', 64.0, 0.0, 0.0)\n"
        "  call Foot()\n  call KillUnit(foot)\n  call Is(\"89TFFF 20TTFF 53TTFF \", \"KillUnit\")\n"
        "  call Foot()\n  call SetWidgetLife(foot, 0.0)\n  call Is(\"89TFFF 20TTFF 53TTFF \", \"SetWidgetLife\")\n"
        "  call Foot()\n  call SetUnitState(foot, UNIT_STATE_LIFE, 0.4)\n"
        "  call Is(\"89TFFF 20TTFF 53TTFF \", \"SetUnitState\")\n"
        "endfunction\n"));
    wde_end();
    T_ASSERT(wde_start(WDE_SCRIPT
        "function main takes nothing returns nothing\n"
        "  set killer = CreateUnit(Player(1), 'hfoo', 64.0, 0.0, 0.0)\n  call Foot()\n"
        "  call UnitDamageTarget(killer, foot, 9999.0, true, false, ATTACK_TYPE_CHAOS, DAMAGE_TYPE_UNIVERSAL, null)\n"
        "  call Is(\"89TFFF 20TTFT 53TTFT \", \"UnitDamageTarget\")\n"
        "endfunction\n"));
    wde_end();
}

/* So it is on the frame's pass, for what the simulation kills. */
TEST(wc3_widget_death_events, a_blow_gives_the_same_events) {
    T_ASSERT(wde_start(WDE_SCRIPT
        "function main takes nothing returns nothing\n  call Foot()\nendfunction\n"
        "function Verify takes nothing returns nothing\n  call Is(\"89TFFF 20TTFT 53TTFT \", \"a blow\")\nendfunction\n"));
    edict_t *foot = wde_find(MAKEFOURCC('h', 'f', 'o', 'o')), *killer = alloc_test_unit(MAKEFOURCC('h', 'f', 'o', 'o'), 64, 0);
    killer->s.player = 1;
    T_Damage(foot, killer, 9999);
    G_RunEvents();
    T_ASSERT(wde_call("Verify"));
    wde_end();
}

/* widget-death-event.j, tree-death-more.j and widget-death-limit.j: the triggers have run when the native returns, a
 * tree dies with less than 0.401 life, where a unit falls at 0.405, and one that stands again dies again. Ours queued
 * the death and asked for 0. */
TEST(wc3_widget_death_events, a_native_that_kills_a_tree_runs_its_triggers) {
    T_ASSERT(wde_start(WDE_SCRIPT
        "function main takes nothing returns nothing\n"
        "  call Tree()\n  call KillDestructable(tree)\n  call Is(\"89FFTF \", \"KillDestructable\")\n"
        "  call KillDestructable(tree)\n  call SetDestructableLife(tree, 0.0)\n  call Is(\"\", \"a dead tree\")\n"
        "  call DestructableRestoreLife(tree, 50.0, false)\n  call KillDestructable(tree)\n"
        "  call Is(\"89FFTF \", \"KillDestructable of a restored one\")\n"
        "  call Tree()\n  call SetDestructableLife(tree, 0.4011)\n  call Is(\"\", \"SetDestructableLife 0.4011\")\n"
        "  call SetDestructableLife(tree, 0.4009)\n  call Is(\"89FFTF \", \"SetDestructableLife 0.4009\")\n"
        "  call Tree()\n  call SetWidgetLife(tree, 0.4011)\n  call Is(\"\", \"SetWidgetLife 0.4011\")\n"
        "  call SetWidgetLife(tree, 0.4009)\n  call Is(\"89FFTF \", \"SetWidgetLife 0.4009\")\n"
        "  call Tree()\n  call SetDestructableInvulnerable(tree, true)\n  call KillDestructable(tree)\n"
        "  call Is(\"89FFTF \", \"KillDestructable of an invulnerable one\")\n"
        "  set killer = CreateUnit(Player(1), 'hfoo', 64.0, 0.0, 0.0)\n  call Tree()\n"
        "  call UnitDamageTarget(killer, tree, 49.5, true, false, ATTACK_TYPE_CHAOS, DAMAGE_TYPE_UNIVERSAL, null)\n"
        "  call Is(\"\", \"a hit that leaves half a point\")\n"
        "  call UnitDamageTarget(killer, tree, 0.2, true, false, ATTACK_TYPE_CHAOS, DAMAGE_TYPE_UNIVERSAL, null)\n"
        "  call Is(\"89FFTF \", \"a hit that leaves 0.3\")\n"
        "endfunction\n"));
    wde_end();
}

/* tree-max-life.j and tree-life-share.j: a new maximum is a whole number and a standing tree keeps its share of it, in
 * whole points and at least 1. Ours kept the fraction and the points. */
TEST(wc3_widget_death_events, a_new_maximum_keeps_the_share_of_a_trees_life) {
    T_ASSERT(wde_start(WDE_SCRIPT
        "function Most takes real life, real max, real want, real most returns nothing\n"
        "  call Tree()\n  call SetDestructableLife(tree, life)\n  call SetDestructableMaxLife(tree, max)\n"
        "  call Life(want, most, R2S(life) + \" of 50, then \" + R2S(max))\n  call Is(\"\", \"a new maximum\")\nendfunction\n"
        "function main takes nothing returns nothing\n"
        "  call Most(25.0, 20.0, 10.0, 20.0)\n  call SetDestructableMaxLife(tree, 200.0)\n  call Life(100.0, 200.0, \"then 200\")\n"
        "  call Most(10.0, 12.0, 2.0, 12.0)\n  call Most(12.0, 12.0, 3.0, 12.0)\n  call Most(3.0, 25.0, 2.0, 25.0)\n"
        "  call Most(30.5, 50.0, 30.5, 50.0)\n  call Most(30.5, 100.0, 61.0, 100.0)\n  call Most(49.7, 25.0, 25.0, 25.0)\n"
        "  call Most(50.0, 10.4, 10.0, 10.0)\n  call Most(50.0, 10.5, 11.0, 11.0)\n  call Most(50.0, 0.6, 1.0, 1.0)\n"
        "  call Most(1.0, 10.0, 1.0, 10.0)\n  call Most(0.5, 100.0, 1.0, 100.0)\n"
        "  call Tree()\n  call KillDestructable(tree)\n  call SetDestructableMaxLife(tree, 100.0)\n"
        "  call Life(0.0, 100.0, \"a dead tree's\")\n"
        "endfunction\n"));
    wde_end();
}

/* A maximum of 0 (0.3 is one) takes the life without a death, and neither a later maximum nor KillDestructable changes
 * that. Ours killed the tree with an event. */
TEST(wc3_widget_death_events, a_maximum_of_0_takes_a_trees_life_without_a_death) {
    T_ASSERT(wde_start(WDE_SCRIPT
        "function main takes nothing returns nothing\n"
        "  call Tree()\n  call SetDestructableMaxLife(tree, 0.0)\n  call Life(0.0, 0.0, \"0\")\n"
        "  call SetDestructableLife(tree, 10.0)\n  call DestructableRestoreLife(tree, 10.0, false)\n"
        "  call Life(0.0, 0.0, \"10 of 0\")\n"
        "  call SetDestructableMaxLife(tree, 100.0)\n  call Life(0.0, 100.0, \"100 after it\")\n"
        "  call KillDestructable(tree)\n  call Is(\"\", \"a maximum of 0\")\n"
        "  call Tree()\n  call SetDestructableMaxLife(tree, 0.3)\n  call Life(0.0, 0.0, \"0.3\")\n  call Is(\"\", \"0.3\")\n"
        "endfunction\n"));
    wde_end();
}

/* tree-restore.j and tree-life-share.j: DestructableRestoreLife raises a dead tree, with all its life for 0 and with
 * half a point for less, and leaves a standing one alone; the two life setters raise a dead one with any life. Ours left
 * it dead for 0 and less, set a standing one's life, and SetWidgetLife's tree lay dead with the life it was given. */
TEST(wc3_widget_death_events, a_dead_tree_stands_again_with_the_life_it_is_given) {
    T_ASSERT(wde_start(WDE_SCRIPT
        "function Dead takes nothing returns nothing\n  call Tree()\n  call KillDestructable(tree)\n  set log = \"\"\nendfunction\n"
        "function Dies takes real life, string what returns nothing\n"
        "  call Life(life, 50.0, what)\n  call KillDestructable(tree)\n  call Is(\"89FFTF \", what + \", then KillDestructable\")\n"
        "endfunction\n"
        "function Restore takes real life, real want returns nothing\n"
        "  call Dead()\n  call DestructableRestoreLife(tree, life, false)\n"
        "  call Dies(want, \"DestructableRestoreLife \" + R2S(life))\nendfunction\n"
        "function main takes nothing returns nothing\n"
        "  call Restore(0.0, 50.0)\n  call Restore(-5.0, 0.5)\n  call Restore(0.3, 0.5)\n  call Restore(0.41, 0.5)\n"
        "  call Restore(10.0, 10.0)\n  call Restore(70.0, 50.0)\n"
        "  call Tree()\n  call SetDestructableLife(tree, 25.0)\n  call DestructableRestoreLife(tree, 10.0, false)\n"
        "  call Life(25.0, 50.0, \"DestructableRestoreLife of a standing one\")\n"
        "  call Dead()\n  call SetDestructableLife(tree, 0.3)\n  call Dies(0.3, \"SetDestructableLife 0.3\")\n"
        "  call Dead()\n  call SetWidgetLife(tree, 30.0)\n  call Dies(30.0, \"SetWidgetLife 30\")\n"
        "endfunction\n"));
    wde_end();
}

/* Harvest, a mortar and Force of Nature name no killer either; their event waits for the frame's pass. */
TEST(wc3_widget_death_events, a_felled_tree_names_no_killer) {
    T_ASSERT(wde_start(WDE_SCRIPT
        "function main takes nothing returns nothing\n  call Tree()\nendfunction\n"
        "function Verify takes nothing returns nothing\n  call Is(\"89FFTF \", \"a felled tree\")\nendfunction\n"));
    edict_t *tree = wde_find(MAKEFOURCC('B', '0', 'W', 'D'));
    T_ASSERT(G_DestructableApplyDamage(tree, alloc_test_unit(MAKEFOURCC('h', 'f', 'o', 'o'), 64, 0), 50.0f));
    G_RunEvents();
    T_ASSERT(wde_call("Verify"));
    wde_end();
}

/* A tree that a script removes reports its death first, with the life it has. */
static cstring_t const wde_removal = WDE_SCRIPT
    "function Goes takes nothing returns nothing\n"
    "  set log = log + I2S(R2I(GetDestructableLife(GetTriggerDestructable()))) + \" \"\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    "  call Tree()\n  call TriggerClearActions(heard)\n  call TriggerAddAction(heard, function Goes)\n"
    "  call SetDestructableLife(tree, 20.0)\n  call RemoveDestructable(tree)\n  call Is(\"20 \", \"RemoveDestructable\")\n"
    "  call BJassAssert(GetDestructableLife(tree) == 0.0 and GetDestructableTypeId(tree) == 0, \"and the tree is gone\")\n"
    "  call RemoveDestructable(tree)\n  call Is(\"\", \"RemoveDestructable again\")\n"
    "  call Tree()\n  call TriggerClearActions(heard)\n  call TriggerAddAction(heard, function Goes)\n"
    "  call KillDestructable(tree)\n  call RemoveDestructable(tree)\n  call Is(\"0 0 \", \"a dead one's removal\")\n"
    "endfunction\n";

TEST(wc3_widget_death_events, a_removed_tree_reports_its_death) {
    T_ASSERT(wde_start(wde_removal));
    T_ASSERT(!wde_find(MAKEFOURCC('B', '0', 'W', 'D')));
    wde_end();
}

/* tree-removed-in-removal.j: the tree still stands in its event, so a trigger that removes it hears the next one. */
TEST(wc3_widget_death_events, a_trigger_that_removes_its_own_tree_hears_itself) {
    T_ASSERT(wde_start(WDE_SCRIPT
        "function Again takes nothing returns nothing\n"
        "  set depth = depth + 1\n  set log = log + \"i\" + I2S(R2I(GetDestructableLife(tree)))\n"
        "  if depth < 3 then\n    call RemoveDestructable(tree)\n  endif\n"
        "  set log = log + \"o\" + I2S(R2I(GetDestructableLife(tree)))\n  set depth = depth - 1\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  call Tree()\n  call TriggerClearActions(heard)\n  call TriggerAddAction(heard, function Again)\n"
        "  call RemoveDestructable(tree)\n  call Is(\"i50i50i50o50o0o0\", \"three levels\")\n"
        "endfunction\n"));
    wde_end();
}

/* Without an end of its own it never came back in 1.29.2. Ours stops at G_RunEventsNow's depth and the script goes on. */
TEST(wc3_widget_death_events, a_trigger_that_always_removes_its_tree_comes_back) {
    T_ASSERT(wde_start(WDE_SCRIPT
        "function Again takes nothing returns nothing\n"
        "  set depth = depth + 1\n  call RemoveDestructable(GetTriggerDestructable())\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  call Tree()\n  call TriggerClearActions(heard)\n  call TriggerAddAction(heard, function Again)\n"
        "  call KillDestructable(tree)\n  set log = \"back\"\n"
        "endfunction\n"
        "function Verify takes nothing returns nothing\n"
        "  call Is(\"back\", \"the script\")\n  call BJassAssert(depth > 1 and depth < 100, \"heard \" + I2S(depth) + \" times\")\n"
        "endfunction\n"));
    T_ASSERT(!wde_find(MAKEFOURCC('B', '0', 'W', 'D')));
    wde_frames(2);
    T_ASSERT(wde_call("Verify"));
    wde_end();
}

/* An item's death names the item alone: ours gave it as the trigger's and the dying unit and as a tree. It dies at a
 * tree's life, not at a unit's (widget-death-limit.j). */
TEST(wc3_widget_death_events, an_items_death_names_no_unit_and_no_tree) {
    T_ASSERT(wde_start(WDE_SCRIPT
        "function Thing takes nothing returns nothing\n"
        "  call Fresh()\n  set it = CreateItem('ratf', 64.0, 0.0)\n  call TriggerRegisterDeathEvent(heard, it)\nendfunction\n"
        "function main takes nothing returns nothing\n"
        "  call Thing()\n  call SetWidgetLife(it, 0.4011)\n  call Is(\"\", \"SetWidgetLife 0.4011\")\n"
        "  call SetWidgetLife(it, 0.4009)\n  call Is(\"89FFFF \", \"SetWidgetLife 0.4009\")\n"
        "  call Thing()\n  call RemoveItem(it)\n  call Is(\"89FFFF \", \"RemoveItem\")\n"
        "endfunction\n"));
    wde_end();
}

/* remove-unit-events.j: RemoveUnit ends the unit's life after the script and reports that as its widget's death, also
 * for one that lies dead already, but never as the unit's or its player's. */
TEST(wc3_widget_death_events, a_removed_unit_reports_its_widgets_death) {
    T_ASSERT(wde_start(WDE_SCRIPT
        "function main takes nothing returns nothing\n"
        "  call Foot()\n  call RemoveUnit(foot)\n  call RemoveUnit(foot)\n  call Is(\"\", \"RemoveUnit\")\nendfunction\n"
        "function Second takes nothing returns nothing\n"
        "  call Is(\"89TFFF \", \"the removal of a living one\")\n  call BJassAssert(GetUnitTypeId(foot) == 0, \"it is gone\")\n"
        "  call Foot()\n  call KillUnit(foot)\n  call Is(\"89TFFF 20TTFF 53TTFF \", \"its death\")\n"
        "  call RemoveUnit(foot)\n  call Is(\"\", \"RemoveUnit of a dead one\")\nendfunction\n"
        "function Third takes nothing returns nothing\n"
        "  call Is(\"89TFFF \", \"the removal of a dead one\")\n"
        "  call Foot()\n  call RemoveUnit(foot)\n  call KillUnit(foot)\n"
        "  call Is(\"89TFFF 20TTFF 53TTFF \", \"KillUnit after RemoveUnit\")\nendfunction\n"
        "function Fourth takes nothing returns nothing\n"
        "  call Is(\"\", \"the removal of one killed since\")\n  call BJassAssert(GetUnitTypeId(foot) == 0, \"gone too\")\n"
        "endfunction\n"));
    wde_frames(1);
    T_ASSERT(wde_call("Second"));
    wde_frames(1);
    T_ASSERT(wde_call("Third"));
    wde_frames(1);
    T_ASSERT(wde_call("Fourth"));
    wde_end();
}

/* remove-order.j and remove-own-events.j: the bag of a removed Hero follows its death, and a trigger on the Hero itself
 * hears it too. Of one that KillUnit killed in between nothing more comes. Ours told of the drops alone, with the Hero's
 * life in place, only to its player's trigger, and also after KillUnit. */
TEST(wc3_widget_death_events, a_removed_heros_items_leave_after_its_death) {
    T_ASSERT(wde_start(WDE_SCRIPT
        "function Goes takes nothing returns nothing\n"
        "  set log = log + I2S(GetHandleId(GetTriggerEventId())) + \":\" + I2S(R2I(GetWidgetLife(GetTriggerUnit()))) + \" \"\n"
        "endfunction\n"
        "function Hero takes nothing returns nothing\n"
        "  call Fresh()\n  set foot = CreateUnit(Player(0), 'Hpal', 0.0, 0.0, 0.0)\n"
        "  call TriggerRegisterUnitEvent(heard, foot, ConvertUnitEvent(85))\n"
        "  call TriggerRegisterPlayerUnitEvent(heard, Player(0), ConvertPlayerUnitEvent(48), null)\n"
        "  call TriggerRegisterDeathEvent(heard, foot)\n"
        "  call TriggerClearActions(heard)\n  call TriggerAddAction(heard, function Goes)\n"
        "  set it = CreateItem('ratf', 0.0, 0.0)\n  call BJassAssert(UnitAddItem(foot, it), \"the Hero carries it\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  call Hero()\n  call RemoveUnit(foot)\n  call Is(\"\", \"RemoveUnit\")\nendfunction\n"
        "function Second takes nothing returns nothing\n"
        "  call Is(\"89:0 48:0 85:0 \", \"the removal\")\n"
        "  call Hero()\n  call RemoveUnit(foot)\n  call KillUnit(foot)\n  call Is(\"89:0 \", \"KillUnit after RemoveUnit\")\n"
        "endfunction\n"
        "function Third takes nothing returns nothing\n"
        "  call Is(\"\", \"the removal of one killed since\")\n  call BJassAssert(GetItemTypeId(it) == 0, \"the item went too\")\n"
        "endfunction\n"));
    wde_frames(1);
    T_ASSERT(wde_call("Second"));
    wde_frames(1);
    T_ASSERT(wde_call("Third"));
    wde_end();
}

/* A registration keeps its kind in a saved game. */
TEST(wc3_widget_death_events, a_saved_registration_hears_the_tree) {
    cstring_t const path = Test_TempPath("wc3-widget-death.sav");
    static cstring_t const script = WDE_SCRIPT
        "function main takes nothing returns nothing\n"
        "  call Tree()\n  set foot = CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 0.0)\n"
        "  call TriggerRegisterDeathEvent(heard, foot)\nendfunction\n"
        "function Verify takes nothing returns nothing\n"
        "  call KillDestructable(tree)\n  call Is(\"89FFTF \", \"the tree\")\n"
        "  call KillUnit(foot)\n  call Is(\"89TFFF \", \"the unit\")\n"
        "endfunction\n";
    T_ASSERT(wde_start(script));
    T_ASSERT(WriteGame(path) && ReadGame(path));
    T_ASSERT(wde_call("Verify"));
    remove(path);
    wde_end();
}
#endif
