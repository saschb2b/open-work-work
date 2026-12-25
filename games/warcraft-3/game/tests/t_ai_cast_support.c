#ifdef BZ_TESTS

/* A unit of a computer player or of Neutral Hostile never used a supporting spell: a computer Paladin never cast
 * Holy Light, an Archmage never summoned his Water Elemental, a Furbolg Shaman never rejuvenated its camp. 1.29.2's
 * AI scripts only teach the spells and creeps have no script, so the engine decides the cast
 * (docs/games/warcraft-3/ai-spell-casting.md). Each test puts a caster into a fight through the ordinary thinkers
 * (acquisition, the attack loop) and runs simulation frames: no test calls the cast policy itself. */

#include "t_utils.h"

#define AS(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define AS_LIGHT AS('A', 'H', 'h', 'b')
#define AS_WATER AS('A', 'H', 'w', 'e')
#define AS_REJUV AS('A', 'C', 'r', '2')
#define AS_SHIELD AS('A', 'H', 'd', 's')
#define AS_DISPEL AS('A', 'd', 'i', 's')
#define AS_BERSERK AS('A', 'b', 's', 'k')
#define AS_BOT 2 // player slot; the computer player whose AI script runs
#define AS_FOE 1 // player slot; the human enemy of every caster
#define AS_MANA 500.0f // mana; every caster's pool, several casts of any fixture spell
#define AS_LIFE 5000.0f // hit points; nothing dies of 10-damage attacks while a test runs
#define AS_LIGHT_COST 67.0f // mana; the fixture's Holy Light, not the stock 65, so no constant can pass for it
#define AS_LIGHT_HEAL 210.0f // hit points; the fixture's Holy Light, not the stock 200
#define AS_WATER_COST 113.0f // mana; the fixture's Water Elemental, not the stock 125
#define AS_REJUV_COST 141.0f // mana; the fixture's Furbolg Rejuvenation, not the stock 150
#define AS_SHIELD_COST 31.0f // mana; the fixture's Divine Shield, not the stock 25
#define AS_DISPEL_COST 79.0f // mana; the fixture's Dispel Magic, not the stock 75
#define AS_BERSERK_COST 13.0f // mana; the fixture's Berserk, free in stock, so a cast shows in the mana
#define AS_WAIT 24 // frames; eight 300 ms cast slots
#define AS_FIGHT 40 // frames; two full 1.5 s weapon cooldowns

void G_RunEntities(void);
void CM_ProcessPathJobs(uint32_t work_budget);

/* The rows as 1.29.2's AbilityData.slk has them (target lists, cooldown, range, Area, durations, BuffID, UnitID),
 * except the costs, Holy Light's amount and the Water Elemental's unit: a Footman, a unit type the fixture data has
 * (it has no hwat). Holy Light names no side (`notself`), Water Elemental no target at all (`_`) and the Furbolg's
 * Rejuvenation is an alias (code Arej) without a cooldown. */
static char const as_abilities[] =
    "ID;PWXL;N;E\nB;X13;Y7;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"Cost1\"\nC;X5;K\"Cool1\"\nC;X6;K\"Rng1\"\n"
    "C;X7;K\"Area1\"\nC;X8;K\"DataA1\"\nC;X9;K\"DataB1\"\nC;X10;K\"Dur1\"\nC;X11;K\"HeroDur1\"\nC;X12;K\"BuffID1\"\n"
    "C;X13;K\"UnitID1\"\n"
    "C;X1;Y2;K\"AHhb\"\nC;X2;K\"AHhb\"\nC;X3;K\"air,ground,organic,notself,invu,vuln,nonancient\"\n"
    "C;X4;K67\nC;X5;K5\nC;X6;K800\nC;X7;K0\nC;X8;K210\nC;X9;K0\nC;X10;K0\nC;X11;K0\n"
    "C;X1;Y3;K\"AHwe\"\nC;X2;K\"AHwe\"\nC;X3;K\"_\"\n"
    "C;X4;K113\nC;X5;K20\nC;X6;K0\nC;X7;K200\nC;X8;K1\nC;X9;K0\nC;X10;K60\nC;X11;K60\nC;X12;K\"BHwe\"\n"
    "C;X13;K\"hfoo\"\n"
    "C;X1;Y4;K\"ACr2\"\nC;X2;K\"Arej\"\nC;X3;K\"air,ground,friend,vuln,invu,self,organic,neutral\"\n"
    "C;X4;K141\nC;X5;K0\nC;X6;K400\nC;X7;K0\nC;X8;K400\nC;X9;K0\nC;X10;K12\nC;X11;K12\nC;X12;K\"Brej\"\n"
    "C;X1;Y5;K\"AHds\"\nC;X2;K\"AHds\"\nC;X3;K\"invu,vuln\"\n"
    "C;X4;K31\nC;X5;K35\nC;X6;K0\nC;X7;K0\nC;X8;K0\nC;X9;K0\nC;X10;K15\nC;X11;K15\nC;X12;K\"BHds\"\n"
    "C;X1;Y6;K\"Adis\"\nC;X2;K\"Adis\"\nC;X3;K\"air,ground,ward,invu,vuln,tree\"\n"
    "C;X4;K79\nC;X5;K0\nC;X6;K500\nC;X7;K200\nC;X8;K0\nC;X9;K200\nC;X10;K0\nC;X11;K0\n"
    "C;X1;Y7;K\"Absk\"\nC;X2;K\"Absk\"\nC;X3;K\"_\"\n"
    "C;X4;K13\nC;X5;K30\nC;X6;K0\nC;X7;K0\nC;X8;K0.2\nC;X9;K0.5\nC;X10;K12\nC;X11;K12\nC;X12;K\"Bbsk\"\n"
    "E\n";

