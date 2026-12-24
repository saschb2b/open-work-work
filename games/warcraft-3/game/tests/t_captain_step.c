#ifdef BZ_TESTS

/* #1372, #3391: what one that a captain leads does at a blow that has it step back (SetUnitsFlee), and after that step. 1.29.2,
 * recorded on Plunder Isle with ai-captain-step.j (docs/games/warcraft-3/ai-unit-flee.md) and read in its code (0xba94a0,
 * 0xad8830): the step comes first, then the alarm of its town, then its captain's answer, and it walks the last of these
 * orders. The step ends with 851974, and in that instant its captain says what is next. Ours left it standing there until it
 * saw an enemy by itself. */

#include "test.h"
#include "t_home_army_fixture.h"

void SP_monster_tree(edict_t *self);

#define CSB_LIFE 100.0f // hit points; under the 150 from which on a blow steps nobody back
#define CSB_STEP 190.0f // world units; the length of the step, 100 beyond the enemy's reach
#define CSB_NEAR 150.0f // world units west of the home, where an enemy stands beside those there

/* A blow, and the points its orders are told apart by. */
typedef struct {
    edict_t const *unit; /* the one hit */
    uint32_t from; /* the first event of the queue that is not older than the blow */
    int step, foe; /* world; the x of the step it takes then and the enemy's */
} csbBlow_t;

/* An enemy's blow at one with little life. */
static csbBlow_t csb_blow(edict_t *foe, edict_t *unit) {
    vec2_t away = Vector2_sub(&unit->s.origin2, &foe->s.origin2);
    Vector2_normalize(&away);
    csbBlow_t const blow = {
        .unit = unit,
        .from = level.events.write,
        .step = (int)(unit->s.origin2.x + CSB_STEP * away.x),
        .foe = (int)foe->s.origin2.x,
    };
    unit->health.value = CSB_LIFE;
    S_ResolveAttackHit(foe, unit, 5);
    return blow;
}

/* Whether these are the orders the one hit got since, with S for the x of its step and F for the enemy's. */
static bool csb_got(csbBlow_t const *blow, cstring_t want) {
    char text[128] = "";
    for (; *want; want++) {
        char one[16] = { *want };
        if (*want == 'S' || *want == 'F') snprintf(one, sizeof(one), "%d", *want == 'S' ? blow->step : blow->foe);
        strlcat(text, one, sizeof(text));
    }
    return hom_got(blow->unit, blow->from, text);
}

/* Three at home whose script has them step back, and an enemy beside them. */
static edict_t *csb_home(bool hurtable) {
    hom_world(3, true);
    level.bots[CAPT_BOT].flags = BOT_UNITS_FLEE;
    edict_t *foe = capt_idler(CAPT_BASE - CSB_NEAR, 0);
    G_SetUnitFlag(foe, UNIT_FLAG_INVULNERABLE, !hurtable);
    return foe;
}

/* The same for a wave of three on its way. Its units came into play before the script: they are in no list of those at home. */
static edict_t *csb_wave(bool hurtable) {
    player_t *player = capt_camp(3);
    game.clients[CAPT_BOT].jass.controller = 1; /* the end of an order is told */
    level.bots[CAPT_BOT].flags = BOT_UNITS_FLEE;
    G_BotCaptainAttack(player, CAPT_BASE + 2000, 0);
    capt_run(2000);
    edict_t const *hurt = capt_captain()->units[0];
    edict_t *foe = capt_idler(hurt->s.origin2.x - 100, hurt->s.origin2.y);
    G_SetUnitFlag(foe, UNIT_FLAG_INVULNERABLE, !hurtable);
    return foe;
}

/* The game goes on from a save. The same unit then. */
static edict_t *csb_reload(edict_t const *unit) {
    PATHSTR file;
    uint32_t const number = (uint32_t)(unit - g_edicts);
    strlcpy(file, Test_TempPath("captain-step.bin"), sizeof(file));
    T_ASSERT(WriteGame(file));
    T_ASSERT(ReadGame(file));
    remove(file);
    FILTER_EDICTS(footman, footman->class_id == CAPT_FOOT) capt_rows(footman);
    return g_edicts + number;
}

