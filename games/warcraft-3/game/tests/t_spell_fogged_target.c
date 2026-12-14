#ifdef BZ_TESTS
/*
 * t_spell_fogged_target.c - an ordinary unit-target spell ordered at a unit its player cannot see (#1446).
 *
 * 1.29.2 refuses Storm Bolt, Holy Light and Life Drain ordered by script at a unit in the fog of its player:
 * IssueTargetOrder returns false, the hero keeps its order and stays where it is
 * (tools/parity/probes/spell-fogged-target.j, 900 away with IsUnitVisible false), as it refuses an arrow there
 * (#1436). The same spells at a seen unit are taken. The engine took them and walked to the target.
 */
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "../skills/s_skills.h"

#define SFT_SIGHT 400.0f // world units; the hero's sight by day and night, so the near foe is seen and the far one not
#define SFT_RANGE 200.0f // world units; both spells' Rng1, short of the near foe, so a taken order walks and casts nothing
#define SFT_NEAR 300.0f // world units; the seen foe, inside the hero's sight
#define SFT_FAR 900.0f // world units; the unseen foe, beyond the hero's sight

/* Storm Bolt and Life Drain (a channel), each with a non-stock Rng1. */
static char const sft_abilities[] =
    "ID;PWXL;N;E\nB;X10;Y3;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"Cost1\"\nC;X5;K\"Rng1\"\nC;X6;K\"targs1\"\n"
    "C;X7;K\"Dur1\"\nC;X8;K\"Area1\"\nC;X9;K\"DataA1\"\nC;X10;K\"DataC1\"\n"
    "C;X1;Y2;K\"AHtb\"\nC;X2;K\"AHtb\"\nC;X3;K1\nC;X4;K75\nC;X5;K200\nC;X6;K\"air,ground,enemy,neutral,organic\"\n"
    "C;X7;K5\nC;X8;K0\nC;X9;K100\nC;X10;K0\n"
    "C;X1;Y3;K\"ANdr\"\nC;X2;K\"AHdr\"\nC;X3;K1\nC;X4;K75\nC;X5;K200\nC;X6;K\"air,ground,organic\"\n"
    "C;X7;K8\nC;X8;K800\nC;X9;K30\nC;X10;K1\n"
    "E\n";

static char const sft_profile[] = "[AHtb]\nOrder=thunderbolt\n[ANdr]\nOrder=drain\n";

typedef struct { slkTestData_t *rows, *old; edict_t *hero, *foe; } sftWorld_t;

/* Player 0's idle hero with `code` learned and SFT_SIGHT of sight, and player 1's paused Footman `gap` south of it,
 * with the fog of war computed once. */
static sftWorld_t sft_begin(uint32_t code, float gap) {
    static UnitAbilities_t spells;
    sftWorld_t w = { parse_slk_string(sft_abilities) };
    w.old = G_SetSLKRows("AbilityData", w.rows);
    T_ASSERT(G_TestPushAbilityConfig(sft_profile));
    reset_entities(); setup_test_world(); level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    FOR_LOOP(i, 2) {
        edict_t *unit = alloc_test_unit(i ? MAKEFOURCC('h','f','o','o') : MAKEFOURCC('H','m','k','g'), 0, -gap * i);
        unit->svflags |= SVF_MONSTER, unit->targtype = TARG_GROUND, unit->s.player = i;
        unit->stand = unit_stand; unit->die = unit_die; unit->think = monster_think; unit->movetype = MOVETYPE_STEP;
        unit->unitinfo.MoveSpeed = 270.0f; unit->collision = 16.0f;
        gi.LinkEntity(unit);
        unit->stand(unit);
        *(i ? &w.foe : &w.hero) = unit;
    }
    w.hero->runtime.sight_radius.day = w.hero->runtime.sight_radius.night = SFT_SIGHT;
    w.foe->runtime.sight_radius.day = w.foe->runtime.sight_radius.night = 0;
    G_PauseUnit(w.foe, true);
    /* Life Drain is a unit's ability here, as t_channel_combat_stand.c gives it; Storm Bolt a learned hero skill. */
    spells = MAKE(UnitAbilities_t, .abilList = code == MAKEFOURCC('A','N','d','r') ? "ANdr" : "");
    w.hero->data.UnitAbilities = &spells;
    if (code != MAKEFOURCC('A','N','d','r')) w.hero->unit_state->ranks[0] = MAKE(heroability_t, .code = code, .level = 1);
    w.hero->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = WPN_NORMAL, .damageBase = 10, .numberOfDice = 1, .sidesPerDie = 1, .cooldown = 1.5f, .damagePoint = 0.3f, .backswingPoint = 0.5f, .range = 100.0f, .targetsAllowed = WC3_TARGET_FLAG_GROUND);
    w.hero->mana.value = w.hero->mana.max_value = 500;
    G_FowInit();
    G_FowConnectPlayer(0);
    G_FowUpdate();
    return w;
}

static void sft_end(sftWorld_t *w) {
    G_FowShutdown();
    reset_entities();
    G_TestPopAbilityConfig();
    G_SetSLKRows("AbilityData", w->old);
    free_slk_rows(w->rows);
}

/* The spell ordered at a Footman `gap` away: taken and walked to when seen; refused, the hero idle, when not. */
static void sft_order(uint32_t code, cstring_t order, float gap, bool seen) {
    sftWorld_t w = sft_begin(code, gap);
    T_EQ(G_FowPlayerCanHoverEntity(0, w.foe), seen);
    T_EQ(unit_issuetargetorder(w.hero, order, w.foe), seen);
    T_EQ(G_GetCurrentOrderId(w.hero), seen ? G_OrderId(order) : 0u);
    T_ASSERT((w.hero->goalentity == w.foe) == seen);
    sft_end(&w);
}

TEST(wc3_spell_fogged_target, storm_bolt_at_an_unseen_unit_is_refused) {
    sft_order(MAKEFOURCC('A','H','t','b'), "thunderbolt", SFT_FAR, false);
}

TEST(wc3_spell_fogged_target, life_drain_at_an_unseen_unit_is_refused) {
    sft_order(MAKEFOURCC('A','N','d','r'), "drain", SFT_FAR, false);
}

TEST(wc3_spell_fogged_target, storm_bolt_at_a_seen_unit_is_taken) {
    sft_order(MAKEFOURCC('A','H','t','b'), "thunderbolt", SFT_NEAR, true);
}

TEST(wc3_spell_fogged_target, life_drain_at_a_seen_unit_is_taken) {
    sft_order(MAKEFOURCC('A','N','d','r'), "drain", SFT_NEAR, true);
}

/* The control: a plain Attack at the unseen Footman is taken, as 1.29.2 took it. */
TEST(wc3_spell_fogged_target, attack_at_an_unseen_unit_is_taken) {
    sftWorld_t w = sft_begin(MAKEFOURCC('A','H','t','b'), SFT_FAR);
    T_ASSERT(!G_FowPlayerCanHoverEntity(0, w.foe));
    T_ASSERT(unit_issuetargetorder(w.hero, "attack", w.foe));
    sft_end(&w);
}

#endif
