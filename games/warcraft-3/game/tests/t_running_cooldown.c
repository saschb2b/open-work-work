#ifdef BZ_TESTS
/*
 * t_running_cooldown.c — an attack that is under way follows a change of the attacker's rate (#3280,
 * docs/games/warcraft-3/attack-swing-rate.md).
 *
 * 1.29.2 (tools/parity/probes/running-cooldown.j) shortens or stretches what is left of a running cooldown, and of a
 * windup, by the old rate over the new one at the moment the rate changes. A Mountain King (cooldown 2.22 s, damage
 * point 0.35 s, 20 agility: 1.586 s and 0.25 s) whose agility went to 120 half a second into a swing began the next
 * 0.947 s after it. Open Work Work read the rate when a swing began, so the first swing after a change came at the old
 * time. The cases below are the probe's, in milliseconds since the swing began.
 */
#include "test.h"
#include "../skills/s_skills.h"

#define RUNC_FOE 1 // player slot; the target's, at war with player 0
#define RUNC_LIFE 100000.0f // hit points; the target's, far above what the swings take
#define RUNC_HIT 10.0f // damage; the weapon's base, with one die of one side on top
#define RUNC_COOL 2.22f // seconds; the Mountain King's Cool1
#define RUNC_POINT 0.35f // seconds; the Mountain King's dmgpt1
#define RUNC_BACK 0.65f // seconds; the Mountain King's backSw1
#define RUNC_LUST 0.4f // fraction; Bloodlust's DataA, the attack speed it adds
#define RUNC_TOL 1 // ms; the probe's times are whole milliseconds
#define RUNC_WAIT 40 // frames; the longest a test waits for a swing or a hit

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

/* The attack animation of every swing: test units have no model, so runc_frame gives each swing this one. */
static animation_t runc_anim = { .name = "attack", .interval = { 0, 600 } };
static UnitWeapons_t const runc_weapons = { .attacksEnabled = 1 };
static UnitAbilities_t const runc_burrow_abilities = { .abilList = "Abun,Abtl,Astd" };
static UnitBalance_t const runc_balance = { .maxHealth = 700, .maxMana = 225, .strength = 24, .agility = 20,
    .intelligence = 15, .strengthPerLevel = 3.0f, .agilityPerLevel = 1.5f, .intelligencePerLevel = 1.5f };

static char const runc_abilities_slk[] =
    "ID;PWXL;N;E\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"Area1\"\n"
    "C;X5;K\"Rng1\"\nC;X6;K\"DataA1\"\nC;X7;K\"DataB1\"\nC;X8;K\"UnitID1\"\n"
    "C;X1;Y2;K\"Abun\"\nC;X2;K\"Abun\"\nC;X3;K\"ground,player,vuln,invu\"\nC;X4;K250\n"
    "C;X5;K120\nC;X6;K4\nC;X7;K0\nC;X8;K\"\"\n"
    "C;X1;Y3;K\"Ablo\"\nC;X2;K\"Ablo\"\nC;X3;K\"ground,friend\"\nC;X4;K0\n"
    "C;X5;K600\nC;X6;K0.4\nC;X7;K0.25\nC;X8;K\"\"\n"
    "C;X1;Y4;K\"Abtl\"\nC;X2;K\"Abtl\"\nC;X3;K\"ground,player,vuln,invu\"\nC;X4;K1000\nC;X8;K\"opeo\"\n"
    "E\n";
static char const runc_weapons_slk[] =
    "ID;PWXL;N;E\n"
    "C;X1;Y1;K\"unitWeapID\"\nC;X2;K\"weapsOn\"\nC;X3;K\"cool1\"\nC;X4;K\"dmgplus1\"\n"
    "C;X5;K\"dice1\"\nC;X6;K\"sides1\"\nC;X7;K\"atkType1\"\nC;X8;K\"weapTp1\"\n"
    "C;X1;Y2;K\"otrb\"\nC;X2;K1\nC;X3;K4\nC;X4;K22\n"
    "C;X5;K1\nC;X6;K5\nC;X7;K\"pierce\"\nC;X8;K\"missile\"\n"
    "E\n";