static UnitAbilities_t const as_shaman = { .abilList = "ACr2" }, as_priest = { .abilList = "Adis" };
static UnitAbilities_t const as_troll = { .abilList = "Absk" };
static UnitWeapons_t const as_weapons = { .attacksEnabled = 1 };
static UnitBalance_t const as_hero = { .strength = 20, .agility = 10, .intelligence = 15 };

/* The swapped-in AbilityData and what it replaced. */
typedef struct { slkTestData_t *rows, *old; } asWorld_t;

/* Player AS_BOT is a computer whose AI script runs; AS_FOE and player 0 are humans. */
static asWorld_t as_begin(void) {
    asWorld_t w = { parse_slk_string(as_abilities), NULL };
    mapInfo_t *info;
    reset_entities();
    setup_test_world();
    level.time = 1000;
    info = (mapInfo_t *)level.mapinfo;
    info->players[0].playerType = info->players[AS_FOE].playerType = kPlayerTypeHuman;
    info->players[AS_BOT].playerType = kPlayerTypeComputer;
    memset(level.alliances, 0, sizeof(level.alliances));
    w.old = G_SetSLKRows("AbilityData", w.rows);
    T_ASSERT(start_test_computer(AS_BOT));
    return w;
}

static void as_end(asWorld_t w) {
    G_BotStop(AS_BOT);
    G_SetSLKRows("AbilityData", w.old);
    free_slk_rows(w.rows);
}

/* A live ground unit on the ordinary thinker, with a melee attack when `armed`. */
static edict_t *as_unit(uint32_t class_id, vec2_t at, uint32_t player, bool armed, UnitAbilities_t const *abilities) {
    edict_t *unit = alloc_test_unit(class_id, at.x, at.y);
    unit->s.player = player;
    unit->svflags |= SVF_MONSTER;
    unit->stand = unit_stand; unit->die = unit_die; unit->think = monster_think;
    unit->movetype = MOVETYPE_STEP;
    unit->unitinfo.MoveSpeed = 270.0f;
    unit->collision = 16.0f;
    unit->targtype = TARG_GROUND;
    unit->health.value = unit->health.max_value = AS_LIFE;
    unit->mana.value = unit->mana.max_value = AS_MANA;
    unit->runtime.acquisition_range = 600.0f;
    if (abilities) unit->data.UnitAbilities = abilities;
    if (armed) unit->data.UnitWeapons = &as_weapons;
    unit->unit_state->attack1 = MAKE(unitAttack_t, .type = armed ? ATK_NORMAL : ATK_NONE,
        .weapon = armed ? WPN_NORMAL : WPN_NONE, .damageBase = 10, .numberOfDice = 1, .sidesPerDie = 1,
        .cooldown = 1.5f, .damagePoint = 0.3f, .range = 100.0f, .targetsAllowed = WC3_TARGET_FLAG_GROUND);
    gi.LinkEntity(unit); /* acquisition finds units through the area grid */
    unit->stand(unit);
    return unit;
}

/* An armed hero at `x` that has learned `code`. */
static edict_t *as_hero_with(uint32_t class_id, float x, uint32_t player, uint32_t code) {
    edict_t *hero = as_unit(class_id, MAKE(vec2_t, x, 0), player, true, NULL);
    hero->data.UnitBalance = &as_hero;
    if (code) unit_learnability(hero, code);
    return hero;
}

