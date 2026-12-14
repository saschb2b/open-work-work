#ifdef BZ_TESTS
/*
 * t_lava_spawn_order.c - Summon Lava Spawn's order is "lavamonster" (852667), whatever its profile says.
 *
 * 1.29.2's NeutralAbilityFunc.txt gives ANlm `order=slimemonster`, an order Warcraft III.exe does not register. Retail
 * binds the ability to "lavamonster": the hero probe's IssueImmediateOrder(firelord, "lavamonster") cast it in every
 * state and GetUnitCurrentOrder read "lavamonster" (build/retail/heroprobe.py neutral). The engine took the profile's
 * order, so the script order was refused and the command card issued an order with no id (issue #1371).
 */
#include "test.h"
#include "../g_local.h"
#include "../skills/s_skills.h"

edict_t *alloc_test_unit(uint32_t code, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

#define LSO_LAVA MAKEFOURCC('A', 'N', 'l', 'm')
#define LSO_ORDER 852667u // order id; 1.29.2's "lavamonster"
#define LSO_WAIT 20 // frames; two seconds, past the Firelord's cast point
#define LSO_POINT 0.67f // seconds; the Firelord's castpt in UnitWeapons, so the cast outlasts the order's frame
#define LSO_SWING 0.4f // seconds; the Firelord's castbsw

/* ANlm as 1.29.2's AbilityData.slk has it, except its unit: a Footman, which the fixture data has (it has no nlv1). */
static char const lso_abilities[] =
    "ID;PWXL;N;E\nB;X10;Y2;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"targs1\"\nC;X5;K\"Cost1\"\nC;X6;K\"Cool1\"\n"
    "C;X7;K\"Dur1\"\nC;X8;K\"HeroDur1\"\nC;X9;K\"DataA1\"\nC;X10;K\"UnitID1\"\n"
    "C;X1;Y2;K\"ANlm\"\nC;X2;K\"ANlm\"\nC;X3;K3\nC;X4;K\"enemy,neutral,air,ground,ward\"\nC;X5;K150\nC;X6;K32\n"
    "C;X7;K70\nC;X8;K70\nC;X9;K1\nC;X10;K\"hfoo\"\n"
    "E\n";
static char const lso_profile[] = "[ANlm]\norder=slimemonster\n"; /* 1.29.2's NeutralAbilityFunc.txt */

typedef struct { slkTestData_t *rows, *old; edict_t *hero, *player; } lsoWorld_t;
static UnitData_t lso_data; /* the hero's own UnitData row, with the Firelord's cast timings */

/* Player 0's connected client with its Firelord selected, Summon Lava Spawn learned, under the retail profile. */
static lsoWorld_t lso_begin(void) {
    lsoWorld_t w = { parse_slk_string(lso_abilities) };
    w.old = G_SetSLKRows("AbilityData", w.rows);
    reset_entities(); setup_test_world(); level.time = 1000;
    T_ASSERT(G_TestPushAbilityConfig(lso_profile));
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    w.hero = alloc_test_unit(MAKEFOURCC('N','f','i','r'), 0, 0);
    w.hero->svflags |= SVF_MONSTER, w.hero->targtype = TARG_GROUND, w.hero->s.player = 0;
    w.hero->health.value = w.hero->health.max_value = 1000;
    w.hero->stand = unit_stand; w.hero->think = monster_think; w.hero->collision = 16.0f;
    w.hero->mana.value = w.hero->mana.max_value = 1000;
    lso_data = *w.hero->data.UnitData, lso_data.castPoint = LSO_POINT, lso_data.castBackSwing = LSO_SWING;
    w.hero->data.UnitData = &lso_data;
    w.hero->unit_state->ranks[0] = MAKE(heroability_t, .code = LSO_LAVA, .level = 1);
    gi.LinkEntity(w.hero);
    w.hero->stand(w.hero);
    w.player = &g_edicts[0];
    w.player->inuse = true, w.player->client = game.clients;
    w.player->client->connected = true, w.player->client->ps.number = 0;
    G_SelectEntity(w.player->client, w.hero);
    return w;
}

static void lso_end(lsoWorld_t *w) {
    G_TestPopAbilityConfig();
    reset_entities();
    G_SetSLKRows("AbilityData", w->old);
    free_slk_rows(w->rows);
}

static void lso_run(uint32_t frames) {
    FOR_LOOP(i, frames) level.time += FRAMETIME, level.framenum++, G_RunEntities();
}

static bool lso_summoned(edict_t const *hero) {
    FILTER_EDICTS(unit, unit->inuse && unit->owner == hero && unit->summon_ability == LSO_LAVA) return true;
    return false;
}

/* The ability answers "lavamonster", the order every path names it by. */
TEST(wc3_lava_spawn_order, its_order_is_lavamonster) {
    lsoWorld_t w = lso_begin();
    T_STREQ(S_AbilityOrder(w.hero, LSO_LAVA), "lavamonster");
    T_EQ(G_OrderId("lavamonster"), LSO_ORDER);
    lso_end(&w);
}

/* A script's IssueImmediateOrder(firelord, "lavamonster") casts it, with "lavamonster" its current order. */
TEST(wc3_lava_spawn_order, a_script_order_casts_it) {
    lsoWorld_t w = lso_begin();
    T_ASSERT(unit_issueimmediateorder(w.hero, "lavamonster"));
    T_EQ(G_GetCurrentOrderId(w.hero), LSO_ORDER);
    lso_run(LSO_WAIT);
    T_ASSERT(lso_summoned(w.hero));
    lso_end(&w);
}

/* The command card's button casts it under the same order. */
TEST(wc3_lava_spawn_order, the_button_casts_it) {
    lsoWorld_t w = lso_begin();
    G_ClientCommand(w.player, 2, (cstring_t[]){ "button", "ANlm" });
    T_EQ(G_GetCurrentOrderId(w.hero), LSO_ORDER);
    lso_run(LSO_WAIT);
    T_ASSERT(lso_summoned(w.hero));
    lso_end(&w);
}

/* Clicked while the Firelord attacks a Footman that strikes back, mid-swing, the button casts it under its order. */
TEST(wc3_lava_spawn_order, the_button_casts_it_out_of_an_attack) {
    static UnitWeapons_t const weapons = { .attacksEnabled = 1 };
    lsoWorld_t w = lso_begin();
    edict_t *foe = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 90, 0);
    memset(level.alliances, 0, sizeof(level.alliances));
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    foe->svflags |= SVF_MONSTER, foe->targtype = TARG_GROUND, foe->s.player = 1, foe->collision = 16.0f;
    foe->health.value = foe->health.max_value = 5000;
    foe->stand = unit_stand; foe->think = monster_think;
    FOR_LOOP(i, 2) {
        edict_t *unit = i ? foe : w.hero;
        unit->data.UnitWeapons = &weapons;
        unit->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = WPN_NORMAL, .damageBase = 10, .numberOfDice = 1, .sidesPerDie = 1, .cooldown = 1.5f, .damagePoint = 0.3f, .backswingPoint = 0.5f, .range = 100.0f, .targetsAllowed = WC3_TARGET_FLAG_GROUND);
    }
    gi.LinkEntity(foe);
    foe->stand(foe);
    T_ASSERT(G_IssueUnitTargetOrder(w.hero, "attack", foe, false, 0));
    lso_run(3);
    G_ClientCommand(w.player, 2, (cstring_t[]){ "button", "ANlm" });
    T_EQ(G_GetCurrentOrderId(w.hero), LSO_ORDER);
    lso_run(LSO_WAIT);
    T_ASSERT(lso_summoned(w.hero));
    lso_end(&w);
}

#endif
