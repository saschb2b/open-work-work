#ifdef BZ_TESTS
/*
 * t_cooldown_groups.c - whose cooldown a spell and an item wait for, and when a script ends one (#3345, #3346).
 *
 * 1.29.2 (tools/parity/probes/own-buff-recast.j): a Potion of Divinity, whose cooldownID is the Paladin's own Divine
 * Shield (AHds), leaves that spell ready, and the spell the potion. Ours kept both under the one code.
 * 1.29.2 (tools/parity/probes/cooldown-moment.j): UnitResetCooldown sets the time left to 0 and an order in the same
 * moment is still refused, one 0.01 s later taken. BlzEndUnitAbilityCooldown and taking the ability away and giving it
 * back free the spell at once. Ours freed it at once in the first case and not at all in the last.
 */
#include "t_utils.h"

#define CDG_SHIELD MAKEFOURCC('A','H','d','s')

/* 1.29.2's rows; the Paladin's shield lasts 1 s, so that it is over before the next is asked for. */
static char const cdg_rows[] =
    "ID;PWXL;N;E\nB;X10;Y5;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"targs1\"\nC;X5;K\"Dur1\"\nC;X6;K\"HeroDur1\"\n"
    "C;X7;K\"Cool1\"\nC;X8;K\"BuffID1\"\nC;X9;K\"DataA1\"\nC;X10;K\"DataC1\"\n"
    "C;X1;Y2;K\"AInv\"\nC;X2;K\"AInv\"\nC;X3;K1\nC;X9;K6\nC;X10;K1\n" /* six slots whose items may be used */
    "C;X1;Y3;K\"AHds\"\nC;X2;K\"AHds\"\nC;X3;K1\nC;X4;K\"invu,vuln\"\nC;X5;K1\nC;X6;K1\nC;X7;K35\nC;X8;K\"BHds\"\n"
    "C;X1;Y4;K\"AIdv\"\nC;X2;K\"AHds\"\nC;X3;K1\nC;X4;K\"vuln,invu\"\nC;X5;K1\nC;X6;K1\nC;X7;K60\nC;X8;K\"BHds\"\n"
    "C;X1;Y5;K\"AHtc\"\nC;X2;K\"AHtc\"\nC;X3;K1\nC;X4;K\"ground,enemy\"\nC;X7;K9\nC;X9;K10\n"
    "E\n";
static char const cdg_profile[] = "[AHds]\nOrder=divineshield\n[AHtc]\nOrder=thunderclap\n";
static ItemData_t const cdg_divinity = { .abilList = "AIdv", .cooldownID = "AHds", .uses = 2, .usable = true };

typedef struct { slkTestData_t *rows, *old; edict_t *hero, *potion[2]; } cdgWorld_t;

static void cdg_run(uint32_t frames) {
    FOR_LOOP(i, frames) level.time += FRAMETIME, level.framenum++, G_RunTimers(), G_RunEntities();
}

/* A Paladin of the first player that has learned Divine Shield and holds two Potions of Divinity of two charges. */
static cdgWorld_t cdg_begin(void) {
    static UnitAbilities_t const bag = { .abilList = "AInv" };
    cdgWorld_t w = { .rows = parse_slk_string(cdg_rows) };
    reset_entities(), setup_test_world(), level.time = 1000;
    w.old = G_SetSLKRows("AbilityData", w.rows);
    T_ASSERT(G_TestPushAbilityConfig(cdg_profile));
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    g_edicts[0].inuse = true, g_edicts[0].client = game.clients;
    game.clients[0].connected = true, game.clients[0].ps.number = 0;
    w.hero = alloc_test_unit(MAKEFOURCC('H','p','a','l'), 0, 0);
    w.hero->svflags |= SVF_MONSTER, w.hero->targtype = TARG_GROUND, w.hero->s.player = 0;
    w.hero->health.value = w.hero->health.max_value = 500, w.hero->mana.value = w.hero->mana.max_value = 500;
    w.hero->stand = unit_stand, w.hero->die = unit_die, w.hero->data.UnitAbilities = &bag;
    unit_stand(w.hero);
    w.hero->unit_state->ranks[0] = MAKE(heroability_t, .code = CDG_SHIELD, .level = 1);
    FOR_LOOP(i, 2) {
        w.potion[i] = alloc_test_unit(MAKEFOURCC('p','d','i','v'), 16, 0);
        w.potion[i]->targtype = TARG_ITEM, w.potion[i]->data.ItemData = &cdg_divinity;
        G_AddItem(w.potion[i])->in_world = true, G_GetItem(w.potion[i])->inventory_slot = -1;
        T_ASSERT(G_AddItemToSlot(w.hero, w.potion[i], i));
        G_GetItem(w.potion[i])->charges = 2;
    }
    G_SelectEntity(game.clients, w.hero);
    return w;
}

static void cdg_end(cdgWorld_t *w) {
    G_TestPopAbilityConfig();
    reset_entities();
    G_SetSLKRows("AbilityData", w->old), free_slk_rows(w->rows);
}