static struct {
    slkTestData_t *rows, *old, *weapon_rows, *old_weapons;
    float agi_bonus;
    bool loaded;
    uint32_t start; /* ms; when the swing under test began */
} runc;

static void runc_begin(void) {
    reset_entities();
    setup_test_world();
    level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[RUNC_FOE].playerType = kPlayerTypeHuman;
    memset(level.alliances, 0, sizeof(level.alliances));
    runc.agi_bonus = game.constants.agiAttackSpeedBonus, runc.loaded = game.constants.combatConstantsLoaded;
    game.constants.agiAttackSpeedBonus = 0.02f, game.constants.combatConstantsLoaded = true;
    runc.old = G_SetSLKRows("AbilityData", runc.rows = parse_slk_string(runc_abilities_slk));
    runc.old_weapons = G_SetSLKRows("UnitWeapons", runc.weapon_rows = parse_slk_string(runc_weapons_slk));
}

static void runc_end(void) {
    G_SetSLKRows("UnitWeapons", runc.old_weapons);
    free_slk_rows(runc.weapon_rows);
    G_SetSLKRows("AbilityData", runc.old);
    free_slk_rows(runc.rows);
    game.constants.agiAttackSpeedBonus = runc.agi_bonus, game.constants.combatConstantsLoaded = runc.loaded;
}

/* A unit of `player` on the ordinary thinker, without a weapon. */
static edict_t *runc_unit(uint32_t class_id, float x, uint32_t player) {
    edict_t *unit = alloc_test_unit(class_id, x, 0);
    unit->s.player = player;
    unit->svflags |= SVF_MONSTER;
    unit->stand = unit_stand; unit->die = unit_die; unit->think = monster_think;
    unit->collision = 16.0f;
    unit->targtype = TARG_GROUND;
    unit->health.value = unit->health.max_value = RUNC_LIFE;
    unit->unit_state->armor_value = 0;
    unit->animation_speed = 1.0f;
    unit->data.UnitWeapons = &runc_weapons;
    unit->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NONE);
    unit->unit_state->attack2 = MAKE(unitAttack_t, .type = ATK_NONE);
    gi.LinkEntity(unit);
    unit->stand(unit);
    return unit;
}

/* One frame; a swing that started without an animation gets runc_anim from its first frame. */
static void runc_frame(void) {
    level.time += FRAMETIME;
    level.framenum++;
    G_RunEntities();
    FILTER_EDICTS(unit, unit->inuse && unit->currentmove && unit->currentmove->proc == CAbilityAttack &&
                  unit->currentmove->endfunc && !unit->animation) {
        unit->animation = &runc_anim;
        unit->s.frame = runc_anim.interval[0];
    }
}

static uint32_t runc_ready(edict_t const *unit) { return unit->unit_state->attack_cooldown_end_time; }

/* Runs frames until `unit` begins another swing than the one whose cooldown ends at `last`. */
static bool runc_next_swing(edict_t *unit, uint32_t last) {
    FOR_LOOP(i, RUNC_WAIT) {
        runc_frame();
        if (runc_ready(unit) != last) return true;
    }
    return false;
}