/* The unarmed enemy hero every caster fights, beside the caster at the origin. Not undead: Holy Light has no use
 * against it. */
static edict_t *as_enemy(void) {
    edict_t *hero = as_unit(AS('H', 'a', 'm', 'g'), MAKE(vec2_t, 90, 0), AS_FOE, false, NULL);
    hero->data.UnitBalance = &as_hero;
    return hero;
}

static void as_run(uint32_t frames) {
    FOR_LOOP(i, frames) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
        CM_ProcessPathJobs(65536);
    }
}

static bool as_attacks(edict_t const *unit, edict_t const *target) {
    return unit->goalentity == target && unit->currentmove && unit->currentmove->proc == CAbilityAttack;
}

/* Runs until `unit` has hurt `target`, the proof that its attack is under way, and says whether it got there. */
static bool as_first_hit(edict_t *unit, edict_t *target) {
    FOR_LOOP(i, AS_FIGHT) {
        if (target->health.value < target->health.max_value) break;
        as_run(1);
    }
    return target->health.value < target->health.max_value && as_attacks(unit, target);
}

/* Runs until `unit`'s mana has dropped below `mana`, AS_WAIT frames at most: the proof of a cast. */
static bool as_spent(edict_t *unit, float mana) {
    FOR_LOOP(i, AS_WAIT) {
        if (unit->mana.value < mana - 0.5f) break;
        as_run(1);
    }
    return unit->mana.value < mana - 0.5f;
}

/* The live units `caster` summoned with `code`. */
static uint32_t as_summons(edict_t const *caster, uint32_t code) {
    uint32_t count = 0;
    FILTER_EDICTS(unit, unit->inuse && unit->owner == caster && unit->summon_ability == code && !M_IsDead(unit))
        count++;
    return count;
}

/* The computer's Paladin, fighting an enemy hero, heals the ally of his whose life is down by half, and goes on
 * with his attack. */
TEST(wc3_ai_cast_support, computer_paladin_heals_a_wounded_ally) {
    asWorld_t w = as_begin();
    edict_t *paladin = as_hero_with(AS('H', 'p', 'a', 'l'), 0, AS_BOT, AS_LIGHT), *enemy = as_enemy();
    edict_t *ally = as_unit(AS('h', 'f', 'o', 'o'), MAKE(vec2_t, 0, 300), AS_BOT, false, NULL);

    ally->health.value = AS_LIFE / 2;
    T_ASSERT(as_first_hit(paladin, enemy));
    T_ASSERT(as_spent(paladin, AS_MANA));
    T_FEQ(paladin->mana.value, AS_MANA - AS_LIGHT_COST, 0.5f);
    T_FEQ(ally->health.value, AS_LIFE / 2 + AS_LIGHT_HEAL, 5.0f);
    T_FEQ(enemy->health.value, enemy->health.max_value, 50.0f); /* not damaged by the light: it is no undead */
    as_run(AS_WAIT);
    T_ASSERT(as_attacks(paladin, enemy));
    as_end(w);
}

/* An ally at full life and one with a scratch are not worth a Holy Light, and neither is the enemy hero. */
TEST(wc3_ai_cast_support, computer_paladin_does_not_heal_a_healthy_ally) {
    asWorld_t w = as_begin();
    edict_t *paladin = as_hero_with(AS('H', 'p', 'a', 'l'), 0, AS_BOT, AS_LIGHT), *enemy = as_enemy();
    edict_t *ally = as_unit(AS('h', 'f', 'o', 'o'), MAKE(vec2_t, 0, 300), AS_BOT, false, NULL);
    edict_t *grazed = as_unit(AS('h', 'f', 'o', 'o'), MAKE(vec2_t, 0, -300), AS_BOT, false, NULL);

    grazed->health.value = AS_LIFE - 100.0f;
    T_ASSERT(as_first_hit(paladin, enemy));
    as_run(AS_FIGHT);
    T_FEQ(paladin->mana.value, AS_MANA, 0.001f);
    T_FEQ(ally->health.value, AS_LIFE, 0.001f);
    T_ASSERT(grazed->health.value < AS_LIFE - 50.0f);
    as_end(w);
}

