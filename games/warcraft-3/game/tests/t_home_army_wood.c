#ifdef BZ_TESTS

/* #3395: a computer's Ghouls between the trees, the army at home and the wave. 1.29.2, recorded on Plunder Isle with
 * ai-wood-threat.j and ai-captain-wood.j (docs/games/warcraft-3/player-ai-home-army.md): while the town has an attacker, the
 * wood pass at the main town calls every Ghoul and gives none of them work. A wave takes no Ghoul that carries lumber, and
 * once a script has called SetSlowChopping a pass takes nobody away from his captain. Ours left them at the trees while the
 * town burned, and a wave took along the lumber they had. */

#include "test.h"
#include "t_home_army_fixture.h"

#define HAW_GHOUL MAKEFOURCC('u', 'g', 'h', 'o')
#define HAW_PEASANT MAKEFOURCC('h', 'p', 'e', 'a')
#define HAW_COUNT 3 // woodcutters of the computer's, each with a tree of its own
#define HAW_WALK 1000 // ms after a pass: all of them are on their way to the trees and carry nothing
#define HAW_LOADED 6000 // ms after a pass: each has chopped, and none has a full load

/* The computer's woodcutters, the oldest first. */
static edict_t *haw_units[HAW_COUNT];
static slkTestData_t *haw_rows, *haw_old;

/* At rest at the home with their captain, as units their script has trained. A Peasant is nobody's. */
static player_t *haw_begin(uint32_t class_id) {
    static UnitAbilities_t const hall = { .abilList = "Argl" };
    static UnitAbilities_t const ghoul = { .abilList = "Ahrl" }, peasant = { .abilList = "Ahar" };
    player_t *player = hom_begin(HOM_MADE, true);
    haw_old = G_SetSLKRows("AbilityData", haw_rows = parse_slk_string(hom_wood_slk));
    hom_hall()->script_unit_types |= 1u << WC3_UNIT_TYPE_TOWNHALL;
    hom_hall()->data.UnitAbilities = &hall;
    FOR_LOOP(i, HAW_COUNT) {
        edict_t *unit = haw_units[i] = capt_unit(CAPT_BASE - 40.0f * i, 0, CAPT_BOT);
        hom_tree(CAPT_BASE - 500 + 200.0f * i, 700);
        unit->class_id = class_id;
        unit->data.UnitAbilities = class_id == HAW_GHOUL ? &ghoul : &peasant;
        if (class_id == HAW_PEASANT) unit->script_unit_types |= 1u << WC3_UNIT_TYPE_PEON;
        G_BotUnitReady(unit);
    }
    capt_run(HOM_REST - HOM_MADE);
    return player;
}

static void haw_done(void) {
    hom_done();
    G_SetSLKRows("AbilityData", haw_old);
    free_slk_rows(haw_rows);
}

/* What common.ai's HarvestAI loop calls for this many woodcutters at the main town. */
static void haw_pass(int32_t count) {
    player_t *player = &game.clients[CAPT_BOT].ps;
    G_BotClearHarvest(player);
    G_BotHarvest(player, 0, count, false);
}

/* What common.ai's FormGroup calls for a wave of them. */
static bool haw_ask(int32_t count) {
    player_t *player = &game.clients[CAPT_BOT].ps;
    G_BotInitAssault(player);
    return G_BotAddAssault(player, count, HAW_GHOUL);
}

/* On the way to a tree or at it. */
static bool haw_cuts(edict_t const *unit) {
    return unit->currentmove && unit->currentmove->proc == CAbilityHarvest && unit->goalentity &&
        unit->goalentity->targtype == TARG_TREE;
}

static uint32_t haw_lumber(edict_t const *unit) { return unit->harvest ? unit->harvest->lumber : 0; }

/* Whether all of them got exactly these orders since queue index `from`. */
static bool haw_got(uint32_t from, cstring_t want) {
    bool all = true;
    FOR_LOOP(i, HAW_COUNT) all &= hom_got(haw_units[i], from, want);
    return all;
}

/* Scenes 1 and 2: the hit alone moves nobody. The pass calls all of them, however few it is for, and he is their enemy
 * too. The first pass after his end sends them back to the trees. */
