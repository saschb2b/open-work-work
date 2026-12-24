#ifdef BZ_TESTS
/*
 * t_aura_families.c -- every aura family but the regeneration ones keeps one schedule (#3123), as 1.29.2 does in
 * tools/parity/probes/aura-ends.j and aura-ends-dead.j: given at 1.0 s it helps from 1.55 s, and one application lasts
 * 4 s whatever becomes of the ability, its carrier or the distance.
 */
#include "t_utils.h"

#define AUF_START 1000 // milliseconds; the carriers get their auras
#define AUF_FIRST (AUF_START + 600) // the first check, seen with its frame
#define AUF_END (AUF_FIRST + 4000) // one application's end
#define AUF_RENEWAL (AUF_FIRST + 1500) // the fourth check, which helps units already in reach again
#define AUF_APART 3000.0f // world units between two pairs, past every Area below

static float auf_slow(edict_t *unit) { return S_SlowAuraMoveReduction(unit); }
static float auf_thorns(edict_t *unit) { return S_ThornsMeleeDamageReturn(unit, 1.0f); }

/* Attack auras name both weapons (DataB, DataC). */
static struct {
    cstring_t code, buff;
    float a, b, c;
    float (*value)(edict_t *);
    bool enemy;
} const auf_family[] = {
    { "AHad", "BHad", 1.5f, 0.0f, 0.0f, S_DevotionArmorBonus },
    { "AUau", "BUau", 0.1f, 0.5f, 0.0f, S_UnholyMoveBonus },
    { "AHab", "BHab", 0.75f, 0.0f, 0.0f, S_BrillianceManaRegen },
    { "AOae", "BOae", 0.1f, 0.05f, 0.0f, S_EnduranceMoveBonus },
    { "AUav", "BUav", 0.15f, 0.0f, 0.0f, S_VampiricLifeSteal },
    { "AEar", "BEar", 0.12f, 1.0f, 1.0f, S_TrueshotAttackBonus },
    { "AEah", "BEah", 0.3f, 0.0f, 0.0f, auf_thorns },
    { "ACac", "BOac", 0.1f, 1.0f, 1.0f, S_CommandAuraAttackBonus },
    { "Aakb", "Bakb", 0.1f, 1.0f, 1.0f, S_WarDrumsAttackBonus },
    { "Aasl", "Basl", 0.6f, 0.5f, 0.0f, auf_slow, true },
};
enum { AUF_COUNT = sizeof(auf_family) / sizeof(*auf_family) };

typedef struct {
    edict_t *carrier, *helped;
} aufPair_t;

static slkTestData_t *auf_rows, *auf_old;

static void auf_begin(void) {
    static char slk[4096];
    int used = snprintf(slk, sizeof(slk), "ID;PWXL;N;EBB;Y%d;X9\n"
        "C;Y1;X1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"Area1\"\nC;X5;K\"targs1\"\nC;X6;K\"DataA1\"\n"
        "C;X7;K\"DataB1\"\nC;X8;K\"DataC1\"\nC;X9;K\"BuffID1\"\n", AUF_COUNT + 1);
    FOR_LOOP(i, AUF_COUNT)
        used += snprintf(slk + used, sizeof(slk) - used, "C;Y%u;X1;K\"%s\"\nC;X2;K\"%s\"\nC;X3;K1\nC;X4;K900\n"
            "C;X5;K\"ground,vuln,invu,%s\"\nC;X6;K%.3f\nC;X7;K%.3f\nC;X8;K%.3f\nC;X9;K\"%s\"\n", (unsigned)i + 2,
            auf_family[i].code, auf_family[i].code, auf_family[i].enemy ? "enemy" : "friend,self", auf_family[i].a,
            auf_family[i].b, auf_family[i].c, auf_family[i].buff);
    snprintf(slk + used, sizeof(slk) - used, "E\n");
    auf_rows = parse_slk_string(slk);
    auf_old = G_SetSLKRows("AbilityData", auf_rows);
    reset_entities();
    setup_test_world();
}

static void auf_done(void) {
    G_SetSLKRows("AbilityData", auf_old);
    free_slk_rows(auf_rows);
}

