#ifdef BZ_TESTS

/* Defend and Magic Defense of a unit no user plays (#3234). 1.29.2, tools/parity/probes/stance-on-hit.j: the hit that a
 * stance lowers puts it up before its damage is worked out, a script's and a weapon's alike, and it ends 3 s after the
 * last such hit. A Neutral Hostile Footman lost 44.64 of a script's 100 Piercing, a Knight 25.38 of 100 Spells; the
 * units of a user, of a slot without an AI script and of Neutral Passive lost all of it. The engine put Defend up only
 * in a fight turn beside a Piercing attacker, after its first hit, and never took it down; Magic Defense never went up. */

#include "test.h"
#include "t_utils.h"
#include "jass/jass.h"
#include "../skills/s_skills.h"

#define AIS(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define AIS_LIFE 5000.0f // hit points; nothing dies of the hits here
#define AIS_HIT 100.0f // hit points; a script's hit, the probe's
#define AIS_SPELLS 0 // common.j ATTACK_TYPE_NORMAL, the engine's ATK_SPELLS
#define AIS_MELEE 1 // common.j ATTACK_TYPE_MELEE, a Footman's
#define AIS_PIERCE 2 // common.j ATTACK_TYPE_PIERCE, a Rifleman's
#define AIS_NORMAL_DAMAGE 4 // common.j DAMAGE_TYPE_NORMAL
#define AIS_FOE 1 // player; the human player whose units hit

extern player_t *currentplayer;

/* Defend halves Piercing hits, Magic Defense leaves a third of Spells and Magic ones, as AbilityData.slk has them. */
static char const ais_abilities[] =
    "ID;PWXL;N;E\nB;X7;Y3;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"DataA1\"\nC;X5;K\"DataB1\"\nC;X6;K\"DataC1\"\n"
    "C;X7;K\"DataE1\"\n"
    "C;X1;Y2;K\"Adef\"\nC;X2;K\"Adef\"\nC;X3;K1\nC;X4;K0.5\nC;X5;K1\nC;X6;K0.3\nC;X7;K1\n"
    "C;X1;Y3;K\"Amdf\"\nC;X2;K\"Amdf\"\nC;X3;K1\nC;X4;K1\nC;X5;K1\nC;X6;K0.33\nC;X7;K0.33\n"
    "E\n";
static char const ais_profile[] =
    "[Adef]\nOrder=defend\nUnorder=undefend\n"
    "[Amdf]\nOrder=magicdefense\nUnorder=magicundefense\n";

/* A stance, the script attack type that calls for it, one that does not, and its two orders. */
typedef struct { UnitAbilities_t abils; uint32_t code, hit, other; cstring_t on, off; } aisCase_t;
static aisCase_t const ais_cases[] = {
    { { .abilList = "Adef" }, AIS('A','d','e','f'), AIS_PIERCE, AIS_SPELLS, "defend", "undefend" },
    { { .abilList = "Amdf" }, AIS('A','m','d','f'), AIS_SPELLS, AIS_PIERCE, "magicdefense", "magicundefense" },
};
#define AIS_EACH_CASE(c) FOR_EACH(aisCase_t const, c, ais_cases, sizeof(ais_cases) / sizeof(*ais_cases))
static UnitWeapons_t const ais_weapons = { .attacksEnabled = 1 };

typedef struct { slkTestData_t *rows, *old; } aisWorld_t;

static aisWorld_t ais_begin(void) {
    aisWorld_t w = { parse_slk_string(ais_abilities) };
    reset_entities(); setup_test_world(); level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[AIS_FOE].playerType = kPlayerTypeHuman;
    memset(level.alliances, 0, sizeof(level.alliances));
    w.old = G_SetSLKRows("AbilityData", w.rows);
    T_ASSERT(G_TestPushAbilityConfig(ais_profile));
    return w;
}

