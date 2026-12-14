#ifdef BZ_TESTS

/* Abolish Magic, Frost Armor and Parasite are defaults (`UnitAbilities.auto`) of eleven stock units, and none of them
 * could be switched on: the registry rows had no AB_AUTOCAST or the procedure refused A_AUTOCAST_SET. Frenzy could,
 * but went on a neighbour and never on the Quilbeast itself, the only unit its `air,ground,self` list names. Every
 * cast here is made by the idle thinker in simulation frames: no test calls the autocast scheduler itself. */

#include "test.h"
#include "../skills/s_skills.h"

#define AH(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define AH_AADM AH('A', 'a', 'd', 'm')
#define AH_ACF2 AH('A', 'C', 'f', '2')
#define AH_AUFU AH('A', 'U', 'f', 'u')
#define AH_ANPA AH('A', 'N', 'p', 'a')
#define AH_AFZY AH('A', 'f', 'z', 'y')
#define AH_ASLO AH('A', 's', 'l', 'o')
#define AH_BSLO AH('B', 's', 'l', 'o')
#define AH_BUFA AH('B', 'U', 'f', 'a')
#define AH_BNPA AH('B', 'N', 'p', 'a')
#define AH_BFZY AH('B', 'f', 'z', 'y')
#define AH_BINF AH('B', 'i', 'n', 'f')
#define AH_MANA 500.0f // mana; what every caster starts with, of 1000, so a cast shows and nothing regenerates past it
#define AH_LIFE 5000.0f // hit points; nothing dies while a test runs
#define AH_SUMMON 123.0f // hit points; the fixture's Summoned Unit Damage, not the stock 300
#define AH_ARMOR 7.0f // armor; the fixture's Frost Armor bonus at level 1, not the stock 3
#define AH_ARMOR2 11.0f // armor; the same at level 2, which a Lich with two points casts
#define AH_WAIT 12 // frames; four 300 ms acquisition slots, the "few scheduler intervals" a cast may take
#define AH_LONG 140 // frames; 14 s, more than two of the longest cooldown here (Frost Armor's 5 s)

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);
void CM_ProcessPathJobs(uint32_t work_budget);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

/* The rows as 1.29.2's AbilityData.slk has them (target lists, cost, cooldown, range, buffs), except the two amounts
 * named above. Abolish Magic has a range and no area: it is cast on one unit. */