TEST(wc3_home_army_wood, ghouls_leave_the_trees_for_the_towns_attacker) {
    player_t *player = haw_begin(HAW_GHOUL);
    edict_t *foe = capt_idler(CAPT_BASE + HOM_FAR, 0);
    haw_pass(HAW_COUNT);
    capt_run(HAW_WALK);
    T_ASSERT(IS_ARRAY_EMPTY(hom_guards()->units));
    uint32_t from = level.events.write;
    T_Damage(hom_hall(), foe, 5);
    capt_run(100);
    T_ASSERT(haw_got(from, ""));
    G_BotHarvest(player, 1, 1, false); /* one for another town has nothing to do with it */
    T_ASSERT(haw_got(from, ""));
    haw_pass(1);
    T_EQ(ARRAY_COUNT(hom_guards()->units), HAW_COUNT);
    T_ASSERT(haw_got(from, "851974 851986:widget "));
    FOR_LOOP(i, 9) {
        T_Damage(hom_hall(), foe, 5);
        capt_run(1000);
        haw_pass(HAW_COUNT);
    }
    FOR_LOOP(i, HAW_COUNT) T_ASSERT(haw_units[i]->goalentity == foe && haw_units[i]->currentmove->proc == CAbilityAttack);
    G_DeferScriptUnitRemoval(foe);
    from = level.events.write;
    haw_pass(HAW_COUNT);
    T_ASSERT(IS_ARRAY_EMPTY(hom_guards()->units));
    T_ASSERT(haw_got(from, "851974 851971:widget "));
    FOR_LOOP(i, HAW_COUNT) T_ASSERT(haw_cuts(haw_units[i]));
    haw_done();
}

/* Scene 5: the town's workers go on. */
TEST(wc3_home_army_wood, peasants_stay_at_the_trees) {
    haw_begin(HAW_PEASANT);
    edict_t *foe = capt_idler(CAPT_BASE + HOM_FAR, 0);
    haw_pass(HAW_COUNT);
    capt_run(HAW_WALK);
    uint32_t const from = level.events.write;
    T_Damage(hom_hall(), foe, 5);
    haw_pass(HAW_COUNT);
    T_ASSERT(haw_got(from, ""));
    FOR_LOOP(i, HAW_COUNT) T_ASSERT(haw_cuts(haw_units[i]));
    haw_done();
}

/* Those at home get no work then either: the pass ends at the first Ghoul without any (0xabf606). */
TEST(wc3_home_army_wood, nobody_leaves_the_army_for_the_trees_in_an_attack) {
    haw_begin(HAW_GHOUL);
    edict_t *foe = capt_idler(CAPT_BASE + HOM_FAR, 0);
    T_Damage(hom_hall(), foe, 5);
    uint32_t const from = level.events.write;
    haw_pass(HAW_COUNT);
    T_EQ(ARRAY_COUNT(hom_guards()->units), HAW_COUNT);
    T_ASSERT(haw_got(from, ""));
    G_DeferScriptUnitRemoval(foe);
    haw_pass(HAW_COUNT);
    T_ASSERT(IS_ARRAY_EMPTY(hom_guards()->units));
    haw_done();
}

/* A pass takes the newest first, the wave's like any other. Ours took one of the wave last. After SetSlowChopping it takes
 * nobody a captain leads (scenes 4 and 6). */
TEST(wc3_home_army_wood, slow_chopping_leaves_them_with_their_captain) {
    haw_begin(HAW_GHOUL);
    T_ASSERT(haw_ask(1));
    T_EQ(hom_wave()->units[0], haw_units[HAW_COUNT - 1]);
    haw_pass(1);
    T_ASSERT(IS_ARRAY_EMPTY(hom_wave()->units));
    T_EQ(ARRAY_COUNT(hom_guards()->units), HAW_COUNT - 1);
    T_ASSERT(haw_cuts(haw_units[HAW_COUNT - 1]));
    T_ASSERT(haw_ask(1));
    level.bots[CAPT_BOT].flags |= BOT_SLOW_CHOPPING;
    uint32_t const from = level.events.write;
    haw_pass(HAW_COUNT);
    T_ASSERT(haw_got(from, ""));
    T_EQ(ARRAY_COUNT(hom_wave()->units), 1u);
    T_EQ(ARRAY_COUNT(hom_guards()->units), HAW_COUNT - 1);
    level.bots[CAPT_BOT].flags &= ~BOT_SLOW_CHOPPING;
    haw_pass(HAW_COUNT);
    T_ASSERT(haw_got(from, "851974 851971:widget "));
    haw_done();
}

