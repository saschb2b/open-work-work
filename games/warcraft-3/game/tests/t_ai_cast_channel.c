#ifdef BZ_TESTS

/* What the computer's and the creeps' cast policy left out (docs/games/warcraft-3/ai-spell-casting.md): channelled
 * spells, which the fight broke at once, wards, unit spells whose row names no side, and a hero's opening cast from
 * cast range. Each test puts a caster into a fight through the ordinary thinkers (acquisition, the attack loop, the
 * channel's thinker) and runs simulation frames: no test calls the cast policy itself. */

#include "t_utils.h"

#define AK(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define AK_SNOW AK('A', 'H', 'b', 'z')
#define AK_WARD AK('A', 'h', 'w', 'd')
#define AK_PURGE AK('A', 'p', 'r', 'g')
#define AK_BOLT AK('A', 'H', 't', 'b')
#define AK_CALM AK('A', 'E', 't', 'q')
#define AK_BOT 2 // player slot; the computer player whose AI script runs
#define AK_FOE 1 // player slot; the human enemy of every caster
#define AK_MANA 500.0f // mana; every caster's pool, several casts of any fixture spell
#define AK_LIFE 5000.0f // hit points; nothing dies of 10-damage attacks and the fixture's spells while a test runs
#define AK_SNOW_COST 59.0f // mana; the fixture's Blizzard, not the stock 75, so no constant can pass for it
#define AK_SNOW_WAVE 15.0f // hit points; one wave of the fixture's Blizzard (DataB), before armor; DataA is 6 waves
#define AK_WARD_COST 97.0f // mana; the fixture's Healing Ward, not the stock 200
#define AK_PURGE_COST 43.0f // mana; the fixture's Purge, not the stock 75
#define AK_BOLT_COST 61.0f // mana; the fixture's Storm Bolt, not the stock 75
#define AK_CALM_COST 117.0f // mana; the fixture's Tranquility, not the stock 125
#define AK_WAIT 24 // frames; eight 300 ms cast slots
#define AK_FIGHT 40 // frames; two full 1.5 s weapon cooldowns
#define AK_CHANNEL 150 // frames; well past Blizzard's six waves, one per Cast of 1 s, a 6 s channel

void G_RunEntities(void);
void CM_ProcessPathJobs(uint32_t work_budget);

/* The rows as 1.29.2's AbilityData.slk has them (target lists, cooldown, range, Area, waves, durations, BuffID,
 * Cast), except the costs and the Healing Ward's unit: a Footman, a unit type the fixture data has (it has no
 * ohwd). Blizzard's and the Healing Ward's target lists are empty (`_`) and Purge's names no side: the data alone
 * does not say whom any of the three is for. */