/* The blow that has the captain take him gets it `first`: nobody walks that step. Later ones are walked to the end, and it goes
 * for its captain's enemy from there. */
static void csb_fight(edict_t *hurt, edict_t *foe, cstring_t first) {
    csbBlow_t blow = csb_blow(foe, hurt);
    T_ASSERT(csb_got(&blow, first));
    capt_run(2000);
    T_EQ(hurt->goalentity, foe);
    blow = csb_blow(foe, hurt);
    capt_run(1500);
    T_ASSERT(csb_got(&blow, "851986@S 851974 851983@F "));
    capt_run(500);
    T_EQ(hurt->goalentity, foe);
}

/* At home the town's alarm comes in between: it sends all of them to him. */
TEST(wc3_captain_step, at_home_it_goes_for_the_captains_enemy_again) {
    edict_t *foe = csb_home(true);
    csb_fight(hom_guards()->units[0], foe, "851986@S 851988@F 851983@F ");
    hom_done();
}

/* Scene 5. */
TEST(wc3_captain_step, in_a_wave_it_does_the_same) {
    edict_t *foe = csb_wave(true);
    csb_fight(capt_captain()->units[0], foe, "851986@S 851983@F ");
    hom_done();
}

/* Scene 1: the captain had taken him by itself, and only then does the town hear of him. Its alarm has everybody attack who
 * does not strike him, and that is the one that has just begun its step. */
TEST(wc3_captain_step, the_towns_alarm_in_a_fight_takes_it_out_of_its_step) {
    edict_t *foe = csb_home(true), *hurt = hom_guards()->units[0], *other = hom_guards()->units[1];
    capt_run(1000);
    T_ASSERT(hurt->goalentity == foe && other->goalentity == foe);
    uint32_t const from = level.events.write;
    csbBlow_t blow = csb_blow(foe, hurt);
    capt_run(500);
    T_ASSERT(csb_got(&blow, "851986@S 851983@F "));
    blow = csb_blow(foe, hurt);
    capt_run(1000);
    T_ASSERT(csb_got(&blow, "851986@S 851974 851983@F "));
    T_ASSERT(hom_got(other, from, ""));
    hom_done();
}

/* Scene 6: from one that no captain fights, here an invulnerable one far from the town, there is nobody to go for. At home it
 * stays where the step has brought it. On the way it follows its captain. */
TEST(wc3_captain_step, without_an_enemy_it_goes_along) {
    FOR_LOOP(wave, 2) {
        edict_t *foe = wave ? csb_wave(false) : csb_home(false);
        if (!wave) capt_put(hom_hall(), CAPT_BASE + 2 * HOM_FAR, 0);
        csbBlow_t const blow = csb_blow(foe, (wave ? capt_captain() : hom_guards())->units[0]);
        capt_run(1000);
        T_ASSERT(csb_got(&blow, wave ? "851986@S 851974 851988:widget " : "851986@S 851974 "));
        hom_done();
    }
}

/* Scenes 3 and 4: on its "move" to its captain nobody steps back. If the captain can hurt the enemy it takes him, and from then
 * on it does. At the end it is not near its captain and goes there again. Ours stepped back at each hit on its way. */
TEST(wc3_captain_step, nobody_steps_back_from_a_move) {
    FOR_LOOP(fights, 2) {
        hom_world(2, true);
        level.bots[CAPT_BOT].flags = BOT_UNITS_FLEE;
        edict_t *far = hom_made(CAPT_BASE, -1900), *foe = capt_idler(CAPT_BASE, -1990);
        G_SetUnitFlag(foe, UNIT_FLAG_INVULNERABLE, !fights);
        csbBlow_t blow = csb_blow(foe, far);
        capt_run(500);
        T_ASSERT(csb_got(&blow, fights ? "851983@F " : ""));
        blow = csb_blow(foe, far);
        capt_run(1000);
        T_ASSERT(csb_got(&blow, fights ? "851986@S 851974 851986:widget " : ""));
        hom_done();
    }
}