static void auf_time(uint32_t time) {
    level.framenum++;
    level.time = time;
}

/* The fixture has no UnitWeapons.slk, so a load leaves a unit without its row, too. */
static void auf_arm(edict_t *unit) {
    static UnitWeapons_t const weapons = { .attacksEnabled = 1 };
    unit->data.UnitWeapons = &weapons;
}

static edict_t *auf_unit(uint32_t player, float x, float y) {
    edict_t *unit = alloc_test_unit(FS_SLKKey("hfoo"), x, y);
    unit->svflags |= SVF_MONSTER;
    unit->targtype = TARG_GROUND;
    unit->s.player = player;
    unit->health.value = unit->health.max_value = 500.0f;
    unit->mana.value = unit->mana.max_value = 100.0f;
    unit->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = WPN_NORMAL, .range = 90.0f);
    auf_arm(unit);
    return unit;
}

static aufPair_t auf_pair(uint32_t family, uint32_t row) {
    float const x = AUF_APART * (float)family, y = AUF_APART * (float)row;
    return MAKE(aufPair_t, .carrier = auf_unit(0, x, y),
                .helped = auf_unit(auf_family[family].enemy ? 1 : 0, x + 200.0f, y));
}

static void auf_give(aufPair_t const *pair, uint32_t family) {
    T_ASSERT(G_ActorAddSkill(pair->carrier, FS_SLKKey(auf_family[family].code)));
}

/* The number and the buff of one family, on the unit the pair's carrier helps. */
static void auf_helps(edict_t *unit, uint32_t family, bool want) {
    float const value = auf_family[family].value(unit);
    bool const buff = S_UnitHasAuraBuff(unit, FS_SLKKey(auf_family[family].buff));
    if (buff != want || (value != 0.0f) != want)
        printf("  %s at %u: value %.3f, buff %d\n", auf_family[family].code, (unsigned)level.time, value, buff);
    T_FEQ(value, want ? auf_family[family].a : 0.0f, 0.001f);
    T_EQ(buff, want);
}

TEST(wc3_aura_families, help_begins_half_a_second_late_and_lasts_four_past_the_ability) {
    aufPair_t pair[AUF_COUNT];
    auf_begin();
    auf_time(AUF_START);
    FOR_LOOP(i, AUF_COUNT) pair[i] = auf_pair(i, 0), auf_give(pair + i, i);
    FOR_LOOP(i, AUF_COUNT) auf_helps(pair[i].helped, i, false);
    auf_time(AUF_FIRST - FRAMETIME);
    FOR_LOOP(i, AUF_COUNT) auf_helps(pair[i].helped, i, false);
    auf_time(AUF_FIRST);
    FOR_LOOP(i, AUF_COUNT) auf_helps(pair[i].helped, i, true);
    FOR_LOOP(i, AUF_COUNT) T_ASSERT(G_ActorRemoveSkill(pair[i].carrier, FS_SLKKey(auf_family[i].code)));
    auf_time(AUF_FIRST + FRAMETIME);
    FOR_LOOP(i, AUF_COUNT) auf_helps(pair[i].helped, i, true);
    auf_time(AUF_END - FRAMETIME);
    FOR_LOOP(i, AUF_COUNT) auf_helps(pair[i].helped, i, true);
    auf_time(AUF_END);
    FOR_LOOP(i, AUF_COUNT) auf_helps(pair[i].helped, i, false);
    auf_done();
}

/* Killed, removed or invisible, the carrier's last help runs on for its 4 s, and so it does on a unit that walked off. */
static void auf_fate(edict_t *carrier, edict_t *helped, uint32_t fate) {
    if (fate == 0) carrier->health.value = 0.0f, carrier->svflags |= SVF_DEADMONSTER;
    if (fate == 1) G_FreeEdict(carrier);
    if (fate == 2) unit_addtimedstatus(carrier, "Binv", 1, 60.0f), carrier->s.renderfx |= RF_HIDDEN;
    if (fate == 3) helped->s.origin2.y += 1200.0f;
}

