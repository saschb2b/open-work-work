#ifdef BZ_TESTS
/* #3267: a change of a unit's type takes what a script gave it, unless UnitMakeAbilityPermanent named it, and forgets
 * what a script took from it. 1.29.2 did so with every morph, both ways, and with a building's upgrade, and issued the
 * off order of a Defend or an Immolation that went this way: twice for a unit, reading level 0 and the new type, before
 * the morph's FINISH; for a building once as the upgrade begins, reading 1, and once at its end, reading 0, before
 * UPGRADE_FINISH (tools/parity/probes/morph-abilities.j, morph-abilities2.j, morph-own-ability.j). Ours kept both lists
 * for good. Each order appends its letter, Defend's level and "n" when the unit reads its new type.
 * See docs/games/warcraft-3/form-abilities.md#what-a-script-gave-or-took. */
#include "t_utils.h"

void free_slk_rows(slkTestData_t *rows);

#define FAB_PEASANT MAKEFOURCC('h','p','e','a')
#define FAB_PEON MAKEFOURCC('o','p','e','o')
#define FAB_PALADIN MAKEFOURCC('H','p','a','l')
#define FAB_KEEP MAKEFOURCC('h','k','e','e')
#define FAB_AVUL MAKEFOURCC('A','v','u','l')

typedef struct {
    slkTestData_t *rows, *old;
} fabFix_t;

static cstring_t const fab_script =
    "globals\n"
    "  unit u = null\n"
    "  string seen = \"\"\n"
    "endglobals\n"
    "function fab_note takes string s returns nothing\n"
    "  set s = s + I2S(GetUnitAbilityLevel(GetTriggerUnit(), 'Adef'))\n"
    "  if GetUnitTypeId(GetTriggerUnit()) == 'opeo' or GetUnitTypeId(GetTriggerUnit()) == 'hkee' then\n"
    "    set s = s + \"n\"\n"
    "  endif\n"
    "  set seen = seen + s + \" \"\n"
    "endfunction\n"
    "function fab_order takes nothing returns nothing\n"
    "  local integer id = GetIssuedOrderId()\n"
    "  if id == 852056 then\n"
    "    call fab_note(\"U\")\n"
    "  elseif id == 'hkee' then\n"
    "    call fab_note(\"K\")\n"
    "  else\n"
    "    call fab_note(I2S(id))\n"
    "  endif\n"
    "endfunction\n"
    "function fab_start takes nothing returns nothing\n"
    "  call fab_note(\"B\")\n"
    "endfunction\n"
    "function fab_finish takes nothing returns nothing\n"
    "  call fab_note(\"F\")\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    "  local trigger t = CreateTrigger()\n"
    "  call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)\n"
    "  call TriggerAddAction(t, function fab_order)\n"
    "  set t = CreateTrigger()\n"
    "  call TriggerRegisterPlayerUnitEvent(t, Player(0), ConvertPlayerUnitEvent(29), null)\n"
    "  call TriggerAddAction(t, function fab_start)\n"
    "  set t = CreateTrigger()\n"
    "  call TriggerRegisterPlayerUnitEvent(t, Player(0), ConvertPlayerUnitEvent(31), null)\n"
    "  call TriggerAddAction(t, function fab_finish)\n"
    "endfunction\n"
    "function fab_give takes nothing returns nothing\n"
    "  set u = CreateUnit(Player(0), 'hpea', 0.0, 0.0, 0.0)\n"
    "  call BJassAssert(UnitAddAbility(u, 'Adef'), \"given Defend\")\n"
    "  call BJassAssert(UnitAddAbility(u, 'AEim'), \"given Immolation\")\n"
    "  call BJassAssert(UnitMakeAbilityPermanent(u, true, 'AEim'), \"made permanent\")\n"
    "  call BJassAssert(UnitRemoveAbility(u, 'Arep'), \"Repair taken\")\n"
    "  call SetUnitInvulnerable(u, true)\n"
    "  call BJassAssert(GetUnitAbilityLevel(u, 'Avul') == 1, \"SetUnitInvulnerable gives Avul\")\n"
    "  set seen = \"\"\n"
    "endfunction\n"
    "function fab_as_peon takes nothing returns nothing\n"
    "  call BJassAssert(GetUnitAbilityLevel(u, 'Adef') == 0, \"Defend went\")\n"
    "  call BJassAssert(GetUnitAbilityLevel(u, 'AEim') == 1, \"the permanent one stayed\")\n"
    "  call BJassAssert(GetUnitAbilityLevel(u, 'Avul') == 0, \"Avul went\")\n"
    "  call BJassAssert(seen == \"U0n U0n \", \"seen \" + seen)\n"
    "endfunction\n"
    "function fab_as_peasant takes nothing returns nothing\n"
    "  call BJassAssert(GetUnitAbilityLevel(u, 'Arep') == 1, \"Repair is back\")\n"
    "  call BJassAssert(GetUnitAbilityLevel(u, 'AEim') == 1, \"the permanent one stayed again\")\n"
    "  call BJassAssert(UnitRemoveAbility(u, 'AEim'), \"it can still be taken\")\n"
    "endfunction\n"
    "function fab_give_avul takes nothing returns nothing\n"
    "  set u = CreateUnit(Player(0), 'hpea', 0.0, 0.0, 0.0)\n"
    "  call SetUnitInvulnerable(u, true)\n"
    "  call BJassAssert(UnitMakeAbilityPermanent(u, true, 'Avul'), \"made permanent\")\n"
    "endfunction\n"
    "function fab_end_avul takes nothing returns nothing\n"
    "  call BJassAssert(GetUnitAbilityLevel(u, 'Avul') == 1, \"a permanent Avul stays\")\n"
    "  call SetUnitInvulnerable(u, false)\n"
    "  call BJassAssert(GetUnitAbilityLevel(u, 'Avul') == 0, \"SetUnitInvulnerable takes it\")\n"
    "endfunction\n"
    "function fab_give_hero takes nothing returns nothing\n"
    "  set u = CreateUnit(Player(0), 'Hpal', 0.0, 0.0, 0.0)\n"
    "  call BJassAssert(UnitAddAbility(u, 'AHds'), \"given a Hero skill\")\n"
    "  call BJassAssert(UnitAddAbility(u, 'Adef'), \"given Defend\")\n"
    "endfunction\n"
    "function fab_end_hero takes nothing returns nothing\n"
    "  call BJassAssert(GetUnitAbilityLevel(u, 'AHds') == 1, \"a Hero keeps a Hero skill\")\n"
    "  call BJassAssert(GetUnitAbilityLevel(u, 'Adef') == 0, \"but no other\")\n"
    "endfunction\n"
    "function fab_order_keep takes nothing returns nothing\n"
    "  set seen = \"\"\n"
    "  call BJassAssert(IssueImmediateOrderById(u, 'hkee'), \"upgrade\")\n"
    "endfunction\n"
    "function fab_begun takes nothing returns nothing\n"
    "  call BJassAssert(seen == \"K1 U1 B1 \", \"seen \" + seen)\n"
    "endfunction\n"
    "function fab_done takes nothing returns nothing\n"
    "  call BJassAssert(seen == \"K1 U1 B1 U0n F0n \", \"seen \" + seen)\n"
    "  call BJassAssert(GetUnitAbilityLevel(u, 'Abds') == 0, \"an upgrade gives nothing back\")\n"
    "endfunction\n"
    "function fab_hall takes nothing returns nothing\n"
    "  set u = CreateUnit(Player(0), 'htow', 0.0, 0.0, 0.0)\n"
    "  call BJassAssert(UnitAddAbility(u, 'Adef'), \"given Defend\")\n"
    "  call BJassAssert(UnitRemoveAbility(u, 'Abds'), \"Abds taken\")\n"
    "endfunction\n";

