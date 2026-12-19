#ifdef BZ_TESTS
/*
 * t_magic_attack_immune.c — a weapon of attack type Magic against a spell-immune unit.
 *
 * MiscGame's MagicImmunesResistDamage=1 makes attack type Magic magical damage, which does nothing to a spell-immune
 * unit: Priests, Sorceresses, Necromancers, Banshees and Destroyers cannot hurt Dryads, Spell Breakers, Faerie
 * Dragons and Destroyers, and do not attack them. Covered: the hit deals 0 (melee/instant and missile routes), the
 * unit refuses the target as an order, as an acquisition and as an attack already running when Anti-magic Shell
 * lands, a unit with a second non-magic attack uses that one, a plain target still takes the magic attack, and
 * MagicImmunesResistDamage=0 lets the magic attack through.
 */
#include "test.h"
#include "../skills/s_skills.h"

bool run_test_jass(cstring_t src);
void reset_entities(void);
void setup_test_world(void);
slkTestData_t *parse_slk_string(char const *);
void free_slk_rows(slkTestData_t *);

/* A Neutral Hostile mage (hfoo carrying a Priest-shaped attack: Magic, 600 range, weapsOn as given) and a foe of
 * player 0 150 away, unarmored and of defense type small, so Magic takes 1.25 and Pierce 2.0 of the base damage. */
typedef struct { slkTestData_t *rows, *old; edict_t *mage, *foe; bool ok; } magicFix_t;

static UnitAbilities_t const magic_immune_abilities = { .abilList = "Amim" }; /* the Dryad's and Spell Breaker's passive */

static void magic_setup(magicFix_t *fix, bool second_attack) {
    static char const one[] =
        "ID;PWXL;N;EBB;Y3;X5\n"
        "C;Y1;X1;K\"unitWeapID\"\nC;Y1;X2;K\"acquire\"\nC;Y1;X3;K\"weapsOn\"\nC;Y1;X4;K\"dice1\"\nC;Y1;X5;K\"dice2\"\n"
        "C;Y2;X1;K\"hfoo\"\nC;Y2;X2;K600\nC;Y2;X3;K1\nC;Y2;X4;K1\n"
        "C;Y3;X1;K\"hpea\"\nC;Y3;X2;K0\nC;Y3;X3;K0\nE\n";
    static char const two[] =
        "ID;PWXL;N;EBB;Y3;X5\n"
        "C;Y1;X1;K\"unitWeapID\"\nC;Y1;X2;K\"acquire\"\nC;Y1;X3;K\"weapsOn\"\nC;Y1;X4;K\"dice1\"\nC;Y1;X5;K\"dice2\"\n"
        "C;Y2;X1;K\"hfoo\"\nC;Y2;X2;K600\nC;Y2;X3;K3\nC;Y2;X4;K1\nC;Y2;X5;K1\n"
        "C;Y3;X1;K\"hpea\"\nC;Y3;X2;K0\nC;Y3;X3;K0\nE\n";
    /* A damage point of 0 never fires: the swing's timer only calls the hit when it runs down from above 0. */
    unitAttack_t const magic = { .type = ATK_MAGIC, .weapon = WPN_INSTANT, .range = 600.0f, .cooldown = 1.0f, .damageBase = 20,
        .damagePoint = 0.3f, .targetsAllowed = WC3_TARGET_FLAG_GROUND | WC3_TARGET_FLAG_AIR | WC3_TARGET_FLAG_STRUCTURE | WC3_TARGET_FLAG_DEBRIS };
    reset_entities(); setup_test_world(); level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[PLAYER_NEUTRAL_AGGRESSIVE].playerType = kPlayerTypeNeutral;
    fix->rows = parse_slk_string(second_attack ? two : one); fix->old = G_SetSLKRows("UnitWeapons", fix->rows);
    fix->mage = fix->foe = NULL;
    fix->ok = run_test_jass(
        "function main takes nothing returns nothing\n"
        "  call CreateUnit(Player(24), 'hfoo', 0.0, 0.0, 0.0)\n" /* Neutral Hostile on every map (#899) */
        "  call CreateUnit(Player(0), 'hpea', 150.0, 0.0, 0.0)\n"
        "endfunction\n");
    FILTER_EDICTS(ent, ent->inuse && ent->class_id == MAKEFOURCC('h','f','o','o')) fix->mage = ent;
    FILTER_EDICTS(ent, ent->inuse && ent->class_id == MAKEFOURCC('h','p','e','a')) fix->foe = ent;
    if (!fix->mage || !fix->foe) return;
    /* The synthetic weapon rows carry only acquire and weapsOn: the attacks are written here. */
    fix->mage->unit_state->attack1 = magic;
    fix->mage->unit_state->attack2 = MAKE(unitAttack_t, .type = ATK_NONE);
    if (second_attack) {
        fix->mage->unit_state->attack2 = magic;
        fix->mage->unit_state->attack2.type = ATK_PIERCE;
    }
    fix->foe->targtype = TARG_GROUND;
    fix->foe->unit_state->defense_type = 0;
    fix->foe->unit_state->armor_value = 0.0f;
    fix->foe->unit_state->attack1.type = fix->foe->unit_state->attack2.type = ATK_NONE;
}