TEST(wc3_cooldown_groups, a_potion_leaves_the_spell_its_cooldown_is_named_after_ready) {
    cdgWorld_t w = cdg_begin();
    G_UseItem(w.hero, 0);
    T_EQ(G_GetItem(w.potion[0])->charges, 1);
    cdg_run(12);
    T_ASSERT(S_SpellCooldownReady(w.hero, CDG_SHIELD));
    T_ASSERT(S_CastNoTargetSpell(w.hero, CDG_SHIELD));
    cdg_end(&w);
}

TEST(wc3_cooldown_groups, the_spell_leaves_the_potion_ready) {
    cdgWorld_t w = cdg_begin();
    T_ASSERT(S_CastNoTargetSpell(w.hero, CDG_SHIELD));
    cdg_run(12);
    T_ASSERT(!S_SpellCooldownReady(w.hero, CDG_SHIELD));
    G_UseItem(w.hero, 0);
    T_EQ(G_GetItem(w.potion[0])->charges, 1);
    cdg_end(&w);
}

/* Two items of one cooldownID still wait for each other, and one that names a spell for it shows its own time. */
TEST(wc3_cooldown_groups, two_items_of_one_group_share_it) {
    gameInventoryItem_t items[MAX_INVENTORY];
    cdgWorld_t w = cdg_begin();
    T_ASSERT(S_CastNoTargetSpell(w.hero, CDG_SHIELD));
    T_EQ(G_GetInventory(w.hero, items, MAX_INVENTORY), 2);
    T_FEQ(items[0].cooldown, 0.0f, 0.001f);
    cdg_run(12);
    G_UseItem(w.hero, 0);
    cdg_run(12);
    G_UseItem(w.hero, 1);
    T_EQ(G_GetItem(w.potion[1])->charges, 2);
    T_EQ(G_GetInventory(w.hero, items, MAX_INVENTORY), 2);
    FOR_LOOP(i, 2) T_EQ(items[i].cooldown_end_time - items[i].cooldown_start_time, 60000u);
    cdg_end(&w);
}

/* One Thunder Clap, then `how` ends its cooldown and another is ordered `later` seconds after, or in the same call. */
static bool cdg_taken(cstring_t how, cstring_t later) {
    char script[1536];
    slkTestData_t *rows = parse_slk_string(cdg_rows), *old;
    bool taken;
    reset_entities(), setup_test_world(), level.time = 1000;
    old = G_SetSLKRows("AbilityData", rows);
    T_ASSERT(G_TestPushAbilityConfig(cdg_profile));
    snprintf(script, sizeof(script),
        "globals\n unit u = null\n boolean took = false\nendglobals\n"
        "function again takes nothing returns nothing\n set took = IssueImmediateOrder(u, \"thunderclap\")\nendfunction\n"
        "function main takes nothing returns nothing\n"
        " set u = CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 0.0)\n call UnitAddAbility(u, 'AHtc')\n"
        " call BJassAssert(IssueImmediateOrder(u, \"thunderclap\"), \"the first cast\")\n"
        " call BJassAssert(BlzGetUnitAbilityCooldownRemaining(u, 'AHtc') > 8.9, \"cools down\")\n"
        " call BJassAssert(not IssueImmediateOrder(u, \"thunderclap\"), \"refused while it does\")\n %s\n"
        " call BJassAssert(BlzGetUnitAbilityCooldownRemaining(u, 'AHtc') == 0.0, \"nothing left\")\n %s\nendfunction\n"
        "function Took takes nothing returns nothing\n call BJassAssert(took, \"taken\")\nendfunction\n", how, later);
    T_ASSERT(run_test_jass(script));
    cdg_run(2);
    jass_callbyname(level.vm, "Took", false);
    taken = !jass_rterror_pending(level.vm);
    G_TestPopAbilityConfig();
    reset_test_state(), setup_test_world();
    G_SetSLKRows("AbilityData", old), free_slk_rows(rows);
    return taken;
}

TEST(wc3_cooldown_groups, a_reset_frees_a_spell_from_the_next_moment_on) {
    T_ASSERT(!cdg_taken("call UnitResetCooldown(u)", "call again()"));
    T_ASSERT(!cdg_taken("call UnitResetCooldown(u)", "call TimerStart(CreateTimer(), 0.0, false, function again)"));
    T_ASSERT(cdg_taken("call UnitResetCooldown(u)", "call TimerStart(CreateTimer(), 0.01, false, function again)"));
}

TEST(wc3_cooldown_groups, an_ended_cooldown_and_a_spell_given_anew_are_ready_at_once) {
    T_ASSERT(cdg_taken("call BlzEndUnitAbilityCooldown(u, 'AHtc')", "call again()"));
    T_ASSERT(cdg_taken("call UnitRemoveAbility(u, 'AHtc')\n call UnitAddAbility(u, 'AHtc')", "call again()"));
}
#endif