static char const ah_abilities[] =
    "ID;PWXL;N;E\nB;X19;Y10;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"targs1\"\nC;X5;K\"Cost1\"\nC;X6;K\"Cool1\"\n"
    "C;X7;K\"Rng1\"\nC;X8;K\"DataA1\"\nC;X9;K\"DataB1\"\nC;X10;K\"Dur1\"\nC;X11;K\"HeroDur1\"\nC;X12;K\"BuffID1\"\n"
    "C;X13;K\"targs2\"\nC;X14;K\"DataB2\"\nC;X15;K\"Cost2\"\nC;X16;K\"Cool2\"\nC;X17;K\"Rng2\"\nC;X18;K\"DataA2\"\n"
    "C;X19;K\"BuffID2\"\n"
    "C;X1;Y2;K\"Aadm\"\nC;X2;K\"Aadm\"\nC;X3;K1\nC;X4;K\"air,ground,ward,invu,vuln,tree\"\n"
    "C;X5;K50\nC;X6;K0\nC;X7;K500\nC;X8;K0\nC;X9;K123\nC;X10;K0\nC;X11;K0\n"
    "C;X1;Y3;K\"ACdm\"\nC;X2;K\"Aadm\"\nC;X3;K1\nC;X4;K\"air,ground,ward,invu,vuln,tree\"\n"
    "C;X5;K75\nC;X6;K0\nC;X7;K500\nC;X8;K0\nC;X9;K123\nC;X10;K0\nC;X11;K0\n"
    "C;X1;Y4;K\"Andm\"\nC;X2;K\"Aadm\"\nC;X3;K1\nC;X4;K\"air,ground,ward,invu,vuln,tree\"\n"
    "C;X5;K50\nC;X6;K0\nC;X7;K500\nC;X8;K0\nC;X9;K123\nC;X10;K0\nC;X11;K0\n"
    "C;X1;Y5;K\"AUfu\"\nC;X2;K\"AUfu\"\nC;X3;K3\nC;X4;K\"air,ground,friend,self,neutral\"\n"
    "C;X5;K40\nC;X6;K2\nC;X7;K800\nC;X8;K45\nC;X9;K7\nC;X10;K5\nC;X11;K5\nC;X12;K\"BUfa\"\n"
    "C;X13;K\"air,ground,friend,self,neutral\"\nC;X14;K11\nC;X15;K40\nC;X16;K2\nC;X17;K800\nC;X18;K45\n"
    "C;X19;K\"BUfa\"\n"
    "C;X1;Y6;K\"ACf2\"\nC;X2;K\"AUfu\"\nC;X3;K1\nC;X4;K\"air,ground,friend,self,neutral\"\n"
    "C;X5;K40\nC;X6;K5\nC;X7;K800\nC;X8;K45\nC;X9;K7\nC;X10;K5\nC;X11;K5\nC;X12;K\"BUfa,Bfro\"\n"
    "C;X1;Y7;K\"ANpa\"\nC;X2;K\"ANpa\"\nC;X3;K1\nC;X4;K\"air,ground,enemy,organic,neutral,nonhero\"\n"
    "C;X5;K50\nC;X6;K5\nC;X7;K700\nC;X8;K5\nC;X9;K0\nC;X10;K30\nC;X11;K0\nC;X12;K\"BNpa,BNpm\"\n"
    "C;X1;Y8;K\"ACpa\"\nC;X2;K\"ANpa\"\nC;X3;K1\nC;X4;K\"air,ground,enemy,organic,neutral,nonhero\"\n"
    "C;X5;K50\nC;X6;K5\nC;X7;K700\nC;X8;K5\nC;X9;K0\nC;X10;K30\nC;X11;K0\nC;X12;K\"BNpa,BNpm\"\n"
    "C;X1;Y9;K\"Afzy\"\nC;X2;K\"Afzy\"\nC;X3;K1\nC;X4;K\"air,ground,self\"\n"
    "C;X5;K0\nC;X6;K30\nC;X7;K800\nC;X8;K0.4\nC;X9;K0.25\nC;X10;K20\nC;X11;K20\nC;X12;K\"Bfzy\"\n"
    "C;X1;Y10;K\"Aslo\"\nC;X2;K\"Aslo\"\nC;X3;K1\nC;X4;K\"air,ground,enemy\"\n"
    "C;X5;K50\nC;X6;K1\nC;X7;K700\nC;X8;K0.6\nC;X9;K0.25\nC;X10;K60\nC;X11;K10\nC;X12;K\"Bslo\"\n"
    "E\n";

/* The `auto` cells and ability lists of the stock units whose default selected nothing. */
static char const ah_units[] =
    "ID;PWXL;N;E\nB;X3;Y8;D0\n"
    "C;X1;Y1;K\"unitAbilID\"\nC;X2;K\"auto\"\nC;X3;K\"abilList\"\n"
    "C;X1;Y2;K\"edry\"\nC;X2;K\"Aadm\"\nC;X3;K\"Aadm\"\n"
    "C;X1;Y3;K\"ners\"\nC;X2;K\"Aadm\"\nC;X3;K\"ACdm\"\n"
    "C;X1;Y4;K\"nwgs\"\nC;X2;K\"Aadm\"\nC;X3;K\"Andm\"\n"
    "C;X1;Y5;K\"nfps\"\nC;X2;K\"AUfu\"\nC;X3;K\"ACf2,ACdm\"\n"
    "C;X1;Y6;K\"nnsu\"\nC;X2;K\"ANpa\"\nC;X3;K\"ANpa\"\n"
    "C;X1;Y7;K\"nerd\"\nC;X2;K\"ANpa\"\nC;X3;K\"ACpa\"\n"
    "C;X1;Y8;K\"nqb2\"\nC;X2;K\"Afzy\"\nC;X3;K\"Afzy\"\n"
    "E\n";

static UnitAbilities_t const ah_dryad = { .abilList = "Aadm,Amim,Aspo,Aien,Ault" }, ah_sorceress = { .abilList = "Aslo" };
static UnitAbilities_t const ah_shaman = { .abilList = "ACf2,ACdm" }, ah_siren = { .abilList = "ANpa" };
static UnitAbilities_t const ah_quilbeast = { .abilList = "Afzy" };

/* The swapped-in tables and what they replaced. */
typedef struct { slkTestData_t *abils, *units, *old_abils, *old_units; } ahWorld_t;

static ahWorld_t ah_begin(void) {
    ahWorld_t w = { parse_slk_string(ah_abilities), parse_slk_string(ah_units) };
    reset_entities();
    setup_test_world();
    level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    memset(level.alliances, 0, sizeof(level.alliances));
    w.old_abils = G_SetSLKRows("AbilityData", w.abils);
    w.old_units = G_SetSLKRows("UnitAbilities", w.units);
    return w;
}