static void fab_call(cstring_t function) {
    jass_callbyname(level.vm, function, false);
    T_STREQ(jass_rterror_pending(level.vm) ? jass_rterror_message(level.vm) : "", "");
}

static edict_t *fab_unit(uint32_t type) {
    FOR_LOOP(i, globals.num_edicts) if (g_edicts[i].inuse && g_edicts[i].class_id == type) return g_edicts + i;
    return NULL;
}

/* The script runs and `give` makes the unit, which comes back. */
static edict_t *fab_setup(fabFix_t *fix, cstring_t give, uint32_t type) {
    reset_entities();
    setup_test_world();
    game.clients[0].ps.number = 0;
    currentplayer = NULL;
    memset(game.clients[0].tech, 0, sizeof(game.clients[0].tech));
    fix->rows = parse_slk_string(
        "ID;PWXL;N;E\nB;X4;Y6;D0\nC;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"hero\"\n"
        "C;X1;Y2;K\"Adef\"\nC;X2;K\"Adef\"\nC;X3;K1\nC;X1;Y3;K\"AEim\"\nC;X2;K\"AEim\"\nC;X3;K1\n"
        "C;X1;Y4;K\"Avul\"\nC;X2;K\"Avul\"\nC;X3;K1\nC;X1;Y5;K\"AHds\"\nC;X2;K\"AHds\"\nC;X3;K3\nC;X4;K1\n"
        "C;X1;Y6;K\"Abds\"\nC;X2;K\"Abds\"\nC;X3;K1\nE\n");
    fix->old = G_SetSLKRows("AbilityData", fix->rows);
    T_ASSERT(G_TestPushAbilityConfig("[Adef]\nOrder=defend\nUnorder=undefend\n"
                                     "[AEim]\nOrder=immolation\nUnorder=unimmolation\n"));
    level.started = level.scriptsStarted = true;
    T_ASSERT(run_test_jass(fab_script));
    fab_call(give);
    edict_t *unit = fab_unit(type);
    T_NOT_NULL(unit);
    return unit;
}