/* Nobody steps back from one that its player does not see (0xb65a4e): 1.29.2's Footman, struck out of the fog from 1500 off,
 * went with the others at once (ai-home-army.j, scene 5). Ours stepped first. */
TEST(wc3_captain_step, nobody_steps_back_from_one_in_the_fog) {
    FOR_LOOP(seen, 2) {
        edict_t *foe = csb_home(true), *hurt = hom_guards()->units[0];
        capt_put(foe, CAPT_BASE + HOM_FAR, 0);
        hurt->runtime.sight_radius.day = hurt->runtime.sight_radius.night = seen ? 2 * HOM_FAR : HOM_FAR / 2;
        G_FowInit();
        FOR_LOOP(p, CAPT_BOT + 1) G_FowConnectPlayer(p);
        G_FowUpdate();
        T_EQ(G_FowPlayerCanHoverEntity(CAPT_BOT, foe), seen);
        csbBlow_t const blow = csb_blow(foe, hurt);
        T_ASSERT(csb_got(&blow, seen ? "851986@S 851988@F 851983@F " : "851988@F 851983@F "));
        G_FowShutdown();
        hom_done();
    }
}

/* A script's order takes the place of the step: its end is not told. */
TEST(wc3_captain_step, a_script_may_replace_it) {
    edict_t *foe = csb_wave(false), *hurt = capt_captain()->units[0];
    csbBlow_t const blow = csb_blow(foe, hurt);
    unit_issueorder(hurt, "move", &MAKE(vec2_t, 300, 0));
    capt_run(1000);
    T_ASSERT(csb_got(&blow, "851986@S 851986@300 "));
    hom_done();
}

/* Scene 2: one that nobody could hurt when he struck the town stays the captain's enemy, a Paladin with Divine Shield say. All
 * of them walk to him, and whoever has ended a step attacks where he stands. Ours lost him in each frame and had all of them
 * turn round at each of his hits. One that becomes invulnerable later is lost as any other. */
TEST(wc3_captain_step, an_invulnerable_attacker_of_the_town_stays_the_enemy) {
    player_t *player = &game.clients[CAPT_BOT].ps;
    edict_t *foe = csb_home(false), *hurt = hom_guards()->units[0];
    csbBlow_t blow = csb_blow(foe, hurt);
    T_ASSERT(csb_got(&blow, "851986@S 851988@F "));
    T_ASSERT(hom_all("AImove", CAPT_BASE - CSB_NEAR, 0));
    capt_run(1500);
    T_ASSERT(G_BotCaptainInCombat(player, false));
    foe = csb_reload(foe);
    T_ASSERT(hom_guards()->immune);
    hurt = hom_guards()->units[0];
    blow = csb_blow(foe, hurt);
    capt_run(1000);
    T_ASSERT(csb_got(&blow, "851986@S 851974 851983@F "));
    T_ASSERT(G_BotCaptainInCombat(player, false));
    G_SetUnitFlag(foe, UNIT_FLAG_INVULNERABLE, false);
    capt_run(200);
    T_ASSERT(G_BotCaptainInCombat(player, false));
    G_SetUnitFlag(foe, UNIT_FLAG_INVULNERABLE, true);
    capt_run(100);
    T_ASSERT(!G_BotCaptainInCombat(player, false));
    hom_done();
}

/* The script takes him off the map. All of them go to his last place and stay there if their captain had fought him before he
 * struck the town (scenes 1 and 5). One that its town had called goes back to where it was (scenes 2 and 3). A save in
 * between changes nothing. */