static char const ak_abilities[] =
    "ID;PWXL;N;E\nB;X15;Y6;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"Cost1\"\nC;X5;K\"Cool1\"\nC;X6;K\"Rng1\"\n"
    "C;X7;K\"Area1\"\nC;X8;K\"DataA1\"\nC;X9;K\"DataB1\"\nC;X10;K\"DataC1\"\nC;X11;K\"Dur1\"\nC;X12;K\"HeroDur1\"\n"
    "C;X13;K\"BuffID1\"\nC;X14;K\"UnitID1\"\nC;X15;K\"Cast1\"\n"
    "C;X1;Y2;K\"AHbz\"\nC;X2;K\"AHbz\"\nC;X3;K\"_\"\n"
    "C;X4;K59\nC;X5;K6\nC;X6;K800\nC;X7;K200\nC;X8;K6\nC;X9;K15\nC;X10;K6\nC;X11;K0\nC;X12;K0\n"
    "C;X13;K\"BHbd,BHbz\"\nC;X15;K1\n"
    "C;X1;Y3;K\"Ahwd\"\nC;X2;K\"Ahwd\"\nC;X3;K\"_\"\n"
    "C;X4;K97\nC;X5;K0\nC;X6;K500\nC;X7;K0\nC;X8;K0\nC;X9;K0\nC;X10;K0\nC;X11;K30\nC;X12;K30\n"
    "C;X13;K\"Bhwd\"\nC;X14;K\"hfoo\"\nC;X15;K0\n"
    "C;X1;Y4;K\"Aprg\"\nC;X2;K\"Aprg\"\nC;X3;K\"air,ground,ward,vuln,invu,tree\"\n"
    "C;X4;K43\nC;X5;K1\nC;X6;K700\nC;X7;K0\nC;X8;K5\nC;X9;K0\nC;X10;K400\nC;X11;K15\nC;X12;K5\n"
    "C;X13;K\"Bprg\"\nC;X15;K0\n"
    "C;X1;Y5;K\"AHtb\"\nC;X2;K\"AHtb\"\nC;X3;K\"air,ground,debris,enemy,neutral,organic\"\n"
    "C;X4;K61\nC;X5;K9\nC;X6;K600\nC;X7;K0\nC;X8;K100\nC;X9;K0\nC;X10;K0\nC;X11;K5\nC;X12;K3\n"
    "C;X13;K\"BPSE\"\nC;X15;K0\n"
    "C;X1;Y6;K\"AEtq\"\nC;X2;K\"AEtq\"\nC;X3;K\"air,ground,friend,self,vuln,invu,neutral\"\n"
    "C;X4;K117\nC;X5;K60\nC;X6;K0\nC;X7;K900\nC;X8;K40\nC;X9;K1\nC;X10;K1\nC;X11;K15\nC;X12;K15\n"
    "C;X13;K\"AEtr\"\nC;X15;K0\n"
    "E\n";

static UnitAbilities_t const ak_doctor = { .abilList = "Ahwd" }, ak_shaman = { .abilList = "Aprg" };
static UnitWeapons_t const ak_weapons = { .attacksEnabled = 1 };
static UnitBalance_t const ak_hero = { .strength = 20, .agility = 10, .intelligence = 15 };

/* The swapped-in AbilityData and what it replaced. */
typedef struct { slkTestData_t *rows, *old; } akWorld_t;

/* Player AK_BOT is a computer whose AI script runs; AK_FOE and player 0 are humans. */
static akWorld_t ak_begin(void) {
    akWorld_t w = { parse_slk_string(ak_abilities), NULL };
    mapInfo_t *info;
    reset_entities();
    setup_test_world();
    level.time = 1000;
    info = (mapInfo_t *)level.mapinfo;
    info->players[0].playerType = info->players[AK_FOE].playerType = kPlayerTypeHuman;
    info->players[AK_BOT].playerType = kPlayerTypeComputer;
    memset(level.alliances, 0, sizeof(level.alliances));
    w.old = G_SetSLKRows("AbilityData", w.rows);
    T_ASSERT(start_test_computer(AK_BOT));
    return w;
}

static void ak_end(akWorld_t w) {
    G_BotStop(AK_BOT);
    G_SetSLKRows("AbilityData", w.old);
    free_slk_rows(w.rows);
}

/* A live ground unit on the ordinary thinker, with a melee attack when `armed`. */
static edict_t *ak_unit(uint32_t class_id, vec2_t at, uint32_t player, bool armed, UnitAbilities_t const *abilities) {
    edict_t *unit = alloc_test_unit(class_id, at.x, at.y);
    unit->s.player = player;
    unit->svflags |= SVF_MONSTER;
    unit->stand = unit_stand; unit->die = unit_die; unit->think = monster_think;
    unit->movetype = MOVETYPE_STEP;
    unit->spawn_time = level.time; /* its looks round count from here */
    unit->unitinfo.MoveSpeed = 270.0f;
    unit->collision = 16.0f;
    unit->targtype = TARG_GROUND;
    unit->health.value = unit->health.max_value = AK_LIFE;
    unit->mana.value = unit->mana.max_value = AK_MANA;
    unit->runtime.acquisition_range = 600.0f;
    if (abilities) unit->data.UnitAbilities = abilities;
    if (armed) unit->data.UnitWeapons = &ak_weapons;
    unit->unit_state->attack1 = MAKE(unitAttack_t, .type = armed ? ATK_NORMAL : ATK_NONE,
        .weapon = armed ? WPN_NORMAL : WPN_NONE, .damageBase = 10, .numberOfDice = 1, .sidesPerDie = 1,
        .cooldown = 1.5f, .damagePoint = 0.3f, .range = 100.0f, .targetsAllowed = WC3_TARGET_FLAG_GROUND);
    gi.LinkEntity(unit); /* acquisition finds units through the area grid */
    unit->stand(unit);
    return unit;
}