/* The same Paladin in a human player's hands heals nobody by himself: the cast is the player's to order. */
TEST(wc3_ai_cast_support, human_players_paladin_does_not_heal) {
    asWorld_t w = as_begin();
    edict_t *paladin = as_hero_with(AS('H', 'p', 'a', 'l'), 0, 0, AS_LIGHT), *enemy = as_enemy();
    edict_t *ally = as_unit(AS('h', 'f', 'o', 'o'), MAKE(vec2_t, 0, 300), 0, false, NULL);

    ally->health.value = AS_LIFE / 2;
    T_ASSERT(as_first_hit(paladin, enemy));
    as_run(AS_FIGHT);
    T_FEQ(paladin->mana.value, AS_MANA, 0.001f);
    T_ASSERT(ally->health.value < AS_LIFE / 2 + 50.0f);
    as_end(w);
}

/* The computer's Archmage summons his Water Elemental when a third enemy joins the one who strikes him, not again
 * during its cooldown, and the next one after that although the first still fights (ai-spell-crowds.j, water-one and
 * water-three). Ours called it as he took anybody on, and one at a time. */
TEST(wc3_ai_cast_support, computer_archmage_summons_water_elementals_against_three) {
    asWorld_t w = as_begin();
    edict_t *mage = as_hero_with(AS('H', 'a', 'm', 'g'), 0, AS_BOT, AS_WATER), *enemy = as_enemy();

    as_unit(AS('h', 'f', 'o', 'o'), MAKE(vec2_t, 300, 0), AS_FOE, false, NULL);
    T_ASSERT(as_first_hit(mage, enemy));
    T_Damage(mage, enemy, 10);
    T_FEQ(mage->mana.value, AS_MANA, 0.5f);

    as_unit(AS('h', 'f', 'o', 'o'), MAKE(vec2_t, 0, -400), AS_FOE, false, NULL);
    T_Damage(mage, enemy, 10);
    T_EQ(as_summons(mage, AS_WATER), 1);
    T_FEQ(mage->mana.value, AS_MANA - AS_WATER_COST, 0.5f);
    as_run(AS_FIGHT);
    T_ASSERT(as_attacks(mage, enemy));
    T_Damage(mage, enemy, 10);
    T_EQ(as_summons(mage, AS_WATER), 1);

    S_SpellEndCooldown(mage, AS_WATER);
    T_Damage(mage, enemy, 10);
    T_EQ(as_summons(mage, AS_WATER), 2);
    T_FEQ(mage->mana.value, AS_MANA - 2.0f * AS_WATER_COST, 1.0f);
    as_end(w);
}

/* With half his life gone one enemy is enough (ai-spell-crowds.j, water-half). */
TEST(wc3_ai_cast_support, computer_archmage_in_need_summons_against_one) {
    asWorld_t w = as_begin();
    edict_t *mage = as_hero_with(AS('H', 'a', 'm', 'g'), 0, AS_BOT, AS_WATER), *enemy = as_enemy();

    mage->health.value = AS_LIFE / 2 + 20.0f;
    T_Damage(mage, enemy, 30);
    T_EQ(as_summons(mage, AS_WATER), 0); /* asked before the blow took the life */
    T_Damage(mage, enemy, 10);
    T_EQ(as_summons(mage, AS_WATER), 1);
    as_end(w);
}

/* A Furbolg Shaman of Neutral Hostile rejuvenates the wounded Furbolg of its camp while it fights, stays in its
 * guard's combat phase, and does not cast again while the Furbolg carries the Rejuvenation: the alias has no
 * cooldown, so only the buff holds the next cast back. */
TEST(wc3_ai_cast_support, creep_furbolg_shaman_rejuvenates_a_wounded_furbolg) {
    asWorld_t w = as_begin();
    edict_t *shaman = as_unit(AS('n', 'f', 'r', 's'), MAKE(vec2_t, 0, 0), PLAYER_NEUTRAL_AGGRESSIVE, true, &as_shaman);
    edict_t *furbolg = as_unit(AS('n', 'f', 'r', 'l'), MAKE(vec2_t, 0, 200), PLAYER_NEUTRAL_AGGRESSIVE, false, NULL);
    edict_t *enemy = as_unit(AS('h', 'f', 'o', 'o'), MAKE(vec2_t, 90, 0), AS_FOE, false, NULL);

    G_CreepGuardInit(shaman);
    furbolg->health.value = AS_LIFE / 2;
    T_ASSERT(as_first_hit(shaman, enemy));
    T_ASSERT(as_spent(shaman, AS_MANA));
    T_NOT_NULL(unit_findstatus(furbolg, AS('B', 'r', 'e', 'j')));
    T_FEQ(shaman->mana.value, AS_MANA - AS_REJUV_COST, 0.5f);
    T_EQ(shaman->orders->creep_guard_phase, CREEP_GUARD_COMBAT);
    T_ASSERT(as_attacks(shaman, enemy));

    as_run(AS_FIGHT);
    T_ASSERT(furbolg->health.value > AS_LIFE / 2 + 50.0f);
    T_FEQ(shaman->mana.value, AS_MANA - AS_REJUV_COST, 1.0f);
    T_EQ(shaman->orders->creep_guard_phase, CREEP_GUARD_COMBAT);
    as_end(w);
}