static void magic_done(magicFix_t *fix) {
    G_SetSLKRows("UnitWeapons", fix->old); free_slk_rows(fix->rows);
    reset_entities(); setup_test_world();
}

/* Seconds of the real scheduler: the staggered 300 ms acquisition scan and the attack's own think both run. */
static void magic_run_seconds(uint32_t seconds) {
    FOR_LOOP(i, seconds * 1000 / FRAMETIME) {
        level.time += FRAMETIME;
        G_RunEntities();
    }
}

static bool magic_attacks(magicFix_t const *fix) {
    return fix->mage->goalentity == fix->foe && fix->mage->currentmove && fix->mage->currentmove->proc == CAbilityAttack;
}

/* The hit itself: what damage_target (melee, instant) and a missile's impact (the type snapshotted at launch) work
 * out, and what the target's life shows after the hit is resolved. */
TEST(wc3_magic_attack_immune, magic_hit_deals_nothing_to_a_spell_immune_unit) {
    magicFix_t fix;
    bool const old_loaded = game.constants.combatConstantsLoaded;
    game.constants.combatConstantsLoaded = false; /* the stock tables: MagicImmunesResistDamage=1 */
    magic_setup(&fix, false);
    T_ASSERT(fix.ok && fix.mage && fix.foe);
    if (fix.mage && fix.foe) {
        float const life = fix.foe->health.value;
        T_EQ(G_AttackDamage(fix.mage, fix.foe, 100), 125); /* a plain unit: Magic against small */
        T_ASSERT(S_AttackHitAllowed(fix.mage, fix.foe, fix.foe));
        fix.foe->data.UnitAbilities = &magic_immune_abilities;
        T_ASSERT(S_UnitSpellImmune(fix.foe));
        T_ASSERT(!S_AttackHitAllowed(fix.mage, fix.foe, fix.foe)); /* the gate of splash and pass-through victims */
        T_EQ(G_AttackDamage(fix.mage, fix.foe, 100), 0);
        T_EQ(G_AttackDamageWithType(fix.mage, fix.foe, 100, ATK_MAGIC), 0);
        T_EQ(G_AttackDamageWithType(fix.mage, fix.foe, 100, ATK_PIERCE), 200); /* immunity stops Magic only */
        S_ResolveAttackHit(fix.mage, fix.foe, G_AttackDamageWithType(fix.mage, fix.foe, 100, ATK_MAGIC));
        T_FEQ(fix.foe->health.value, life, 0.001f);
        T_ASSERT(!S_AttackCanTarget(fix.mage, fix.foe)); /* an Attack order on it is refused */
    }
    magic_done(&fix);
    game.constants.combatConstantsLoaded = old_loaded;
}

/* An idle magic attacker ignores the immune unit beside it, and takes it once the immunity is gone. */
TEST(wc3_magic_attack_immune, magic_attacker_does_not_acquire_a_spell_immune_unit) {
    magicFix_t fix;
    bool const old_loaded = game.constants.combatConstantsLoaded;
    game.constants.combatConstantsLoaded = false;
    magic_setup(&fix, false);
    T_ASSERT(fix.ok && fix.mage && fix.foe);
    if (fix.mage && fix.foe) {
        float const life = fix.foe->health.value;
        fix.foe->data.UnitAbilities = &magic_immune_abilities;
        T_ASSERT(!S_AttackCanAutoAcquire(fix.mage, fix.foe));
        magic_run_seconds(3);
        T_ASSERT(!magic_attacks(&fix));
        T_FEQ(fix.foe->health.value, life, 0.001f);
        fix.foe->data.UnitAbilities = NULL;
        magic_run_seconds(3);
        T_ASSERT(magic_attacks(&fix));
        T_ASSERT(fix.foe->health.value < life); /* a plain target takes the magic attack as before */
    }
    magic_done(&fix);
    game.constants.combatConstantsLoaded = old_loaded;
}