TEST(wc3_aura_families, help_outlives_whatever_becomes_of_its_source) {
    enum { FATES = 4 };
    aufPair_t pair[AUF_COUNT][FATES];
    auf_begin();
    auf_time(AUF_START);
    FOR_LOOP(i, AUF_COUNT) FOR_LOOP(f, FATES) pair[i][f] = auf_pair(i, f), auf_give(pair[i] + f, i);
    auf_time(AUF_FIRST);
    FOR_LOOP(i, AUF_COUNT) FOR_LOOP(f, FATES) auf_helps(pair[i][f].helped, i, true);
    FOR_LOOP(i, AUF_COUNT) FOR_LOOP(f, FATES) auf_fate(pair[i][f].carrier, pair[i][f].helped, f);
    for (uint32_t time = AUF_FIRST; time < AUF_END; time += FRAMETIME) {
        auf_time(time);
        FOR_LOOP(i, AUF_COUNT) FOR_LOOP(f, FATES) auf_helps(pair[i][f].helped, i, true);
    }
    auf_time(AUF_END);
    FOR_LOOP(i, AUF_COUNT) FOR_LOOP(f, FATES) auf_helps(pair[i][f].helped, i, false);
    auf_done();
}

/* A carrier paused or hidden by ShowUnit goes on, and an invisible unit is helped: every family, as 1.29.2 has it. */
TEST(wc3_aura_families, hidden_carriers_give_and_invisible_units_take) {
    enum { WAYS = 3 };
    aufPair_t pair[AUF_COUNT][WAYS];
    auf_begin();
    auf_time(AUF_START);
    FOR_LOOP(i, AUF_COUNT) FOR_LOOP(w, WAYS) pair[i][w] = auf_pair(i, w), auf_give(pair[i] + w, i);
    FOR_LOOP(i, AUF_COUNT) {
        G_SetUnitFlag(pair[i][0].carrier, UNIT_FLAG_SCRIPT_HIDDEN, true); /* ShowUnit(carrier, false) */
        pair[i][0].carrier->s.renderfx |= RF_HIDDEN;
        G_PauseUnit(pair[i][1].carrier, true);
        T_ASSERT(unit_addtimedstatus(pair[i][2].helped, "Binv", 1, 60.0f));
        pair[i][2].helped->s.renderfx |= RF_HIDDEN;
    }
    auf_time(AUF_FIRST);
    FOR_LOOP(i, AUF_COUNT) FOR_LOOP(w, WAYS) auf_helps(pair[i][w].helped, i, true);
    for (uint32_t time = AUF_FIRST; time <= AUF_END + 4000; time += FRAMETIME) {
        auf_time(time);
        auf_helps(pair[0][0].helped, 0, true);
    }
    FOR_LOOP(i, AUF_COUNT) FOR_LOOP(w, WAYS) auf_helps(pair[i][w].helped, i, true);
    auf_done();
}

/* UnitRemoveBuffs at 1.8 s: nothing until the source's renewal, 2 s after its first check (1.29.2: back at 3.05 s). */
TEST(wc3_aura_families, removed_buffs_come_back_at_the_next_renewal) {
    aufPair_t pair[AUF_COUNT];
    auf_begin();
    auf_time(AUF_START);
    FOR_LOOP(i, AUF_COUNT) pair[i] = auf_pair(i, 0), auf_give(pair + i, i);
    auf_time(AUF_FIRST);
    FOR_LOOP(i, AUF_COUNT) auf_helps(pair[i].helped, i, true);
    auf_time(1800);
    FOR_LOOP(i, AUF_COUNT) S_RemoveAuraBuffs(pair[i].helped, !auf_family[i].enemy);
    for (uint32_t time = 1800; time < AUF_RENEWAL; time += FRAMETIME) {
        auf_time(time);
        FOR_LOOP(i, AUF_COUNT) auf_helps(pair[i].helped, i, false);
    }
    auf_time(AUF_RENEWAL);
    FOR_LOOP(i, AUF_COUNT) auf_helps(pair[i].helped, i, true);
    auf_done();
}