static void ah_end(ahWorld_t w) {
    G_SetSLKRows("UnitAbilities", w.old_units);
    G_SetSLKRows("AbilityData", w.old_abils);
    free_slk_rows(w.units);
    free_slk_rows(w.abils);
}

/* A live ground unit without an attack on the ordinary thinker: it stands, and its idle turn is all it has. */
static edict_t *ah_unit(float x, uint32_t player, UnitAbilities_t const *abilities) {
    edict_t *unit = alloc_test_unit(AH('h', 'f', 'o', 'o'), x, 0);
    unit->s.player = player;
    unit->svflags |= SVF_MONSTER;
    unit->stand = unit_stand; unit->die = unit_die; unit->think = monster_think;
    unit->movetype = MOVETYPE_STEP;
    unit->collision = 16.0f;
    unit->targtype = TARG_GROUND;
    unit->health.value = unit->health.max_value = AH_LIFE;
    unit->mana.value = AH_MANA;
    unit->mana.max_value = 2.0f * AH_MANA;
    unit->runtime.acquisition_range = 600.0f;
    if (abilities) unit->data.UnitAbilities = abilities;
    gi.LinkEntity(unit);
    unit->stand(unit);
    return unit;
}

static void ah_run(uint32_t frames) {
    FOR_LOOP(i, frames) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
        CM_ProcessPathJobs(65536);
    }
}

/* A timed status with the classification its producer would give it. */
static void ah_status(edict_t *unit, cstring_t buff, uint32_t flags) {
    heroabilitystatus_t *status = unit_addtimedstatus(unit, buff, 1, 60.0f) ? unit_findstatus(unit, FS_SLKKey(buff)) : NULL;
    T_NOT_NULL(status);
    if (status) status->buff_flags |= flags;
}

/* Each of the stock units gets its default at spawn, through the alias it carries. */
TEST(wc3_autocast_handlers, the_missing_defaults_are_on_at_spawn) {
    static struct { uint32_t unit, carried; } const cases[] = {
        { AH('e','d','r','y'), AH_AADM }, { AH('n','e','r','s'), AH('A','C','d','m') },
        { AH('n','w','g','s'), AH('A','n','d','m') }, { AH('n','f','p','s'), AH_ACF2 },
        { AH('n','n','s','u'), AH_ANPA }, { AH('n','e','r','d'), AH('A','C','p','a') },
        { AH('n','q','b','2'), AH_AFZY },
    };
    ahWorld_t w = ah_begin();
    FOR_LOOP(i, sizeof(cases) / sizeof(cases[0])) {
        edict_t *unit = alloc_test_unit(cases[i].unit, 0, 0);
        unit->s.player = 12;
        SP_SpawnUnit(unit);
        T_EQ(unit->unit_state->autocast, cases[i].carried);
        T_ASSERT(G_UnitAutocastIsOn(unit, cases[i].carried));
        T_ASSERT(G_SetUnitAutocast(unit, cases[i].carried, false));
        T_ASSERT(!G_UnitAutocastIsOn(unit, cases[i].carried));
    }
    ah_end(w);
}

/* A Dryad's Abolish Magic can be switched on, and takes the Slow an enemy Sorceress cast off an ally. With nothing
 * left to dispel it is not cast again, though it has no cooldown. */
TEST(wc3_autocast_handlers, dryad_takes_slow_off_an_ally) {
    ahWorld_t w = ah_begin();
    edict_t *dryad = ah_unit(0, 0, &ah_dryad), *ally = ah_unit(-120, 0, NULL);
    edict_t *sorceress = ah_unit(300, 1, &ah_sorceress);

    T_ASSERT(G_SetUnitAutocast(dryad, AH_AADM, true));
    T_ASSERT(G_UnitAutocastIsOn(dryad, AH_AADM));
    ah_run(AH_WAIT);
    T_FEQ(dryad->mana.value, AH_MANA, 0.001f);

    T_ASSERT(S_CastUnitTargetSpell(sorceress, AH_ASLO, ally));
    T_ASSERT(S_UnitHasStatus(ally, AH_BSLO));
    ah_run(AH_WAIT);
    T_ASSERT(!S_UnitHasStatus(ally, AH_BSLO));
    T_FEQ(dryad->mana.value, AH_MANA - 50.0f, 0.001f);

    ah_run(AH_LONG);
    T_FEQ(dryad->mana.value, AH_MANA - 50.0f, 0.001f);

    T_ASSERT(G_SetUnitAutocast(dryad, AH_AADM, false));
    T_ASSERT(S_CastUnitTargetSpell(sorceress, AH_ASLO, ally));
    ah_run(AH_WAIT);
    T_ASSERT(S_UnitHasStatus(ally, AH_BSLO));
    ah_end(w);
}

