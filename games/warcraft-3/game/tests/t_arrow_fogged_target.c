#ifdef BZ_TESTS
/*
 * t_arrow_fogged_target.c - an arrow ordered at a unit its player cannot see (#1436).
 *
 * 1.29.2 refuses an arrow's target order (Searing, Black, Frost and Incinerate) at a unit in the fog of its player:
 * IssueTargetOrder returns false and the hero keeps its order (tools/parity/probes/arrow-out-of-range.j, at 650 and
 * 900 with IsUnitVisible false). A plain Attack at the same unseen Footman is taken, and an arrow at a seen one 715
 * away is cast. The engine took every arrow order and walked to the target.
 */
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "../skills/s_skills.h"

#define AFT_SIGHT 400.0f // world units; the archer's sight by day and night, so the near foe is seen and the far one not
#define AFT_NEAR 300.0f // world units; the seen foe, inside the archer's sight and its 600 weapon range
#define AFT_FAR 900.0f // world units; the unseen foe, beyond the archer's sight

static char const aft_abilities[] =
    "ID;PWXL;N;E\nB;X6;Y3;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"Cost1\"\nC;X5;K\"DataA1\"\nC;X6;K\"targs1\"\n"
    "C;X1;Y2;K\"ANba\"\nC;X2;K\"ANba\"\nC;X3;K1\nC;X4;K13\nC;X5;K15\nC;X6;K\"enemy,ground,organic\"\n"
    "C;X1;Y3;K\"AHfa\"\nC;X2;K\"AHfa\"\nC;X3;K1\nC;X4;K7\nC;X5;K20\nC;X6;K\"enemy,ground,organic\"\n"
    "E\n";

static char const aft_profile[] =
    "[AHfa]\nOrder=flamingarrows\nUnorder=unflamingarrows\n"
    "[ANba]\nOrderon=blackarrowon\nOrderoff=blackarrowoff\nOrder=blackarrow\n";

typedef struct { slkTestData_t *rows, *old; edict_t *archer, *foe; } aftWorld_t;

/* Player 0's idle archer with `code` learned and AFT_SIGHT of sight, and player 1's paused Footman `gap` south of it,
 * with the fog of war computed once. */
static aftWorld_t aft_begin(uint32_t code, float gap) {
    static UnitAbilities_t none = { .abilList = "" };
    aftWorld_t w = { parse_slk_string(aft_abilities) };
    w.old = G_SetSLKRows("AbilityData", w.rows);
    T_ASSERT(G_TestPushAbilityConfig(aft_profile));
    reset_entities(); setup_test_world(); level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    FOR_LOOP(i, 2) {
        edict_t *unit = alloc_test_unit(i ? MAKEFOURCC('h','f','o','o') : MAKEFOURCC('h','r','i','f'), 0, -gap * i);
        unit->svflags |= SVF_MONSTER, unit->targtype = TARG_GROUND, unit->s.player = i;
        unit->stand = unit_stand; unit->die = unit_die; unit->think = monster_think; unit->movetype = MOVETYPE_STEP;
        unit->unitinfo.MoveSpeed = 270.0f; unit->collision = 16.0f;
        unit->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = WPN_MISSILE, .damageBase = 10, .numberOfDice = 1, .sidesPerDie = 1, .cooldown = 1.5f, .damagePoint = 0.3f, .backswingPoint = 0.5f, .range = 600.0f, .targetsAllowed = WC3_TARGET_FLAG_GROUND, .projectile.speed = 1500.0f);
        gi.LinkEntity(unit);
        unit->stand(unit);
        *(i ? &w.foe : &w.archer) = unit;
    }
    w.archer->runtime.sight_radius.day = w.archer->runtime.sight_radius.night = AFT_SIGHT;
    w.foe->runtime.sight_radius.day = w.foe->runtime.sight_radius.night = 0;
    w.foe->unit_state->attack1.type = ATK_NONE;
    w.archer->data.UnitAbilities = &none;
    w.archer->unit_state->ranks[0] = MAKE(heroability_t, .code = code, .level = 1);
    w.archer->mana.value = w.archer->mana.max_value = 500;
    G_FowInit();
    G_FowConnectPlayer(0);
    G_FowUpdate();
    return w;
}

static void aft_end(aftWorld_t *w) {
    G_FowShutdown();
    reset_entities();
    G_TestPopAbilityConfig();
    G_SetSLKRows("AbilityData", w->old);
    free_slk_rows(w->rows);
}

/* Whether the archer holds an armed arrow (WC3_STATUS_BUFF_ONE_SHOT_ATTACK). */
static bool aft_armed(edict_t const *archer) {
    FOR_LOOP(i, MAX_UNIT_STATUSES)
        if (archer->unit_state->statuses[i].level && (archer->unit_state->statuses[i].buff_flags & WC3_STATUS_BUFF_ONE_SHOT_ATTACK))
            return true;
    return false;
}

/* The arrow ordered at a Footman `gap` away: refused, with nothing armed and the archer still idle, when unseen. */
static void aft_order(uint32_t code, cstring_t order, float gap, bool seen) {
    aftWorld_t w = aft_begin(code, gap);
    T_EQ(G_FowPlayerCanHoverEntity(0, w.foe), seen);
    T_EQ(unit_issuetargetorder(w.archer, order, w.foe), seen);
    T_EQ(aft_armed(w.archer), seen);
    T_ASSERT((w.archer->goalentity == w.foe) == seen);
    aft_end(&w);
}

TEST(wc3_arrow_fogged_target, searing_arrows_at_an_unseen_unit_is_refused) {
    aft_order(MAKEFOURCC('A','H','f','a'), "flamingarrowstarg", AFT_FAR, false);
}

TEST(wc3_arrow_fogged_target, black_arrow_at_an_unseen_unit_is_refused) {
    aft_order(MAKEFOURCC('A','N','b','a'), "blackarrow", AFT_FAR, false);
}

TEST(wc3_arrow_fogged_target, an_arrow_at_a_seen_unit_is_taken) {
    aft_order(MAKEFOURCC('A','H','f','a'), "flamingarrowstarg", AFT_NEAR, true);
    aft_order(MAKEFOURCC('A','N','b','a'), "blackarrow", AFT_NEAR, true);
}

/* The control: an Attack at the same unseen Footman is taken, as in 1.29.2. */
TEST(wc3_arrow_fogged_target, an_attack_at_an_unseen_unit_is_taken) {
    aftWorld_t w = aft_begin(MAKEFOURCC('A','H','f','a'), AFT_FAR);
    T_ASSERT(!G_FowPlayerCanHoverEntity(0, w.foe));
    T_ASSERT(unit_issuetargetorder(w.archer, "attack", w.foe));
    T_ASSERT(w.archer->goalentity == w.foe);
    aft_end(&w);
}
#endif