/* The panel of a selected unit is drawn anew as help begins and as it ends, with nobody asking for a number. */
TEST(wc3_aura_families, the_selected_units_panel_follows_the_help) {
    gameClient_t *client = game.clients;
    auf_begin();
    client->connected = true;
    client->ps.number = 0;
    auf_time(AUF_START);
    aufPair_t const pair = auf_pair(0, 0);
    auf_give(&pair, 0);
    G_SelectEntity(client, pair.helped);
    S_UpdateUnitPassiveEffects(pair.helped);
    client->infopanel.count = 1;
    client->infopanel.entity = pair.helped->s.number;
    auf_time(AUF_FIRST - FRAMETIME);
    S_UpdateUnitPassiveEffects(pair.helped);
    T_EQ(client->infopanel.entity, pair.helped->s.number);
    auf_time(AUF_FIRST);
    S_UpdateUnitPassiveEffects(pair.helped);
    T_EQ(client->infopanel.entity, UINT32_MAX);
    G_FreeEdict(pair.carrier);
    client->infopanel.entity = pair.helped->s.number;
    auf_time(AUF_END - FRAMETIME);
    S_UpdateUnitPassiveEffects(pair.helped);
    T_EQ(client->infopanel.entity, pair.helped->s.number);
    auf_time(AUF_END);
    S_UpdateUnitPassiveEffects(pair.helped);
    T_EQ(client->infopanel.entity, UINT32_MAX);
    auf_done();
}

/* Saved between two carriers' first checks: help that runs ends when it would have, and the later check still comes. */
TEST(wc3_aura_families, a_save_keeps_every_clock_and_every_help) {
    cstring_t file = Test_TempPath("aura-families.sav");
    aufPair_t runs[AUF_COUNT], waits[AUF_COUNT];
    auf_begin();
    auf_time(AUF_START);
    FOR_LOOP(i, AUF_COUNT) runs[i] = auf_pair(i, 0), waits[i] = auf_pair(i, 1), auf_give(runs + i, i);
    auf_time(AUF_FIRST);
    FOR_LOOP(i, AUF_COUNT) auf_helps(runs[i].helped, i, true);
    FOR_LOOP(i, AUF_COUNT) G_FreeEdict(runs[i].carrier), auf_give(waits + i, i);
    T_ASSERT(WriteGame(file));
    auf_time(AUF_END);
    FOR_LOOP(i, AUF_COUNT) auf_helps(runs[i].helped, i, false), auf_helps(waits[i].helped, i, true);
    T_ASSERT(ReadGame(file));
    FOR_LOOP(i, AUF_COUNT) auf_arm(runs[i].helped), auf_arm(waits[i].helped);
    auf_time(AUF_FIRST + 500);
    FOR_LOOP(i, AUF_COUNT) auf_helps(runs[i].helped, i, true), auf_helps(waits[i].helped, i, false);
    auf_time(AUF_FIRST + 600);
    FOR_LOOP(i, AUF_COUNT) auf_helps(waits[i].helped, i, true);
    auf_time(AUF_END - FRAMETIME);
    FOR_LOOP(i, AUF_COUNT) auf_helps(runs[i].helped, i, true);
    auf_time(AUF_END);
    FOR_LOOP(i, AUF_COUNT) auf_helps(runs[i].helped, i, false), auf_helps(waits[i].helped, i, true);
    auf_done();
}

/* A carrier learns two families, loses one and gets it again: each has its own clock. */
TEST(wc3_aura_families, each_family_of_one_carrier_keeps_its_own_clock) {
    auf_begin();
    auf_time(AUF_START);
    aufPair_t const pair = auf_pair(0, 0);
    auf_give(&pair, 0);
    auf_time(AUF_START + 300);
    auf_give(&pair, 1);
    auf_time(AUF_FIRST);
    auf_helps(pair.helped, 0, true);
    auf_helps(pair.helped, 1, false);
    auf_time(AUF_FIRST + 300);
    auf_helps(pair.helped, 1, true);
    T_ASSERT(G_ActorRemoveSkill(pair.carrier, FS_SLKKey(auf_family[0].code)));
    auf_time(AUF_END);
    auf_helps(pair.helped, 0, false);
    auf_helps(pair.helped, 1, true);
    auf_give(&pair, 0);
    auf_time(AUF_END + 500);
    auf_helps(pair.helped, 0, false);
    auf_time(AUF_END + 600);
    auf_helps(pair.helped, 0, true);
    auf_done();
}
#endif