TEST(wc3_captain_step, who_met_him_first_decides_where_they_go) {
    FOR_LOOP(early, 2) {
        player_t *player = &game.clients[CAPT_BOT].ps;
        edict_t *foe = csb_home(true);
        if (early) capt_run(1000);
        csb_blow(foe, hom_guards()->units[0]);
        capt_run(1000);
        foe = csb_reload(foe);
        T_ASSERT(G_BotCaptainInCombat(player, false));
        G_DeferScriptUnitRemoval(foe);
        T_ASSERT(!G_BotCaptainInCombat(player, false));
        T_ASSERT(hom_all("AImove", early ? CAPT_BASE - CSB_NEAR : CAPT_BASE, 0));
        hom_done();
    }
}

/* The columns of 1.29.2's Ahrl that a Ghoul gathers wood with. */
static char const csb_wood_slk[] =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"Rng1\"\nC;Y1;X4;K\"DataA1\"\nC;Y1;X5;K\"DataB1\"\nC;Y1;X6;K\"Dur1\"\n"
    "C;Y2;X1;K\"Ahrl\"\nC;Y2;X2;K\"Ahrl\"\nC;Y2;X3;K128\nC;Y2;X4;K3\nC;Y2;X5;K20\nC;Y2;X6;K1\nE\n";

#define CSB_HALL (CAPT_BASE + 2 * HOM_FAR) // world x; the hall of a town that hears nothing of a blow at the army's home

/* A tree this far from that hall. */
static edict_t *csb_tree(float off) {
    edict_t *tree = alloc_test_unit(MAKEFOURCC('L','T','l','t'), CSB_HALL, off);
    SP_monster_tree(tree);
    G_AddDestructable(tree);
    G_GetDestructable(tree)->item_table = (uint32_t)-1;
    tree->targtype = TARG_TREE;
    tree->health.value = tree->health.max_value = 100;
    return tree;
}

/* Whatever takes one out of its captain's group in the middle of a step, the step ends as any walk does: a wood pass at a town
 * whose own trees are gone, a second CreateCaptains, or RemoveInjuries by a script without an army at home. It was then read as
 * the step of a unit that answers a hit on its walk home, there was no attacker to look for, and the game crashed (a Ghoul on
 * Lost Temple, minute 31). With a tree left the pass sends it there out of the step. */
TEST(wc3_captain_step, one_that_loses_its_captain_ends_its_step_alone) {
    enum { WOOD, BARE, RECREATED, INJURED, WAYS };
    static UnitAbilities_t const gathers = { .abilList = "Ahrl" };
    slkTestData_t *rows = parse_slk_string(csb_wood_slk), *old = G_SetSLKRows("AbilityData", rows);
    player_t *player = &game.clients[CAPT_BOT].ps;
    FOR_LOOP(way, WAYS) {
        edict_t *foe = way == INJURED ? csb_wave(false) : csb_home(false), *tree = csb_tree(way == BARE ? 1300 : 500);
        edict_t *hurt = (way == INJURED ? capt_captain() : hom_guards())->units[0];
        if (way != INJURED) {
            hom_hall()->script_unit_types |= 1u << WC3_UNIT_TYPE_TOWNHALL;
            capt_put(hom_hall(), CSB_HALL, 0);
            T_EQ(G_BotTown(player, 0), hom_hall());
        }
        hurt->data.UnitAbilities = &gathers;
        csbBlow_t const blow = csb_blow(foe, hurt);
        capt_frame();
        T_EQ(G_BotHomingOf(hurt)->state, BOT_HOMING_STEP);
        if (way == WOOD || way == BARE) G_BotHarvest(player, 0, 1, false);
        if (way == RECREATED) G_BotCreateCaptains(player);
        if (way == INJURED) G_BotRemoveInjuries(player);
        T_NULL(G_BotCaptainOf(hurt));
        capt_run(4000);
        T_EQ(G_BotHomingOf(hurt)->state, BOT_HOMING_HOME);
        T_EQ(hurt->currentmove && hurt->currentmove->proc == CAbilityHarvest && hurt->goalentity == tree, way == WOOD);
        T_ASSERT(csb_got(&blow, way == WOOD ? "851986@S 851974 851971:widget " : "851986@S 851974 "));
        hom_done();
    }
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}
#endif