/* The probe's Mountain King with `agi` agility, in the first moment of a swing at the Footman before him. */
static edict_t *runc_king(int32_t agi, edict_t **foe) {
    edict_t *king = runc_unit(MAKEFOURCC('H', 'm', 'k', 'g'), 0, 0);
    *foe = runc_unit(MAKEFOURCC('h', 'f', 'o', 'o'), 90.0f, RUNC_FOE);
    king->data.UnitBalance = &runc_balance;
    king->unit_state->hero.level = 1;
    king->unit_state->hero.str = runc_balance.strength, king->unit_state->hero.intel = runc_balance.intelligence;
    king->unit_state->hero.agi = runc_balance.agility;
    G_HeroSetBaseAttribute(king, 1, agi, true);
    king->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = WPN_NORMAL, .damageBase = RUNC_HIT, .numberOfDice = 1, .sidesPerDie = 1, .cooldown = RUNC_COOL, .damagePoint = RUNC_POINT, .backswingPoint = RUNC_BACK, .range = 100.0f, .targetsAllowed = WC3_TARGET_FLAG_GROUND);
    king->facing = 0.0f;
    order_attack(king, *foe);
    T_ASSERT(runc_next_swing(king, 0));
    runc.start = runc_ready(king) - (uint32_t)ceilf(RUNC_COOL / (1.0f + 0.02f * agi) * 1000.0f);
    return king;
}

/* Runs the frames up to `ms` after the swing began, and no thinker past it: a script's timer changes the unit there. */
static void runc_until(uint32_t ms) {
    while (level.time + FRAMETIME <= runc.start + ms) runc_frame();
    level.time = runc.start + ms;
}

/* `when` lies `want` ms after the swing began. */
#define RUNC_AT(when, want) do { \
        int32_t const at_ = (int32_t)((when) - runc.start); \
        if (abs(at_ - (want)) > RUNC_TOL) fprintf(stderr, "t_running_cooldown: %s at %d ms, 1.29.2 %d\n", #when, (int)at_, (int)(want)); \
        T_ASSERT(abs(at_ - (want)) <= RUNC_TOL); \
    } while (0)

/* "agiup": 20 to 120 agility at 0.5 s. The next swing began at 0.947 s and the one after it at 1.600 s. */
TEST(wc3_running_cooldown, more_agility_shortens_the_cooldown_under_way) {
    edict_t *foe, *king;
    runc_begin();
    king = runc_king(20, &foe);
    RUNC_AT(runc_ready(king), 1586);
    runc_until(500);
    G_HeroSetBaseAttribute(king, 1, 120, true);
    RUNC_AT(runc_ready(king), 947);
    T_ASSERT(runc_next_swing(king, runc_ready(king)));
    T_EQ(level.time, runc.start + 1000); /* the first frame at or after 0.947 s */
    RUNC_AT(runc_ready(king), 1600);
    runc_end();
}

/* "agidown": 120 to 20 agility at 0.3 s stretches it: the next swing began at 1.157 s, not at 0.653 s. */
TEST(wc3_running_cooldown, less_agility_stretches_the_cooldown_under_way) {
    edict_t *foe, *king;
    runc_begin();
    king = runc_king(120, &foe);
    RUNC_AT(runc_ready(king), 653);
    runc_until(300);
    G_HeroSetBaseAttribute(king, 1, 20, true);
    RUNC_AT(runc_ready(king), 1157);
    T_ASSERT(runc_next_swing(king, runc_ready(king)));
    T_EQ(level.time, runc.start + 1200);
    RUNC_AT(runc_ready(king), 2743);
    runc_end();
}

/* "windup": 20 to 120 agility at 0.1 s, before the damage point. The hit came at 0.162 s instead of 0.25 s and the next
 * swing at 0.712 s. */
TEST(wc3_running_cooldown, a_windup_follows_the_rate_too) {
    edict_t *foe, *king;
    uint32_t hit = 0;
    runc_begin();
    king = runc_king(20, &foe);
    RUNC_AT(king->unit_state->attack_hit_time, 250);
    runc_until(100);
    G_HeroSetBaseAttribute(king, 1, 120, true);
    RUNC_AT(king->unit_state->attack_hit_time, 162);
    RUNC_AT(runc_ready(king), 712);
    FOR_LOOP(i, RUNC_WAIT) {
        float const life = foe->health.value;
        runc_frame();
        if (life - foe->health.value < RUNC_HIT / 2) continue;
        hit = level.time;
        break;
    }
    T_EQ(hit, runc.start + 200); /* the first frame at or after 0.162 s */
    runc_end();
}