/* Temporary immunity follows the same rule: Anti-magic Shell (Bams) on the target ends the attack already running. */
TEST(wc3_magic_attack_immune, anti_magic_shell_ends_a_running_magic_attack) {
    magicFix_t fix;
    bool const old_loaded = game.constants.combatConstantsLoaded;
    game.constants.combatConstantsLoaded = false;
    magic_setup(&fix, false);
    T_ASSERT(fix.ok && fix.mage && fix.foe);
    if (fix.mage && fix.foe) {
        float life;
        magic_run_seconds(1);
        T_ASSERT(magic_attacks(&fix));
        T_ASSERT(unit_addtimedstatus(fix.foe, "Bams", 1, 60.0f));
        T_ASSERT(S_UnitSpellImmune(fix.foe));
        magic_run_seconds(1); /* the swing in progress may still land or be dropped; after it nothing does */
        life = fix.foe->health.value;
        magic_run_seconds(3);
        T_ASSERT(!magic_attacks(&fix));
        T_FEQ(fix.foe->health.value, life, 0.001f);
    }
    magic_done(&fix);
    game.constants.combatConstantsLoaded = old_loaded;
}

/* Two enabled attacks, Magic then Pierce, both allowed on ground: against an immune unit the Pierce one is the
 * weapon (target legality, the selected profile and the damage agree); against a plain unit attack 1 stays. */
TEST(wc3_magic_attack_immune, second_non_magic_attack_is_used_on_a_spell_immune_unit) {
    magicFix_t fix;
    bool const old_loaded = game.constants.combatConstantsLoaded;
    game.constants.combatConstantsLoaded = false;
    magic_setup(&fix, true);
    T_ASSERT(fix.ok && fix.mage && fix.foe);
    if (fix.mage && fix.foe) {
        float const life = fix.foe->health.value;
        T_ASSERT(S_AttackWeapon(fix.mage, fix.foe) == &fix.mage->unit_state->attack1);
        T_EQ(G_AttackDamage(fix.mage, fix.foe, 100), 125);
        fix.foe->data.UnitAbilities = &magic_immune_abilities;
        T_ASSERT(S_AttackCanTarget(fix.mage, fix.foe));
        T_ASSERT(S_AttackWeapon(fix.mage, fix.foe) == &fix.mage->unit_state->attack2);
        T_EQ(G_AttackDamage(fix.mage, fix.foe, 100), 200);
        magic_run_seconds(3);
        T_ASSERT(magic_attacks(&fix));
        T_ASSERT(fix.foe->health.value < life);
    }
    magic_done(&fix);
    game.constants.combatConstantsLoaded = old_loaded;
}

/* A map's MagicImmunesResistDamage=0: the damage type alone decides, and a weapon's is NORMAL, so the Magic attack
 * hurts an immune unit and may be ordered on it. */
TEST(wc3_magic_attack_immune, map_misc_flag_zero_lets_magic_attacks_through) {
    magicFix_t fix;
    __typeof__(game.constants) const old = game.constants;
    magic_setup(&fix, false);
    T_ASSERT(fix.ok && fix.mage && fix.foe);
    if (fix.mage && fix.foe) {
        fix.foe->data.UnitAbilities = &magic_immune_abilities;
        game.constants.combatConstantsLoaded = true;
        game.constants.defenseArmor = 0.06f;
        game.constants.damageBonus[ATK_MAGIC][0] = 1.5f; /* non-stock, so the stock table cannot answer */
        game.constants.magicImmuneResist = true;
        T_EQ(G_AttackDamage(fix.mage, fix.foe, 100), 0);
        T_ASSERT(!S_AttackCanTarget(fix.mage, fix.foe));
        game.constants.magicImmuneResist = false;
        T_EQ(G_AttackDamage(fix.mage, fix.foe, 100), 150);
        T_ASSERT(S_AttackCanTarget(fix.mage, fix.foe));
    }
    game.constants = old;
    magic_done(&fix);
}
#endif