/* An armed hero at `at` that has learned `code`. */
static edict_t *ak_hero_with(uint32_t class_id, vec2_t at, uint32_t player, uint32_t code) {
    edict_t *hero = ak_unit(class_id, at, player, true, NULL);
    hero->data.UnitBalance = &ak_hero;
    unit_learnability(hero, code);
    return hero;
}

static void ak_run(uint32_t frames) {
    FOR_LOOP(i, frames) {
        level.time += FRAMETIME;
        level.framenum++;
        G_BotRunFrame(); /* the look for who comes near */
        G_RunEntities();
        CM_ProcessPathJobs(65536);
    }
}

static bool ak_attacks(edict_t const *unit, edict_t const *target) {
    return unit->goalentity == target && unit->currentmove && unit->currentmove->proc == CAbilityAttack;
}

/* Runs until `unit` has hurt `target`, the proof that its attack is under way, and says whether it got there. */
static bool ak_first_hit(edict_t *unit, edict_t *target) {
    FOR_LOOP(i, AK_FIGHT) {
        if (target->health.value < target->health.max_value) break;
        ak_run(1);
    }
    return target->health.value < target->health.max_value && ak_attacks(unit, target);
}

/* Runs until `unit`'s mana has dropped below `mana`, AK_WAIT frames at most: the proof of a cast. */
static bool ak_spent(edict_t *unit, float mana) {
    FOR_LOOP(i, AK_WAIT) {
        if (unit->mana.value < mana - 0.5f) break;
        ak_run(1);
    }
    return unit->mana.value < mana - 0.5f;
}

/* The live wards `caster` placed with `code`. */
static uint32_t ak_wards(edict_t const *caster, uint32_t code) {
    uint32_t count = 0;
    FILTER_EDICTS(unit, unit->inuse && unit->owner == caster && unit->summon_ability == code && !M_IsDead(unit))
        count++;
    return count;
}

/* A positive magic buff, the kind Purge strips from an enemy and leaves on a friend. */
static void ak_bless(edict_t *unit) {
    heroabilitystatus_t *lust = S_SpellApplyTimedStatus(unit, "Bblo", 1, 60.0f);
    T_NOT_NULL(lust);
    if (lust) lust->buff_flags = WC3_STATUS_BUFF_POSITIVE | WC3_STATUS_BUFF_MAGICAL;
}

/* An Archmage of `player` with Blizzard learned, fighting two armed enemy Footmen that hit him back. */
static edict_t *ak_blizzard_scene(uint32_t player, edict_t **one, edict_t **two) {
    edict_t *mage = ak_hero_with(AK('H', 'a', 'm', 'g'), MAKE(vec2_t, 0, 0), player, AK_SNOW);
    *one = ak_unit(AK('h', 'f', 'o', 'o'), MAKE(vec2_t, 90, 0), AK_FOE, true, NULL);
    *two = ak_unit(AK('h', 'f', 'o', 'o'), MAKE(vec2_t, 0, 90), AK_FOE, true, NULL); /* both stand from the start */
    return mage;
}

/* The computer's Archmage channels Blizzard over two Footmen who stand near him and holds it for all six waves although
 * both Footmen hit him and his computer's army order is refreshed: he neither strikes back nor walks. Once the
 * storm is over he fights again. */