/* On the other side it takes a positive buff off an enemy, one unit a cast. An ally's positive buff, an enemy's
 * negative one and an enemy summon are no reason to cast: 1.29.2's Dryad never autocast at a hostile summon, made by
 * UnitAddType, UnitApplyTimedLife or an Archmage's Summon Water Elemental, and cast at one only when ordered
 * (abolish-autocast.j, #2270). Ours cast at it until it died. */
TEST(wc3_autocast_handlers, dryad_dispels_an_enemy_buff_and_leaves_a_summon) {
    uint32_t const good = WC3_STATUS_BUFF_POSITIVE | WC3_STATUS_BUFF_MAGICAL;
    uint32_t const bad = WC3_STATUS_BUFF_NEGATIVE | WC3_STATUS_BUFF_MAGICAL;
    ahWorld_t w = ah_begin();
    edict_t *dryad = ah_unit(0, 0, &ah_dryad), *ally = ah_unit(-120, 0, NULL);
    edict_t *enemy = ah_unit(200, 1, NULL), *slowed = ah_unit(260, 1, NULL), *summon = ah_unit(400, 1, NULL);

    ah_status(ally, "Binf", good);
    ah_status(slowed, "Bslo", bad);
    T_ASSERT(G_SetUnitAutocast(dryad, AH_AADM, true));
    ah_run(AH_WAIT);
    T_FEQ(dryad->mana.value, AH_MANA, 0.001f);

    ah_status(enemy, "Binf", good);
    ah_run(AH_WAIT);
    T_ASSERT(!S_UnitHasStatus(enemy, AH_BINF));
    T_ASSERT(S_UnitHasStatus(ally, AH_BINF));
    T_ASSERT(S_UnitHasStatus(slowed, AH_BSLO));
    T_FEQ(dryad->mana.value, AH_MANA - 50.0f, 0.001f);

    summon->summon_ability = AH('A', 'H', 'w', 'e');
    ah_run(2 * AUTOCAST_SCAN_PERIOD / FRAMETIME + 1); /* two idle scans after the summon was made (#1247) */
    T_FEQ(summon->health.value, AH_LIFE, 0.001f);
    T_FEQ(dryad->mana.value, AH_MANA - 50.0f, 0.001f);
    /* An order still reaches it: DataB lands. */
    T_ASSERT(S_CastUnitTargetSpell(dryad, AH_AADM, summon));
    T_FEQ(summon->health.value, AH_LIFE - AH_SUMMON, 1.0f);
    ah_end(w);
}

/* Abolish Magic is a unit-target spell: a player's cast reaches the unit it is cast on and not the one beside it. */
TEST(wc3_autocast_handlers, abolish_magic_is_cast_on_one_unit) {
    uint32_t const bad = WC3_STATUS_BUFF_NEGATIVE | WC3_STATUS_BUFF_MAGICAL;
    ahWorld_t w = ah_begin();
    edict_t *dryad = ah_unit(0, 0, &ah_dryad), *ally = ah_unit(-120, 0, NULL), *other = ah_unit(-150, 0, NULL);
    vec2_t point = ally->s.origin2;

    ah_status(ally, "Bslo", bad);
    ah_status(other, "Bslo", bad);
    T_ASSERT(!S_CastPointTargetSpell(dryad, AH_AADM, &point));
    T_ASSERT(S_CastUnitTargetSpell(dryad, AH_AADM, ally));
    T_ASSERT(!S_UnitHasStatus(ally, AH_BSLO));
    T_ASSERT(S_UnitHasStatus(other, AH_BSLO));
    ah_end(w);
}

/* `unit` swings at `victim` in melee: Frost Armor is for a friend an enemy attack reaches (#1631). */
static void ah_fight(edict_t *unit, edict_t *victim) {
    unit->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = WPN_NORMAL, .cooldown = 1.0f,
        .damagePoint = 0.3f, .range = 100.0f, .targetsAllowed = WC3_TARGET_FLAG_GROUND);
    unit->unit_state->weaps_on = WC3_WEAPS_ON_SET | 1u;
    order_attack(unit, victim);
}

/* A Polar Furbolg Shaman (`auto=AUfu`, carrying ACf2) puts Frost Armor on itself and on the ally beside it, each
 * attacked by an enemy, each once: two casts of 40 mana, and none while both still carry the buff. */