static void ais_end(aisWorld_t w) {
    G_TestPopAbilityConfig();
    G_SetSLKRows("AbilityData", w.old);
    free_slk_rows(w.rows);
}

/* A live unit on the ordinary thinker; the shooter below swings with `type`, the others stand unarmed. */
static edict_t *ais_unit(float x, uint32_t player, UnitAbilities_t const *list, attackType_t type) {
    edict_t *unit = alloc_test_unit(AIS('h','p','e','a'), x, 0);
    unit->s.player = player; unit->svflags |= SVF_MONSTER;
    unit->stand = unit_stand; unit->die = unit_die; unit->think = monster_think;
    unit->movetype = MOVETYPE_STEP; unit->targtype = TARG_GROUND;
    unit->health.value = unit->health.max_value = AIS_LIFE;
    unit->data.UnitAbilities = list; unit->data.UnitWeapons = &ais_weapons;
    unit->unit_state->attack1 = MAKE(unitAttack_t, .type = type, .weapon = WPN_NORMAL, .damageBase = 99, .numberOfDice = 1, .sidesPerDie = 1, .cooldown = 1.5f, .damagePoint = 0.3f, .range = 100.0f, .targetsAllowed = WC3_TARGET_FLAG_GROUND);
    gi.LinkEntity(unit);
    unit->stand(unit);
    return unit;
}

/* What a script's hit of that attack type takes from the unit. */
static float ais_hit(edict_t *unit, edict_t *source, uint32_t atk) {
    float const life = unit->health.value;
    scriptDamage_t const dmg = { .source = source, .amount = AIS_HIT, .atk = atk, .dtype = AIS_NORMAL_DAMAGE, .attack = true };
    S_ScriptDamageTarget(unit, &dmg, 0);
    return life - unit->health.value;
}

static void ais_run(uint32_t ms) {
    for (uint32_t const end = level.time + ms; level.time < end;) {
        level.time += FRAMETIME; level.framenum++;
        G_RunEntities(); CM_ProcessPathJobs(65536);
    }
}

/* The first hit of the kind already meets the stance, by its own order. A user's unit takes it whole. */
TEST(wc3_ai_stance, the_hit_a_stance_lowers_puts_it_up_first) {
    AIS_EACH_CASE(c) {
        aisWorld_t w = ais_begin();
        edict_t *foe = ais_unit(900, AIS_FOE, NULL, ATK_NONE);
        edict_t *creep = ais_unit(0, PLAYER_NEUTRAL_AGGRESSIVE, &c->abils, ATK_NONE);
        edict_t *own = ais_unit(-900, 0, &c->abils, ATK_NONE);
        float const whole = ais_hit(own, foe, c->hit), less = ais_hit(creep, foe, c->hit);
        T_ASSERT(whole > 1.0f && !G_UnitStatusLevel(own, c->code));
        T_ASSERT(less > 1.0f && less < 0.6f * whole);
        T_ASSERT(G_UnitStatusLevel(creep, c->code));
        T_EQ(G_GetIssuedOrderId(creep), G_OrderId(c->on));
        ais_end(w);
    }
}

TEST(wc3_ai_stance, no_other_hit_puts_it_up) {
    AIS_EACH_CASE(c) {
        aisWorld_t w = ais_begin();
        edict_t *foe = ais_unit(900, AIS_FOE, NULL, ATK_NONE);
        edict_t *creep = ais_unit(0, PLAYER_NEUTRAL_AGGRESSIVE, &c->abils, ATK_NONE);
        ais_hit(creep, foe, AIS_MELEE);
        ais_hit(creep, foe, c->other);
        T_ASSERT(!G_UnitStatusLevel(creep, c->code));
        ais_end(w);
    }
}

