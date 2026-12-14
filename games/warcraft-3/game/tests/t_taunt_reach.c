#ifdef BZ_TESTS

/* Whom Taunt reaches (#2213). 1.29.2, measured with tools/parity/probes/taunt-reach-2.j (every unit held on its exact
 * spot): a Giant (collision 48) with Area 450 turned Footmen (31) at 520 but not 530 and Archers and Knights (32) at
 * 530 but not 540, so an enemy counts while its distance is at most Area plus both collisions. It left out every
 * enemy its player could not see: Footmen 470-510 in the fog at 0.5 s and permanently invisible ones at 430. The
 * engine took the enemies within Area of the Giant's centre, seen or not. */

#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "../skills/s_skills.h"

#define TRE_TAUNT MAKEFOURCC('A', 't', 'a', 'u')
#define TRE_AREA 300.0f // world units; the fixture's non-stock Area (stock Atau has 450)
#define TRE_GIANT 40.0f // world units; the caster's collision
#define TRE_FOE 20.0f // world units; each enemy's collision: Area + both collisions is 360
#define TRE_FRAMES 3 // frames; 0.3 s, past the cast of a spell with Cast 0

static char const tre_abilities[] =
    "ID;PWXL;N;E\nB;X7;Y2;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"targs1\"\nC;X5;K\"Area1\"\nC;X6;K\"DataA1\"\nC;X7;K\"Cool1\"\n"
    "C;X1;Y2;K\"Atau\"\nC;X2;K\"Atau\"\nC;X3;K1\nC;X4;K\"air,ground,enemy,vuln,invu\"\nC;X5;K300\nC;X6;K10\nC;X7;K15\n"
    "E\n";
static char const tre_profile[] = "[Atau]\nOrder=taunt\n";
static UnitAbilities_t const tre_giant = { .abilList = "Atau" };

typedef struct { slkTestData_t *rows, *old; edict_t *giant; } treFix_t;

/* A live unit of `player` on the ordinary thinker with a melee attack and `sight` by day and night. */
static edict_t *tre_unit(float x, float y, uint32_t player, float collision, float sight) {
    edict_t *unit = alloc_test_unit(MAKEFOURCC('h', 'f', 'o', 'o'), x, y);
    unit->spawn_time = G_Time(); unit->s.player = player; unit->svflags |= SVF_MONSTER;
    unit->stand = unit_stand; unit->die = unit_die; unit->think = monster_think;
    unit->movetype = MOVETYPE_STEP; unit->collision = collision; unit->targtype = TARG_GROUND;
    unit->health.value = unit->health.max_value = 5000.0f;
    unit->runtime.sight_radius.day = unit->runtime.sight_radius.night = sight;
    unit->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = WPN_NORMAL, .damageBase = 1, .numberOfDice = 1, .sidesPerDie = 1, .cooldown = 1.0f, .damagePoint = 0.3f, .range = 100.0f, .targetsAllowed = WC3_TARGET_FLAG_GROUND);
    gi.LinkEntity(unit);
    unit->stand(unit);
    return unit;
}

/* Player 0's Giant with Taunt and `sight` at the origin. */
static void tre_begin(treFix_t *fix, float sight) {
    reset_entities(); setup_test_world(); level.time = 1000;
    FOR_LOOP(i, 2) ((mapInfo_t *)level.mapinfo)->players[i].playerType = kPlayerTypeHuman;
    memset(level.alliances, 0, sizeof(level.alliances));
    fix->rows = parse_slk_string(tre_abilities);
    fix->old = G_SetSLKRows("AbilityData", fix->rows);
    T_ASSERT(G_TestPushAbilityConfig(tre_profile));
    fix->giant = tre_unit(0, 0, 0, TRE_GIANT, sight);
    fix->giant->data.UnitAbilities = &tre_giant;
}

/* Player 0's fog of war, computed once, then the taunt and a few frames. */
static void tre_taunt(treFix_t *fix) {
    G_FowInit(); G_FowConnectPlayer(0); G_FowUpdate();
    T_ASSERT(G_IssueImmediateOrderById(fix->giant, G_StringOrderId("taunt")));
    FOR_LOOP(i, TRE_FRAMES) level.time += FRAMETIME, level.framenum++, G_RunEntities();
}

static void tre_end(treFix_t *fix) {
    G_FowShutdown();
    G_TestPopAbilityConfig();
    G_SetSLKRows("AbilityData", fix->old);
    free_slk_rows(fix->rows);
    reset_entities(); setup_test_world();
}

/* An enemy past Area is taunted while both collisions still reach it, and not past them. */
TEST(wc3_taunt_reach, an_enemy_counts_by_both_collisions) {
    treFix_t fix;
    edict_t *in, *out;
    tre_begin(&fix, 1000.0f);
    in = tre_unit(355, 0, 1, TRE_FOE, 0); out = tre_unit(-365, 0, 1, TRE_FOE, 0);
    tre_taunt(&fix);
    T_EQ(G_GetCurrentOrderId(in), G_StringOrderId("attack"));
    T_EQ(G_GetCurrentOrderId(out), 0u);
    tre_end(&fix);
}

/* An enemy inside Area that player 0 cannot see stays as it was; a seen one beside it is taunted. */
TEST(wc3_taunt_reach, an_unseen_enemy_is_left_out) {
    treFix_t fix;
    edict_t *seen, *unseen;
    tre_begin(&fix, 150.0f);
    seen = tre_unit(100, 0, 1, TRE_FOE, 0); unseen = tre_unit(-280, 0, 1, TRE_FOE, 0);
    tre_taunt(&fix);
    T_ASSERT(G_FowPlayerCanHoverEntity(0, seen));
    T_ASSERT(!G_FowPlayerCanHoverEntity(0, unseen));
    T_EQ(G_GetCurrentOrderId(seen), G_StringOrderId("attack"));
    T_EQ(G_GetCurrentOrderId(unseen), 0u);
    tre_end(&fix);
}

#endif
