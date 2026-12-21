#ifdef BZ_TESTS
/* Corrosive Breath (Acor) and Liquid Fire (Aliq) work only once researched. Both profiles name their research
 * (Requires=Recb, Requires=Rolf), and 1.29.2's Chimaera put no Bcor and no green cloud on a Knight before Corrosive
 * Breath was researched (input-lightning-ground.j, stage 4). Ours put it on every unit a Chimaera hit, and Liquid Fire
 * on every building a Batrider hit, from the start (#3186). Corrosive Breath takes structures alone (targs1). */
#include "t_utils.h"

static char const cbr_abilities[] =
    "ID;PWXL;N;EBB;Y3;X7\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"checkDep\"\nC;Y1;X4;K\"targs1\"\nC;Y1;X5;K\"Dur1\"\n"
    "C;Y1;X6;K\"HeroDur1\"\nC;Y1;X7;K\"BuffID1\"\n"
    "C;Y2;X1;K\"Acor\"\nC;Y2;X2;K\"Acor\"\nC;Y2;X3;K1\nC;Y2;X4;K\"structure\"\nC;Y2;X5;K7\nC;Y2;X6;K7\n"
    "C;Y2;X7;K\"Bcor\"\n"
    "C;Y3;X1;K\"Aliq\"\nC;Y3;X2;K\"Aliq\"\nC;Y3;X3;K1\nC;Y3;X4;K\"structure\"\nC;Y3;X5;K7\nC;Y3;X6;K7\n"
    "C;Y3;X7;K\"Bliq\"\nE\n";
static char const cbr_upgrades[] =
    "ID;PWXL;N;EBB;Y3;X2\n"
    "C;Y1;X1;K\"upgradeid\"\nC;Y1;X2;K\"maxlevel\"\n"
    "C;Y2;X1;K\"Recb\"\nC;Y2;X2;K1\nC;Y3;X1;K\"Rolf\"\nC;Y3;X2;K1\nE\n";
static char const cbr_config[] = "[Acor]\nRequires=Recb\n[Aliq]\nRequires=Rolf\n";

typedef struct {
    slkTestData_t *rows[2], *old[2];
    gameClient_t *client;
    edict_t *attacker, *building, *knight;
} cbrFix_t;

static cstring_t const cbr_tables[] = { "AbilityData", "UpgradeData" };

static void cbr_begin(cbrFix_t *fix) {
    static UnitAbilities_t const abilities = { .abilList = "Acor,Aliq" };
    reset_entities(); setup_test_world();
    fix->rows[0] = parse_slk_string(cbr_abilities), fix->rows[1] = parse_slk_string(cbr_upgrades);
    FOR_LOOP(i, 2) fix->old[i] = G_SetSLKRows(cbr_tables[i], fix->rows[i]);
    T_ASSERT(G_TestPushAbilityConfig(cbr_config));
    fix->client = G_GetPlayerEntityByNumber(0)->client;
    fix->attacker = alloc_test_unit(MAKEFOURCC('e','c','h','m'), 0, 0);
    fix->attacker->s.player = fix->client->ps.number;
    fix->attacker->data.UnitAbilities = (UnitAbilities_t *)&abilities;
    fix->building = alloc_test_unit(MAKEFOURCC('h','b','a','r'), 200, 0);
    fix->building->s.flags |= EF_BUILDING, fix->building->targtype = TARG_STRUCTURE;
    fix->knight = alloc_test_unit(MAKEFOURCC('h','k','n','i'), 0, 200);
    fix->knight->targtype = TARG_GROUND;
    edict_t *const targets[] = { fix->building, fix->knight };
    FOR_LOOP(i, 2) {
        targets[i]->s.player = PLAYER_NEUTRAL_AGGRESSIVE, targets[i]->svflags |= SVF_MONSTER;
        targets[i]->health.value = targets[i]->health.max_value = 500;
    }
}

static void cbr_end(cbrFix_t *fix) {
    G_SetPlayerTechResearched(fix->client, FS_SLKKey("Recb"), 0);
    G_SetPlayerTechResearched(fix->client, FS_SLKKey("Rolf"), 0);
    G_TestPopAbilityConfig();
    reset_entities();
    FOR_LOOP(i, 2) G_SetSLKRows(cbr_tables[i], fix->old[i]), free_slk_rows(fix->rows[i]);
}

static uint32_t cbr_buff(edict_t *unit, cstring_t buff) { return G_UnitStatusLevel(unit, FS_SLKKey(buff)); }

TEST(wc3_corrosive_breath, nothing_before_the_research) {
    cbrFix_t fix;
    cbr_begin(&fix);
    S_CreepAttackOnHit(fix.attacker, fix.building);
    S_CreepAttackOnHit(fix.attacker, fix.knight);
    T_EQ(cbr_buff(fix.building, "Bcor"), 0);
    T_EQ(cbr_buff(fix.building, "Bliq"), 0);
    T_EQ(cbr_buff(fix.knight, "Bcor"), 0);
    cbr_end(&fix);
}

TEST(wc3_corrosive_breath, a_researched_breath_burns_buildings_alone) {
    cbrFix_t fix;
    cbr_begin(&fix);
    G_SetPlayerTechResearched(fix.client, FS_SLKKey("Recb"), 1);
    G_SetPlayerTechResearched(fix.client, FS_SLKKey("Rolf"), 1);
    S_CreepAttackOnHit(fix.attacker, fix.building);
    S_CreepAttackOnHit(fix.attacker, fix.knight);
    T_EQ(cbr_buff(fix.building, "Bcor"), 1);
    T_EQ(cbr_buff(fix.building, "Bliq"), 1);
    T_EQ(cbr_buff(fix.knight, "Bcor"), 0);
    cbr_end(&fix);
}
#endif