TEST(wc3_autocast_handlers, creep_frost_armor_goes_on_an_unbuffed_ally_once) {
    ahWorld_t w = ah_begin();
    edict_t *shaman = ah_unit(0, 0, &ah_shaman), *ally = ah_unit(-120, 0, NULL), *enemy = ah_unit(200, 1, NULL);
    heroabilitystatus_t const *status;

    ah_fight(ah_unit(50, 1, NULL), shaman);
    ah_fight(ah_unit(-170, 1, NULL), ally);
    T_ASSERT(G_SetUnitAutocast(shaman, AH_ACF2, true));
    ah_run(AH_LONG);
    T_ASSERT(S_UnitHasStatus(shaman, AH_BUFA));
    T_ASSERT(S_UnitHasStatus(ally, AH_BUFA));
    T_ASSERT(!S_UnitHasStatus(enemy, AH_BUFA));
    T_FEQ(shaman->mana.value, AH_MANA - 80.0f, 0.001f);
    status = unit_findstatus(ally, AH_BUFA);
    T_NOT_NULL(status);
    if (status) T_FEQ(unit_status_modifier_total(ally, WC3_STATUS_MOD_ARMOR_FLAT), AH_ARMOR, 0.001f);

    ah_run(AH_LONG);
    T_FEQ(shaman->mana.value, AH_MANA - 80.0f, 0.001f);
    ah_end(w);
}

/* A Lich that learned Frost Armor (Autocast), as undead.ai picks it, casts it at the level it has, on itself and an
 * ally, each attacked by an enemy. */
TEST(wc3_autocast_handlers, lich_autocasts_the_frost_armor_it_learned) {
    ahWorld_t w = ah_begin();
    edict_t *lich = ah_unit(0, 0, NULL), *ally = ah_unit(-120, 0, NULL);

    ah_fight(ah_unit(50, 1, NULL), lich);
    ah_fight(ah_unit(-170, 1, NULL), ally);

    T_ASSERT(!G_SetUnitAutocast(lich, AH_AUFU, true));
    lich->unit_state->ranks[0] = MAKE(heroability_t, .code = AH_AUFU, .level = 2);
    T_ASSERT(G_SetUnitAutocast(lich, AH_AUFU, true));
    ah_run(AH_LONG);
    T_ASSERT(S_UnitHasStatus(lich, AH_BUFA));
    T_ASSERT(S_UnitHasStatus(ally, AH_BUFA));
    T_FEQ(unit_status_modifier_total(ally, WC3_STATUS_MOD_ARMOR_FLAT), AH_ARMOR2, 0.001f);
    T_FEQ(lich->mana.value, AH_MANA - 80.0f, 0.001f);
    ah_end(w);
}

/* A Naga Siren's Parasite goes on each enemy once, and never on an ally. */
TEST(wc3_autocast_handlers, parasite_goes_on_an_enemy_once) {
    ahWorld_t w = ah_begin();
    edict_t *siren = ah_unit(0, 0, &ah_siren), *ally = ah_unit(-120, 0, NULL);
    edict_t *near = ah_unit(200, 1, NULL), *far = ah_unit(400, 1, NULL);

    T_ASSERT(G_SetUnitAutocast(siren, AH_ANPA, true));
    ah_run(AH_WAIT);
    T_ASSERT(S_UnitHasStatus(near, AH_BNPA));
    T_ASSERT(!S_UnitHasStatus(far, AH_BNPA));
    ah_run(AH_LONG);
    T_ASSERT(S_UnitHasStatus(far, AH_BNPA));
    T_ASSERT(!S_UnitHasStatus(ally, AH_BNPA));
    T_ASSERT(!S_UnitHasStatus(siren, AH_BNPA));
    T_FEQ(siren->mana.value, AH_MANA - 100.0f, 0.001f);
    ah_end(w);
}

/* Frenzy's list is `air,ground,self`: the Quilbeast takes it itself, with an ally standing next to it, and a
 * player cannot put it on that ally either. */
TEST(wc3_autocast_handlers, quilbeast_frenzies_itself) {
    ahWorld_t w = ah_begin();
    edict_t *quilbeast = ah_unit(0, 0, &ah_quilbeast), *ally = ah_unit(-60, 0, NULL);

    T_ASSERT(!S_CastUnitTargetSpell(quilbeast, AH_AFZY, ally));
    T_ASSERT(G_SetUnitAutocast(quilbeast, AH_AFZY, true));
    ah_run(AH_WAIT);
    T_ASSERT(S_UnitHasStatus(quilbeast, AH_BFZY));
    T_ASSERT(!S_UnitHasStatus(ally, AH_BFZY));
    ah_end(w);
}

#endif