/* Scene 6: a wave that asks for them each second hears that they are not there, sends them home with their lumber and has them
 * once the town has got it. */
TEST(wc3_home_army_wood, a_wave_waits_for_the_lumber_to_be_brought_home) {
    player_t *player = haw_begin(HAW_GHOUL);
    level.bots[CAPT_BOT].flags |= BOT_IGNORE_INJURED;
    haw_pass(HAW_COUNT);
    capt_run(HAW_LOADED);
    uint32_t carried = player->stats[PLAYERSTATE_RESOURCE_LUMBER];
    FOR_LOOP(i, HAW_COUNT) {
        T_ASSERT(haw_lumber(haw_units[i]) > 0);
        carried += haw_lumber(haw_units[i]);
    }
    uint32_t const from = level.events.write;
    FOR_LOOP(i, 2) {
        T_ASSERT(!haw_ask(HAW_COUNT));
        T_ASSERT(IS_ARRAY_EMPTY(hom_wave()->units));
        capt_run(1000);
    }
    T_ASSERT(haw_got(from, "852660 852660 "));
    capt_run(2000);
    T_EQ(player->stats[PLAYERSTATE_RESOURCE_LUMBER], carried);
    T_ASSERT(haw_got(from, "852660 852660 851974 "));
    FOR_LOOP(i, HAW_COUNT) T_EQ(G_GetCurrentOrderId(haw_units[i]), 0u);
    T_ASSERT(haw_ask(HAW_COUNT));
    T_EQ(ARRAY_COUNT(hom_wave()->units), HAW_COUNT);
    haw_done();
}

/* ai-captain-wood.j, scene 1: without SetIgnoreInjured a call that stays short looks at everybody once more and tells them
 * again. AddDefenders leaves them at their work. */
TEST(wc3_home_army_wood, a_short_call_tells_them_twice) {
    player_t *player = haw_begin(HAW_GHOUL);
    haw_pass(HAW_COUNT);
    capt_run(HAW_LOADED);
    uint32_t const from = level.events.write;
    T_ASSERT(!G_BotAddDefenders(player, HAW_COUNT, HAW_GHOUL));
    T_ASSERT(haw_got(from, ""));
    T_ASSERT(!haw_ask(HAW_COUNT));
    T_ASSERT(haw_got(from, "852660 852660 "));
    T_ASSERT(IS_ARRAY_EMPTY(hom_guards()->units));
    haw_done();
}

/* Scene 6 at 10.2 s: a pass gives one on that way work again, which does not turn it round. Without lumber to bring home it
 * would go straight to the tree, and so does one that the pass takes from its captain with the lumber it has (scene 2). */
TEST(wc3_home_army_wood, a_pass_gives_them_work_again) {
    player_t *player = haw_begin(HAW_GHOUL);
    haw_pass(HAW_COUNT);
    capt_run(HAW_LOADED);
    uint32_t const had = player->stats[PLAYERSTATE_RESOURCE_LUMBER];
    T_ASSERT(!haw_ask(HAW_COUNT));
    uint32_t from = level.events.write;
    haw_pass(HAW_COUNT);
    capt_run(4000);
    T_ASSERT(player->stats[PLAYERSTATE_RESOURCE_LUMBER] > had);
    T_ASSERT(haw_got(from, "852018:widget "));
    capt_run(HAW_LOADED);
    T_ASSERT(haw_lumber(haw_units[0]) > 0);
    edict_t *foe = capt_idler(CAPT_BASE + HOM_FAR, 0);
    T_Damage(hom_hall(), foe, 5);
    haw_pass(HAW_COUNT);
    G_DeferScriptUnitRemoval(foe);
    from = level.events.write;
    haw_pass(HAW_COUNT);
    T_ASSERT(haw_got(from, "851974 851971:widget "));
    FOR_LOOP(i, HAW_COUNT) T_ASSERT(haw_cuts(haw_units[i]) && haw_lumber(haw_units[i]) > 0);
    haw_done();
}
#endif