/* The probe's Footman is put out of reach after the hit. Says when (ms after the swing) the hero sets out after him. */
static uint32_t runc_sets_out(edict_t *king, edict_t *foe) {
    foe->s.origin2 = MAKE(vec2_t, .x = 500.0f);
    gi.LinkEntity(foe);
    FOR_LOOP(i, RUNC_WAIT) {
        runc_frame();
        if (king->currentmove && king->currentmove->travel) return level.time - runc.start;
    }
    return 0;
}

/* running-backswing.j: the hero walks after a target that left once his backswing is over. A change after the hit scales
 * that too: from 20 to 120 agility at 0.3 s, 1.29.2's set out at 0.49 s instead of 0.73 s, and from 120 to 20 at 0.15 s
 * at 0.53 s instead of 0.32 s. Our hit and backswing count from the frame. */
TEST(wc3_running_cooldown, the_backswing_follows_the_rate_too) {
    edict_t *foe, *king;
    uint32_t end;
    runc_begin();
    king = runc_king(20, &foe);
    runc_until(300);
    RUNC_AT(king->unit_state->attack_backswing_end_time, 300 + 464);
    T_EQ(runc_sets_out(king, foe), 800);

    king = runc_king(20, &foe);
    runc_until(300);
    G_HeroSetBaseAttribute(king, 1, 120, true);
    RUNC_AT(king->unit_state->attack_backswing_end_time, 300 + 191);
    T_EQ(runc_sets_out(king, foe), 500);

    king = runc_king(120, &foe);
    runc_until(200);
    end = king->unit_state->attack_backswing_end_time;
    T_ASSERT(end > level.time);
    int32_t const left = (int32_t)(end - level.time);
    G_HeroSetBaseAttribute(king, 1, 20, true);
    RUNC_AT(king->unit_state->attack_backswing_end_time, 200 + (int32_t)(left * 3.4f / 1.4f + 0.5f));
    runc_end();
}

/* A hero already walking after his target swings on arrival once the shortened cooldown is over: his walk counted the
 * old one down as well. */
TEST(wc3_running_cooldown, a_chase_swings_at_the_new_time) {
    edict_t *foe, *king;
    runc_begin();
    king = runc_king(20, &foe);
    runc_until(300);
    T_EQ(runc_sets_out(king, foe), 800);
    G_HeroSetBaseAttribute(king, 1, 120, true);
    RUNC_AT(runc_ready(king), 1124); /* 0.8 + 0.786 * 1.4 / 3.4 */
    foe->s.origin2 = MAKE(vec2_t, .x = king->s.origin.x + 90.0f, .y = king->s.origin.y);
    gi.LinkEntity(foe);
    T_ASSERT(runc_next_swing(king, runc_ready(king)));
    T_EQ(level.time, runc.start + 1200);
    runc_end();
}

/* "lust": a Bloodlust 1.1 s into the swing, +40 %: the next began at 1.478 s. Its end stretches the cooldown again, on the
 * frame that finds it gone. */
TEST(wc3_running_cooldown, a_buff_changes_the_cooldown_when_it_comes_and_goes) {
    edict_t *foe, *king;
    heroabilitystatus_t *lust;
    uint32_t ready;
    runc_begin();
    king = runc_king(20, &foe);
    runc_until(1100);
    lust = S_SpellApplyTimedStatus(king, "Bblo", 1, 60.0f);
    T_NOT_NULL(lust);
    RUNC_AT(runc_ready(king), 1478);
    T_ASSERT(runc_next_swing(king, runc_ready(king)));
    ready = runc_ready(king);
    unit_removestatus(king, lust, STATUS_REMOVE_SCRIPT);
    runc_frame();
    runc.start = level.time;
    RUNC_AT(runc_ready(king), (int32_t)((ready - level.time) * (1.4f + RUNC_LUST) / 1.4f + 0.5f));
    runc_end();
}