/* The computer's Paladin raises Divine Shield before the first blow of his fight takes any life, as 1.29.2's does (#677,
 * t_ai_cast_divine_shield.c), and not again while it lasts. Ours raised it as he took on an enemy who never struck. */
TEST(wc3_ai_cast_support, divine_shield_at_the_first_blow) {
    asWorld_t w = as_begin();
    edict_t *paladin = as_hero_with(AS('H', 'p', 'a', 'l'), 0, AS_BOT, AS_SHIELD), *enemy = as_enemy();

    T_ASSERT(as_first_hit(paladin, enemy));
    as_run(AS_FIGHT);
    T_FEQ(paladin->mana.value, AS_MANA, 0.5f);
    S_ResolveAttackHit(enemy, paladin, 10);
    T_FEQ(paladin->health.value, AS_LIFE, 0.001f);
    T_FEQ(paladin->mana.value, AS_MANA - AS_SHIELD_COST, 0.5f);
    T_NOT_NULL(unit_findstatus(paladin, AS('B', 'H', 'd', 's')));
    T_ASSERT(G_UnitHasFlag(paladin, UNIT_FLAG_INVULNERABLE));
    as_run(AS_FIGHT);
    T_FEQ(paladin->mana.value, AS_MANA - AS_SHIELD_COST, 0.5f);
    T_ASSERT(as_attacks(paladin, enemy));
    as_end(w);
}

/* A computer's Priest dispels the enemy it fights once that enemy carries a positive magic buff, and not before. */
TEST(wc3_ai_cast_support, dispel_magic_only_when_something_would_be_removed) {
    asWorld_t w = as_begin();
    edict_t *priest = as_unit(AS('h', 'm', 'p', 'r'), MAKE(vec2_t, 0, 0), AS_BOT, true, &as_priest);
    edict_t *enemy = as_unit(AS('h', 'f', 'o', 'o'), MAKE(vec2_t, 90, 0), AS_FOE, false, NULL);
    heroabilitystatus_t *lust;

    T_ASSERT(as_first_hit(priest, enemy));
    as_run(AS_FIGHT);
    T_FEQ(priest->mana.value, AS_MANA, 0.001f);

    lust = S_SpellApplyTimedStatus(enemy, "Bblo", 1, 60.0f);
    T_NOT_NULL(lust);
    if (lust) lust->buff_flags = WC3_STATUS_BUFF_POSITIVE | WC3_STATUS_BUFF_MAGICAL;
    T_ASSERT(as_spent(priest, AS_MANA));
    T_FEQ(priest->mana.value, AS_MANA - AS_DISPEL_COST, 0.5f);
    T_NULL(unit_findstatus(enemy, AS('B', 'b', 'l', 'o')));
    T_ASSERT(as_attacks(priest, enemy));
    as_end(w);
}

/* A computer's Troll Berserker goes berserk in a fight, and not again while it still is. */
TEST(wc3_ai_cast_support, berserk_once_while_it_lasts) {
    asWorld_t w = as_begin();
    edict_t *troll = as_unit(AS('o', 't', 'b', 'k'), MAKE(vec2_t, 0, 0), AS_BOT, true, &as_troll);
    edict_t *enemy = as_unit(AS('h', 'f', 'o', 'o'), MAKE(vec2_t, 90, 0), AS_FOE, false, NULL);

    T_ASSERT(as_first_hit(troll, enemy));
    T_ASSERT(as_spent(troll, AS_MANA));
    T_FEQ(troll->mana.value, AS_MANA - AS_BERSERK_COST, 0.5f);
    T_NOT_NULL(unit_findstatus(troll, AS('B', 'b', 's', 'k')));

    S_SpellEndCooldown(troll, AS_BERSERK);
    as_run(AS_FIGHT);
    T_FEQ(troll->mana.value, AS_MANA - AS_BERSERK_COST, 1.0f);
    T_ASSERT(as_attacks(troll, enemy));
    as_end(w);
}

#endif