TEST(wc3_ai_cast_channel, computer_archmage_holds_blizzard_for_its_duration) {
    akWorld_t w = ak_begin();
    edict_t *one, *two, *mage = ak_blizzard_scene(AK_BOT, &one, &two);
    botCaptain_t *captain = level.bots[AK_BOT].captains + BOT_CAPTAIN_ATTACK;
    vec2_t const spot = mage->s.origin2;
    uint32_t held = 0;

    level.bots[AK_BOT].player = &game.clients[AK_BOT].ps;
    captain->units = gi.MemAlloc(sizeof(edict_t *)); ARRAY_COUNT(captain->units) = 1; captain->units[0] = mage;
    T_ASSERT(ak_spent(mage, AK_MANA)); /* at his first look, half a second after he was made */
    T_FEQ(mage->mana.value, AK_MANA - AK_SNOW_COST, 0.5f);
    T_ASSERT(S_SpellIsChanneling(mage));

    FOR_LOOP(i, AK_CHANNEL) {
        if (!S_SpellIsChanneling(mage)) break;
        if (i == 10) G_BotAttackMoveKill(&game.clients[AK_BOT].ps, two); /* the script's refresh of the assault */
        T_ASSERT(!mage->currentmove || mage->currentmove->proc != CAbilityAttack);
        held++;
        ak_run(1);
    }
    T_ASSERT(held >= 60); /* six waves, each at least one second after the one before */
    T_ASSERT(two->health.value < AK_LIFE - AK_SNOW_WAVE * 5.0f); /* all six waves fell, minus the Footman's armor */
    T_ASSERT(mage->health.value < AK_LIFE); /* the Footmen did hit him */
    T_FEQ(Vector2_distance(&mage->s.origin2, &spot), 0.0f, 0.5f);
    T_ASSERT(!S_SpellIsChanneling(mage));

    /* Back from the channel he acquires again; his next Blizzard may follow at once, its cooldown is long over, as
     * he takes the Footmen on (#912): either he attacks or he storms them again for the row's cost. */
    FOR_LOOP(i, AK_FIGHT) {
        if ((mage->currentmove && mage->currentmove->proc == CAbilityAttack) || S_SpellIsChanneling(mage)) break;
        ak_run(1);
    }
    T_ASSERT((mage->currentmove && mage->currentmove->proc == CAbilityAttack) ||
             (S_SpellIsChanneling(mage) && fabsf(mage->mana.value - (AK_MANA - 2.0f * AK_SNOW_COST)) < 0.5f));
    gi.MemFree(captain->units); captain->units = NULL; ARRAY_COUNT(captain->units) = 0;
    ak_end(w);
}

/* The creep version: a Neutral Hostile Blizzard caster keeps its guard's combat phase through the channel. */
TEST(wc3_ai_cast_channel, creep_blizzard_keeps_its_guard_in_combat) {
    akWorld_t w = ak_begin();
    edict_t *one, *two, *mage = ak_blizzard_scene(PLAYER_NEUTRAL_AGGRESSIVE, &one, &two);

    G_CreepGuardInit(mage);
    T_Damage(mage, one, 1); /* it fights before its first look round */
    T_ASSERT(ak_spent(mage, AK_MANA));
    T_ASSERT(S_SpellIsChanneling(mage));
    ak_run(30);
    T_ASSERT(S_SpellIsChanneling(mage));
    T_EQ(mage->orders->creep_guard_phase, CREEP_GUARD_COMBAT);
    ak_end(w);
}

/* A computer's Witch Doctor places one Healing Ward among its wounded allies, and not a second one while it lives:
 * the row has no cooldown. Without a wounded ally it places none. */
TEST(wc3_ai_cast_channel, computer_witch_doctor_places_one_healing_ward_among_the_wounded) {
    akWorld_t w = ak_begin();
    edict_t *doctor = ak_unit(AK('o', 'd', 'o', 'c'), MAKE(vec2_t, 0, 0), AK_BOT, true, &ak_doctor);
    edict_t *enemy = ak_unit(AK('h', 'f', 'o', 'o'), MAKE(vec2_t, 90, 0), AK_FOE, false, NULL);
    edict_t *ally = ak_unit(AK('o', 'g', 'r', 'u'), MAKE(vec2_t, 0, 300), AK_BOT, false, NULL);

    T_ASSERT(ak_first_hit(doctor, enemy));
    ak_run(AK_FIGHT);
    T_EQ(ak_wards(doctor, AK_WARD), 0);
    T_FEQ(doctor->mana.value, AK_MANA, 0.001f);

    ally->health.value = AK_LIFE / 2;
    T_ASSERT(ak_spent(doctor, AK_MANA));
    T_EQ(ak_wards(doctor, AK_WARD), 1);
    T_FEQ(doctor->mana.value, AK_MANA - AK_WARD_COST, 0.5f);
    FILTER_EDICTS(ward, ward->inuse && ward->owner == doctor && ward->summon_ability == AK_WARD)
        T_ASSERT(Vector2_distance(&ward->s.origin2, &ally->s.origin2) < 100.0f);
    ak_run(AK_FIGHT);
    T_EQ(ak_wards(doctor, AK_WARD), 1);
    T_FEQ(doctor->mana.value, AK_MANA - AK_WARD_COST, 1.0f);
    ak_end(w);
}