/* A rate that stays the same leaves the times alone, and so does a change once the cooldown has run out. */
TEST(wc3_running_cooldown, nothing_moves_without_a_change_or_a_running_cooldown) {
    edict_t *foe, *king;
    uint32_t ready;
    runc_begin();
    king = runc_king(20, &foe);
    ready = runc_ready(king);
    runc_until(600);
    G_HeroSetBaseAttribute(king, 1, 20, true);
    G_HeroSetBaseAttribute(king, 0, 60, true);
    T_EQ(runc_ready(king), ready);
    order_stop(king);
    runc_until(1700);
    G_HeroSetBaseAttribute(king, 1, 120, true);
    runc_frame();
    T_EQ(runc_ready(king), ready);
    runc_end();
}

static edict_t *runc_peon(void) { return runc_unit(MAKEFOURCC('o', 'p', 'e', 'o'), 32.0f, 0); }

/* An Orc Burrow with `aboard` Peons that has just shot. */
static edict_t *runc_burrow(uint32_t aboard) {
    edict_t *burrow = runc_unit(MAKEFOURCC('o', 't', 'r', 'b'), 0, 0);
    burrow->data.UnitAbilities = &runc_burrow_abilities;
    burrow->unit_state->attack1.cooldown = 4.0f;
    FOR_LOOP(i, aboard) T_ASSERT(S_CargoTryLoad(burrow, runc_peon()));
    runc.start = level.time;
    burrow->unit_state->attack_cooldown_end_time = level.time + (uint32_t)(4000 / (1 + aboard));
    return burrow;
}

/* "board" and "both": a shot every 4.0 s over one more than the Peons aboard. The second Peon came at 0.744 s and the next
 * shot at 1.581 s; with a second at 0.523 s and a third at 0.793 s it came at 1.329 s. */
TEST(wc3_running_cooldown, a_peon_that_boards_shortens_the_burrows_cooldown) {
    edict_t *burrow;
    runc_begin();
    burrow = runc_burrow(1);
    level.time = runc.start + 744;
    T_ASSERT(S_CargoTryLoad(burrow, runc_peon()));
    RUNC_AT(runc_ready(burrow), 1581);

    burrow = runc_burrow(1);
    level.time = runc.start + 523;
    T_ASSERT(S_CargoTryLoad(burrow, runc_peon()));
    level.time = runc.start + 793;
    T_ASSERT(S_CargoTryLoad(burrow, runc_peon()));
    RUNC_AT(runc_ready(burrow), 1329);
    runc_end();
}

/* "leave": one of two Peons gone 0.5 s after a shot stretches the rest of 1.333 s by a half, to 1.750 s. */
TEST(wc3_running_cooldown, a_peon_that_leaves_stretches_the_burrows_cooldown) {
    edict_t *burrow;
    runc_begin();
    burrow = runc_burrow(2);
    level.time = runc.start + 500;
    T_ASSERT(S_CargoUnloadAt(burrow, 1));
    RUNC_AT(runc_ready(burrow), 1750);
    runc_end();
}

/* "cdless": another cooldown for the weapon (BlzSetUnitAttackCooldown) counts from the next swing on. The one under way
 * still ended at 1.586 s, and the swing after it came 1.0 / 1.4 s later, at 2.300 s. */
TEST(wc3_running_cooldown, a_new_weapon_cooldown_waits_for_the_next_swing) {
    edict_t *foe, *king;
    runc_begin();
    king = runc_king(20, &foe);
    runc_until(500);
    king->unit_state->attack1.cooldown = 1.0f; /* as the native does */
    RUNC_AT(runc_ready(king), 1586);
    T_ASSERT(runc_next_swing(king, runc_ready(king)));
    T_EQ(level.time, runc.start + 1600);
    RUNC_AT(runc_ready(king), 2300);
    runc_end();
}
#endif