static void fab_done(fabFix_t *fix) {
    G_TestPopAbilityConfig();
    G_SetSLKRows("AbilityData", fix->old);
    free_slk_rows(fix->rows);
    memset(game.clients[0].tech, 0, sizeof(game.clients[0].tech));
    reset_entities();
}

static void fab_frame(void) {
    level.time += FRAMETIME;
    globals.RunFrame();
}

TEST(wc3_form_abilities, a_change_of_type_takes_what_a_script_gave_and_forgets_what_it_took) {
    fabFix_t fix;
    edict_t *unit = fab_setup(&fix, "fab_give", FAB_PEASANT);
    T_ASSERT(unit && G_UnitHasFlag(unit, UNIT_FLAG_INVULNERABLE));
    T_ASSERT(unit && G_TransformUnitType(unit, FAB_PEON));
    T_ASSERT(unit && !G_UnitHasFlag(unit, UNIT_FLAG_INVULNERABLE));
    G_RunEventsNow();
    fab_call("fab_as_peon");
    T_ASSERT(unit && G_TransformUnitType(unit, FAB_PEASANT));
    fab_call("fab_as_peasant");
    fab_done(&fix);
}

TEST(wc3_form_abilities, a_permanent_avul_stays_and_the_native_takes_it) {
    fabFix_t fix;
    edict_t *unit = fab_setup(&fix, "fab_give_avul", FAB_PEASANT);
    T_ASSERT(unit && G_TransformUnitType(unit, FAB_PEON) && G_UnitHasFlag(unit, UNIT_FLAG_INVULNERABLE));
    fab_call("fab_end_avul");
    T_ASSERT(unit && !G_UnitHasFlag(unit, UNIT_FLAG_INVULNERABLE));
    fab_done(&fix);
}

TEST(wc3_form_abilities, a_hero_keeps_a_hero_skill_it_was_given) {
    fabFix_t fix;
    edict_t *unit = fab_setup(&fix, "fab_give_hero", FAB_PALADIN);
    T_ASSERT(unit && G_UnitIsHero(unit) && G_TransformUnitType(unit, FAB_PALADIN));
    fab_call("fab_end_hero");
    fab_done(&fix);
}

/* The creep's guard post is no script's: it stays where it was, and so does a switched off guard. */
TEST(wc3_form_abilities, the_guard_post_outlives_the_change) {
    fabFix_t fix;
    edict_t *unit = fab_setup(&fix, "fab_give", FAB_PEASANT);
    unit->orders->creep_guard_origin = (vec2_t){ 64.0f, -32.0f };
    unit->orders->creep_guard_enabled = false;
    unit->orders->creep_guard_return_retries = 3;
    T_ASSERT(G_TransformUnitType(unit, FAB_PEON));
    T_FEQ(unit->orders->creep_guard_origin.x, 64.0f, 0.001f);
    T_FEQ(unit->orders->creep_guard_origin.y, -32.0f, 0.001f);
    T_ASSERT(!unit->orders->creep_guard_enabled);
    T_EQ(unit->orders->creep_guard_return_retries, 3);
    fab_done(&fix);
}

/* Both halls list Abds, as 1.29.2's Scout Tower and Guard Tower do. */
TEST(wc3_form_abilities, a_buildings_upgrade_raises_it_as_it_begins_and_as_it_ends) {
    static UnitProfile_t const profile = { .upgrade = "hkee" };
    fabFix_t fix;
    slkTestData_t *lists = parse_slk_string(
        "ID;PWXL;N;E\nB;X2;Y3;D0\nC;X1;Y1;K\"unitAbilID\"\nC;X2;K\"abilList\"\n"
        "C;X1;Y2;K\"htow\"\nC;X2;K\"Abds\"\nC;X1;Y3;K\"hkee\"\nC;X2;K\"Abds\"\nE\n");
    slkTestData_t *old = G_SetSLKRows("UnitAbilities", lists);
    edict_t *hall = fab_setup(&fix, "fab_hall", MAKEFOURCC('h','t','o','w'));
    player_t *ps = &game.clients[0].ps;
    ps->stats[PLAYERSTATE_RESOURCE_GOLD] = ps->stats[PLAYERSTATE_RESOURCE_LUMBER] = 5000;
    ps->stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = 100;
    hall->data.UnitProfile = &profile;
    fab_call("fab_order_keep");
    fab_frame();
    fab_call("fab_begun");
    T_ASSERT(G_BuildingUpgradeActive(hall));
    if (G_GetResearch(hall)) G_GetResearch(hall)->progress = G_GetResearch(hall)->duration;
    FOR_LOOP(i, 3) fab_frame();
    T_EQ(hall->class_id, FAB_KEEP);
    fab_call("fab_done");
    fab_done(&fix);
    G_SetSLKRows("UnitAbilities", old);
    free_slk_rows(lists);
}
#endif