/* A computer's Shaman purges the Footman who strikes it, whether there is something to take from him or not, once while
 * it lasts, and leaves its own ally's positive buff alone: Purge's row names no side, its procedure does. Ours waited
 * for a buff on the enemy; 1.29.2 slows whoever has to come close (ai-spell-rules.j, purge-footman). */
TEST(wc3_ai_cast_channel, computer_shaman_purges_who_strikes_it_and_not_an_ally) {
    FOR_LOOP(blessed, 2) {
        akWorld_t w = ak_begin();
        edict_t *shaman = ak_unit(AK('o', 's', 'h', 'm'), MAKE(vec2_t, 0, 0), AK_BOT, true, &ak_shaman);
        edict_t *enemy = ak_unit(AK('h', 'f', 'o', 'o'), MAKE(vec2_t, 90, 0), AK_FOE, true, NULL);
        edict_t *ally = ak_unit(AK('o', 'g', 'r', 'u'), MAKE(vec2_t, 0, 200), AK_BOT, false, NULL);

        ak_bless(ally);
        if (blessed) ak_bless(enemy);
        T_ASSERT(ak_spent(shaman, AK_MANA));
        T_NOT_NULL(unit_findstatus(enemy, AK('B', 'p', 'r', 'g')));
        T_NULL(unit_findstatus(enemy, AK('B', 'b', 'l', 'o')));
        T_NOT_NULL(unit_findstatus(ally, AK('B', 'b', 'l', 'o')));
        ak_run(AK_FIGHT);
        T_FEQ(shaman->mana.value, AK_MANA - AK_PURGE_COST, 1.0f);
        T_ASSERT(ak_attacks(shaman, enemy));
        ak_end(w);
    }
}

/* A computer's Mountain King whom an enemy hero strikes from 500 away throws his Storm Bolt from there, before he has
 * walked into his weapon's reach. One who only stands there gets the hammer (ai-spell-rules.j, bolt-stands-500). */
TEST(wc3_ai_cast_channel, computer_mountain_king_answers_with_storm_bolt_from_cast_range) {
    FOR_LOOP(struck, 2) {
        akWorld_t w = ak_begin();
        edict_t *king = ak_hero_with(AK('H', 'm', 'k', 'g'), MAKE(vec2_t, 0, 0), AK_BOT, AK_BOLT);
        edict_t *enemy = ak_unit(AK('H', 'a', 'm', 'g'), MAKE(vec2_t, 500, 0), AK_FOE, false, NULL);
        float dist = 0.0f;

        enemy->data.UnitBalance = &ak_hero;
        if (struck) T_Damage(king, enemy, 10);
        FOR_LOOP(i, AK_FIGHT) {
            dist = Vector2_distance(&king->s.origin2, &enemy->s.origin2);
            if (king->mana.value < AK_MANA - 0.5f) break;
            ak_run(1);
        }
        T_FEQ(king->mana.value, struck ? AK_MANA - AK_BOLT_COST : AK_MANA, 0.5f);
        T_EQ(dist > 300.0f, struck); /* far outside the 100 of his hammer */
        ak_run(AK_WAIT);
        T_ASSERT(ak_attacks(king, enemy)); /* the chase goes on after the throw */
        ak_end(w);
    }
}

