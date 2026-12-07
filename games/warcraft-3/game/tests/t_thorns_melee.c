#ifdef BZ_TESTS
/*
 * t_thorns_melee.c — Thorns Aura, Spiked Carapace and Spiked Barricades return damage to melee attackers only.
 *
 * Retail 1.29.2 gives the Rifleman and the Flying Machine an `instant` weapon at range 400 and 500
 * (Units\UnitWeapons.slk), and the three tooltips promise the return to melee attackers. The gate accepted every
 * instant weapon, so a Rifleman lost life on each shot. Covered, through the real hit resolver: a Footman-shaped
 * attacker (normal, range 90) and an instant weapon in melee range take the return, a Rifleman-shaped attacker
 * (instant, range 400) takes none, against a Thorns-covered unit, a Spiked Carapace unit and a Spiked Barricades
 * building.
 */
#include "test.h"
#include "../skills/s_skills.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
slkTestData_t *parse_slk_string(char const *);
void free_slk_rows(slkTestData_t *);

static cstring_t thorns_classic_cvar(cstring_t name, cstring_t fallback) {
    return !strcmp(name, "wc3_spiked_barricades_modern") ? "0" : fallback;
}

/* Player 0 defends, player 1 attacks, and they are enemies. */
static void thorns_world(void) {
    reset_entities(); setup_test_world(); level.time = 0;
    memset(level.alliances, 0, sizeof(level.alliances));
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
}

static edict_t *thorns_unit(uint32_t class_id, float x, uint32_t player) {
    edict_t *ent = alloc_test_unit(class_id, x, 0);
    ent->s.player = player; ent->svflags |= SVF_MONSTER; ent->targtype = TARG_GROUND;
    ent->health.value = ent->health.max_value = 500;
    ent->unit_state->armor_value = 0;
    ent->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = WPN_NORMAL, .range = 90.0f);
    ent->unit_state->attack2 = MAKE(unitAttack_t, .type = ATK_NONE);
    return ent;
}

/* One 100-damage hit of player 1's unit with the given weapon; returns the life the attacker lost to it. */
static float thorns_hit(edict_t *target, weaponType_t weapon, float range) {
    edict_t *attacker = thorns_unit(MAKEFOURCC('h','r','i','f'), 200, 1);
    float const before = target->health.value;
    attacker->unit_state->attack1.weapon = weapon;
    attacker->unit_state->attack1.range = range;
    S_ResolveAttackHit(attacker, target, 100);
    if (target->health.value >= before) return -1.0f; /* the hit itself must land, or the test proves nothing */
    return 500.0f - attacker->health.value;
}

TEST(wc3_thorns_melee, thorns_aura_spares_a_ranged_instant_attacker) {
    static char const slk[] =
        "ID;PWXL;N;EBB;Y2;X4\n"
        "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"Area1\"\nC;Y1;X4;K\"DataA1\"\n"
        "C;Y2;X1;K\"AEah\"\nC;Y2;X2;K\"AEah\"\nC;Y2;X3;K\"900\"\nC;Y2;X4;K\"0.25\"\nE\n";
    slkTestData_t *rows = parse_slk_string(slk), *old = G_SetSLKRows("AbilityData", rows);
    edict_t *keeper, *target, *rifle;
    thorns_world();
    keeper = thorns_unit(MAKEFOURCC('E','k','e','e'), 0, 0);
    keeper->unit_state->ranks[0] = MAKE(heroability_t, .code = MAKEFOURCC('A','E','a','h'), .level = 1);
    target = thorns_unit(MAKEFOURCC('h','f','o','o'), 100, 0);

    T_FEQ(thorns_hit(target, WPN_NORMAL, 90.0f), 25.0f, 0.001f);   /* Footman */
    T_FEQ(thorns_hit(target, WPN_INSTANT, 100.0f), 25.0f, 0.001f); /* an instant weapon in melee range */
    T_FEQ(thorns_hit(target, WPN_INSTANT, 400.0f), 0.0f, 0.001f);  /* Rifleman */
    T_FEQ(thorns_hit(target, WPN_MISSILE, 500.0f), 0.0f, 0.001f);  /* Archer */

    rifle = thorns_unit(MAKEFOURCC('h','r','i','f'), 200, 1);
    T_FEQ(S_ThornsDamageReturn(target, rifle, 100.0f), 25.0f, 0.001f);
    rifle->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_PIERCE, .weapon = WPN_INSTANT, .range = 400.0f);
    T_FEQ(S_ThornsDamageReturn(target, rifle, 100.0f), 0.0f, 0.001f);

    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