/* 1.29.2 took it down 3.0 s after the last hit it lowers. One a script ordered stays as it is. */
TEST(wc3_ai_stance, it_ends_three_seconds_after_the_last_such_hit) {
    AIS_EACH_CASE(c) {
        aisWorld_t w = ais_begin();
        edict_t *foe = ais_unit(900, AIS_FOE, NULL, ATK_NONE);
        edict_t *creep = ais_unit(0, PLAYER_NEUTRAL_AGGRESSIVE, &c->abils, ATK_NONE);
        ais_hit(creep, foe, c->hit);
        ais_run(2000);
        ais_hit(creep, foe, c->hit);
        ais_run(2900);
        T_ASSERT(G_UnitStatusLevel(creep, c->code));
        ais_run(200);
        T_ASSERT(!G_UnitStatusLevel(creep, c->code));
        T_EQ(G_GetIssuedOrderId(creep), G_OrderId(c->off));
        T_ASSERT(unit_issueimmediateorder(creep, c->on));
        ais_hit(creep, foe, c->hit);
        ais_run(3500);
        T_ASSERT(G_UnitStatusLevel(creep, c->code));
        ais_end(w);
    }
}

/* A weapon's hit does the same: the first blow is lowered already. */
TEST(wc3_ai_stance, the_first_blow_of_a_weapon_meets_it) {
    attackType_t const kinds[] = { ATK_PIERCE, ATK_MAGIC };
    FOR_LOOP(i, sizeof(ais_cases) / sizeof(*ais_cases)) {
        float lost[2] = { 0 }; /* a user's unit, then a creep */
        FOR_LOOP(k, 2) {
            aisWorld_t w = ais_begin();
            edict_t *foe = ais_unit(90, AIS_FOE, NULL, kinds[i]);
            edict_t *unit = ais_unit(0, k ? PLAYER_NEUTRAL_AGGRESSIVE : 0, &ais_cases[i].abils, ATK_NONE);
            order_attack(foe, unit);
            FOR_LOOP(n, 20) if (!lost[k]) {
                ais_run(FRAMETIME);
                lost[k] = AIS_LIFE - unit->health.value;
            }
            T_EQ(G_UnitStatusLevel(unit, ais_cases[i].code) != 0, k == 1);
            ais_end(w);
        }
        T_ASSERT(lost[0] > 1.0f && lost[1] > 1.0f && lost[1] < 0.6f * lost[0]);
    }
}

/* A map hears of the order before the damage, inside its call. */
TEST(wc3_ai_stance, a_map_hears_the_order_before_the_damage) {
    aisWorld_t w = ais_begin();
    currentplayer = NULL;
    T_ASSERT(run_test_jass(
        "globals\n  unit u = null\n  string seen = \"\"\nendglobals\n"
        "function ordered takes nothing returns nothing\n"
        "  set seen = seen + OrderId2String(GetIssuedOrderId()) + \" \"\n"
        "endfunction\n"
        "function hurt takes nothing returns nothing\n"
        "  set seen = seen + \"hurt \"\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local trigger o = CreateTrigger()\n"
        "  local trigger d = CreateTrigger()\n"
        "  local unit s = CreateUnit(Player(1), 'hpea', 900.0, 0.0, 0.0)\n"
        "  set u = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'hfoo', 0.0, 0.0, 0.0)\n"
        "  call SetUnitState(u, UNIT_STATE_MAX_LIFE, 420.0)\n"
        "  call SetWidgetLife(u, 420.0)\n"
        "  call TriggerRegisterUnitEvent(o, u, EVENT_UNIT_ISSUED_ORDER)\n"
        "  call TriggerAddAction(o, function ordered)\n"
        "  call TriggerRegisterUnitEvent(d, u, EVENT_UNIT_DAMAGED)\n"
        "  call TriggerAddAction(d, function hurt)\n"
        "  call UnitDamageTarget(s, u, 100.0, true, false, ConvertAttackType(2), ConvertDamageType(4), null)\n"
        "  call BJassAssert(seen == \"defend hurt \", \"heard: \" + seen)\n"
        "endfunction\n"));
    ais_end(w);
}

#endif