/* A computer's Keeper of the Grove channels Tranquility when his side is hurt around him, not while it is whole. */
TEST(wc3_ai_cast_channel, computer_keeper_channels_tranquility_only_for_the_wounded) {
    akWorld_t w = ak_begin();
    edict_t *keeper = ak_hero_with(AK('E', 'k', 'e', 'e'), MAKE(vec2_t, 0, 0), AK_BOT, AK_CALM);
    edict_t *enemy = ak_unit(AK('h', 'f', 'o', 'o'), MAKE(vec2_t, 90, 0), AK_FOE, false, NULL);
    edict_t *one = ak_unit(AK('o', 'g', 'r', 'u'), MAKE(vec2_t, 0, 200), AK_BOT, false, NULL);
    edict_t *two = ak_unit(AK('o', 'g', 'r', 'u'), MAKE(vec2_t, 0, -200), AK_BOT, false, NULL);

    T_ASSERT(ak_first_hit(keeper, enemy));
    ak_run(AK_FIGHT);
    T_FEQ(keeper->mana.value, AK_MANA, 0.001f);

    one->health.value = two->health.value = AK_LIFE / 2;
    T_ASSERT(ak_spent(keeper, AK_MANA));
    T_FEQ(keeper->mana.value, AK_MANA - AK_CALM_COST, 0.5f);
    T_ASSERT(S_SpellIsChanneling(keeper));
    ak_run(30);
    T_ASSERT(S_SpellIsChanneling(keeper));
    T_ASSERT(one->health.value > AK_LIFE / 2 + 80.0f);
    ak_end(w);
}

/* The same casters in a human player's hands cast nothing by themselves: the cast is the player's to order. */
TEST(wc3_ai_cast_channel, human_players_casters_cast_nothing) {
    akWorld_t w = ak_begin();
    edict_t *one, *two, *mage = ak_blizzard_scene(0, &one, &two);
    edict_t *doctor, *shaman, *king, *enemy, *ally;

    T_ASSERT(ak_first_hit(mage, one));
    ak_run(AK_FIGHT);
    T_FEQ(mage->mana.value, AK_MANA, 0.001f);
    T_ASSERT(!S_SpellIsChanneling(mage));
    ak_end(w);

    w = ak_begin();
    doctor = ak_unit(AK('o', 'd', 'o', 'c'), MAKE(vec2_t, 0, 0), 0, true, &ak_doctor);
    enemy = ak_unit(AK('h', 'f', 'o', 'o'), MAKE(vec2_t, 90, 0), AK_FOE, false, NULL);
    ally = ak_unit(AK('o', 'g', 'r', 'u'), MAKE(vec2_t, 0, 300), 0, false, NULL);
    ally->health.value = AK_LIFE / 2;
    T_ASSERT(ak_first_hit(doctor, enemy));
    ak_run(AK_FIGHT);
    T_EQ(ak_wards(doctor, AK_WARD), 0);
    ak_end(w);

    w = ak_begin();
    shaman = ak_unit(AK('o', 's', 'h', 'm'), MAKE(vec2_t, 0, 0), 0, true, &ak_shaman);
    enemy = ak_unit(AK('h', 'f', 'o', 'o'), MAKE(vec2_t, 90, 0), AK_FOE, true, NULL);
    ak_bless(enemy);
    T_ASSERT(ak_first_hit(shaman, enemy));
    ak_run(AK_FIGHT);
    T_NOT_NULL(unit_findstatus(enemy, AK('B', 'b', 'l', 'o')));
    ak_end(w);

    w = ak_begin();
    king = ak_hero_with(AK('H', 'm', 'k', 'g'), MAKE(vec2_t, 0, 0), 0, AK_BOLT);
    enemy = ak_unit(AK('H', 'a', 'm', 'g'), MAKE(vec2_t, 500, 0), AK_FOE, true, NULL);
    enemy->data.UnitBalance = &ak_hero;
    T_ASSERT(ak_first_hit(king, enemy));
    ak_run(AK_FIGHT);
    T_FEQ(king->mana.value, AK_MANA, 0.001f);
    ak_end(w);
}

#endif