TEST(wc3_thorns_melee, spiked_carapace_spares_a_ranged_instant_attacker) {
    static char const slk[] =
        "ID;PWXL;N;EBB;Y2;X6\n"
        "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"DataA1\"\n"
        "C;Y1;X4;K\"DataB1\"\nC;Y1;X5;K\"DataC1\"\nC;Y1;X6;K\"levels\"\n"
        "C;Y2;X1;K\"AUts\"\nC;Y2;X2;K\"AUts\"\nC;Y2;X3;K0.40\n"
        "C;Y2;X4;K0\nC;Y2;X5;K0\nC;Y2;X6;K1\nE\n";
    static UnitAbilities_t const abilities = { .abilList = "AUts" };
    slkTestData_t *rows = parse_slk_string(slk), *old = G_SetSLKRows("AbilityData", rows);
    edict_t *lord;
    thorns_world();
    lord = thorns_unit(MAKEFOURCC('n','t','r','d'), 100, 0);
    lord->data.UnitAbilities = (UnitAbilities_t *)&abilities;
    T_FEQ(S_SpikedCarapaceDamageReturn(lord, 100.0f), 40.0f, 0.001f);

    T_FEQ(thorns_hit(lord, WPN_NORMAL, 90.0f), 40.0f, 0.001f);
    T_FEQ(thorns_hit(lord, WPN_INSTANT, 100.0f), 40.0f, 0.001f);
    T_FEQ(thorns_hit(lord, WPN_INSTANT, 400.0f), 0.0f, 0.001f);

    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

TEST(wc3_thorns_melee, spiked_barricades_spare_a_ranged_instant_attacker) {
    static char const upgrades[] =
        "ID;PWXL;N;E\nB;X5;Y2;D0\n"
        "C;X1;Y1;K\"upgradeid\"\nC;X2;K\"maxlevel\"\nC;X3;K\"effect1\"\nC;X4;K\"base1\"\nC;X5;K\"mod1\"\n"
        "C;X1;Y2;K\"Rosp\"\nC;X2;K3\nC;X3;K\"rspi\"\nC;X4;K7\nC;X5;K6\nE\n";
    static UnitBalance_t const balance = { .upgrades = "Rosp" };
    slkTestData_t *rows = parse_slk_string(upgrades), *old = G_SetSLKRows("UpgradeData", rows);
    cstring_t (*previous)(cstring_t, cstring_t) = gi.CvarString;
    gameClient_t *owner = &game.clients[0];
    edict_t *burrow;
    thorns_world();
    gi.CvarString = thorns_classic_cvar;
    memset(owner->tech, 0, sizeof(owner->tech));
    burrow = thorns_unit(MAKEFOURCC('o','t','r','b'), 100, owner->ps.number);
    burrow->s.flags |= EF_BUILDING;
    burrow->targtype = TARG_STRUCTURE;
    burrow->data.UnitBalance = (UnitBalance_t *)&balance;
    G_SetPlayerTechResearched(owner, MAKEFOURCC('R','o','s','p'), 1);
    T_FEQ(S_SpikedBarricadesDamageReturn(burrow, 100.0f), 7.0f, 0.001f);

    T_FEQ(thorns_hit(burrow, WPN_NORMAL, 90.0f), 7.0f, 0.001f);
    T_FEQ(thorns_hit(burrow, WPN_INSTANT, 100.0f), 7.0f, 0.001f);
    T_FEQ(thorns_hit(burrow, WPN_INSTANT, 400.0f), 0.0f, 0.001f);

    G_SetPlayerTechResearched(owner, MAKEFOURCC('R','o','s','p'), 0);
    gi.CvarString = previous;
    G_SetSLKRows("UpgradeData", old);
    free_slk_rows(rows);
}
#endif
