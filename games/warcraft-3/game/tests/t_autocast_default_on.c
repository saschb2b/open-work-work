#ifdef BZ_TESTS
#include "test.h"
#include "../skills/s_skills.h"

/* Autocast controls with a computer owner. The Moon Well starts with Replenish on even with a blank `auto` cell.
 * The Necromancer starts with Raise Dead off and accepts the explicit toggle (#1841). The last test uses a human. */

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);
void CM_ProcessPathJobs(uint32_t work_budget);
void SP_monster_unit(edict_t *edict);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

#define DO(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define DO_MISC(value) "[Misc]\nIllusionsGetAutocast=" value "\n" /* MiscGame.txt with only the illusion constant */
#define DO_WAIT 12 // frames; four 300 ms acquisition slots, more than one idle autocast turn needs
#define DO_SKELETONS 3 // units; Raise Dead's DataA here, not 1.29.2's 2, so the count is read from the row
#define DO_RAISE_COST 75.0f // mana; Raise Dead's Cost1 in the fixture, as 1.29.2 has it
#define DO_WELL_COST 0.25f // well mana per life point; Replenish's DataB here, not 1.29.2's 0.5

/* UnitAbilities.slk rows as 1.29.2 has them for the Necromancer, the Moon Well, the Crypt Lord and the Heretic
 * (`auto=_` for the first three). `n0rd` is a map's creep that carries ACrd with blank `auto` (starts off in 1.29.2);
 * `n0mw` carries a custom Ambt alias with blank `auto`; `n0np` carries Heal as `auto` beside Raise Dead; `hfoo`
 * carries Ambt on the one class the fixture archive has a model for, so that an illusion of it can spawn. */
static char const do_units[] =
    "ID;PWXL;N;E\nB;X4;Y9;D0\n"
    "C;X1;Y1;K\"unitAbilID\"\nC;X2;K\"auto\"\nC;X3;K\"abilList\"\nC;X4;K\"heroAbilList\"\n"
    "C;X1;Y2;K\"unec\"\nC;X2;K\"_\"\nC;X3;K\"Acri,Arai,Auhf,Aiun\"\n"
    "C;X1;Y3;K\"emow\"\nC;X2;K\"_\"\nC;X3;K\"Abds,Ambt\"\n"
    "C;X1;Y4;K\"Ucrl\"\nC;X2;K\"_\"\nC;X3;K\"AInv\"\nC;X4;K\"AUim,AUts,AUcb,AUls\"\n"
    "C;X1;Y5;K\"nhhr\"\nC;X2;K\"Arai\"\nC;X3;K\"ACrd,ACca\"\n"
    "C;X1;Y6;K\"n0rd\"\nC;X2;K\"_\"\nC;X3;K\"ACrd\"\n"
    "C;X1;Y7;K\"n0np\"\nC;X2;K\"Ahea\"\nC;X3;K\"Arai,Ahea\"\n"
    "C;X1;Y8;K\"hfoo\"\nC;X2;K\"_\"\nC;X3;K\"Ambt\"\n"
    "C;X1;Y9;K\"n0mw\"\nC;X2;K\"_\"\nC;X3;K\"A0mb\"\n"
    "E\n";

/* AbilityData.slk: Raise Dead, its creep alias and Replenish Mana and Life (plus custom alias A0mb) with 1.29.2's
 * target lists, costs, cooldowns and areas, except the two cells named above; Carrion Beetles, Heal and Item Illusions
 * for the cases that must not change. */
static char const do_abilities[] =
    "ID;PWXL;N;E\nB;X16;Y8;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"targs1\"\nC;X5;K\"Dur1\"\nC;X6;K\"Cool1\"\n"
    "C;X7;K\"Cost1\"\nC;X8;K\"Area1\"\nC;X9;K\"Rng1\"\nC;X10;K\"DataA1\"\nC;X11;K\"DataB1\"\nC;X12;K\"DataC1\"\n"
    "C;X13;K\"DataD1\"\nC;X14;K\"DataE1\"\nC;X15;K\"UnitID1\"\nC;X16;K\"BuffID1\"\n"
    "C;X1;Y2;K\"Arai\"\nC;X2;K\"Arai\"\nC;X3;K1\nC;X4;K\"dead\"\nC;X5;K40\nC;X6;K8\nC;X7;K75\nC;X8;K900\nC;X9;K600\n"
    "C;X10;K3\nC;X11;K0\nC;X12;K\"uske\"\nC;X15;K\"uske\"\nC;X16;K\"Brai\"\n"
    "C;X1;Y3;K\"ACrd\"\nC;X2;K\"Arai\"\nC;X3;K1\nC;X4;K\"dead\"\nC;X5;K40\nC;X6;K12\nC;X7;K75\nC;X8;K900\nC;X9;K600\n"
    "C;X10;K3\nC;X11;K0\nC;X12;K\"uske\"\nC;X15;K\"uske\"\nC;X16;K\"Brai\"\n"
    "C;X1;Y4;K\"Ambt\"\nC;X2;K\"Ambt\"\nC;X3;K1\nC;X4;K\"air,ground,invu,vuln,friend,organic\"\nC;X5;K0\nC;X6;K0\n"
    "C;X7;K0\nC;X8;K400\nC;X9;K99999\nC;X10;K2\nC;X11;K0.25\nC;X12;K10\nC;X13;K30\nC;X14;K1\n"
    "C;X1;Y5;K\"AUcb\"\nC;X2;K\"AUcb\"\nC;X3;K3\nC;X4;K\"dead\"\nC;X5;K0\nC;X6;K6\nC;X7;K30\nC;X8;K900\nC;X9;K900\n"
    "C;X10;K1\nC;X11;K0\nC;X12;K\"ucs1\"\nC;X14;K5\nC;X16;K\"BUcb\"\n"
    "C;X1;Y6;K\"Ahea\"\nC;X2;K\"Ahea\"\nC;X3;K1\nC;X4;K\"air,ground,friend,vuln,invu,self,organic,nonancient,neutral\"\n"
    "C;X6;K1\nC;X7;K5\nC;X9;K250\nC;X10;K25\nC;X16;K\"Bhea\"\n"
    "C;X1;Y7;K\"AIil\"\nC;X2;K\"AIil\"\nC;X3;K1\nC;X4;K\"ground,air,friend,self\"\nC;X5;K60\nC;X9;K500\nC;X10;K0\n"
    "C;X11;K2\nC;X16;K\"BIil\"\n"
    "C;X1;Y8;K\"A0mb\"\nC;X2;K\"Ambt\"\nC;X3;K1\nC;X4;K\"air,ground,invu,vuln,friend,organic\"\nC;X5;K0\nC;X6;K0\n"
    "C;X7;K0\nC;X8;K400\nC;X9;K99999\nC;X10;K2\nC;X11;K0.25\nC;X12;K10\nC;X13;K30\nC;X14;K1\n"
    "E\n";

/* The two tables a test swaps in, and what they replaced. */
typedef struct { slkTestData_t *units, *abils, *old_units, *old_abils; } doRows_t;

static doRows_t do_install(void) {
    doRows_t r = { parse_slk_string(do_units), parse_slk_string(do_abilities) };
    reset_entities();
    setup_test_world();
    level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeComputer;
    memset(level.alliances, 0, sizeof(level.alliances));
    game.clients[0].ps.number = 0;
    r.old_units = G_SetSLKRows("UnitAbilities", r.units);
    r.old_abils = G_SetSLKRows("AbilityData", r.abils);
    return r;
}

static void do_restore(doRows_t r) {
    G_SetSLKRows("AbilityData", r.old_abils);
    G_SetSLKRows("UnitAbilities", r.old_units);
    free_slk_rows(r.abils);
    free_slk_rows(r.units);
}

/* A unit of `class_id` for player 0 through the ordinary unit spawn, which is where the default is applied, left
 * idle on the ordinary thinker with mana to cast. The two calls are SP_CallSpawn's, which skips the second for a
 * class the fixture archive has no model for. */
static edict_t *do_spawn(uint32_t class_id, float x) {
    /* 1.29.2's acquire for the Necromancer, which Raise Dead searches by; the fixture archive has no UnitWeapons. */
    static UnitWeapons_t const weapons = { .acquisitionRange = 600.0f };
    edict_t *unit = alloc_test_unit(class_id, x, 0);
    unit->s.player = 0;
    SP_SpawnUnit(unit);
    SP_monster_unit(unit);
    unit->health.value = unit->health.max_value = 300;
    unit->mana.value = unit->mana.max_value = 200;
    unit->runtime.acquisition_range = 600.0f;
    unit->data.UnitWeapons = (UnitWeapons_t *)&weapons;
    gi.LinkEntity(unit);
    return unit;
}

/* A raisable corpse `x` away from the origin. */
static edict_t *do_corpse(float x) {
    static UnitData_t const data = { .deathType = 3 };
    edict_t *corpse = alloc_test_unit(DO('h','f','o','o'), x, 0);
    corpse->data.UnitData = &data;
    corpse->health.value = 0;
    corpse->health.max_value = 100;
    corpse->svflags |= SVF_MONSTER | SVF_DEADMONSTER;
    gi.LinkEntity(corpse);
    return corpse;
}

/* A ground unit of player 0 with `life` of 100 life points left. */
static edict_t *do_wounded(float x, float life) {
    edict_t *unit = alloc_test_unit(DO('h','f','o','o'), x, 0);
    unit->s.player = 0;
    unit->svflags |= SVF_MONSTER;
    unit->targtype = TARG_GROUND;
    unit->health.max_value = 100;
    unit->health.value = life;
    gi.LinkEntity(unit);
    return unit;
}

static void do_run(uint32_t frames) {
    FOR_LOOP(i, frames) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
        CM_ProcessPathJobs(65536);
    }
}

static uint32_t do_count(uint32_t class_id, uint32_t summoned_by) {
    uint32_t count = 0;
    FILTER_EDICTS(unit, unit->class_id == class_id && unit->summon_ability == summoned_by) count++;
    return count;
}

/* An explicitly enabled Necromancer raises skeletons from a corpse in reach: one
 * cast for the one corpse, at the row's cost and count. */
TEST(wc3_autocast_default_on, enabled_necromancer_raises_a_nearby_corpse_by_itself) {
    uint32_t const arai = DO('A','r','a','i');
    doRows_t rows = do_install();
    edict_t *necro = do_spawn(DO('u','n','e','c'), 0), *corpse = do_corpse(150);
    T_ASSERT(G_SetUnitAutocast(necro, arai, true));
    T_EQ(necro->unit_state ? necro->unit_state->autocast : 0u, arai);
    T_ASSERT(necro->aiflags & AI_AUTOCAST_ACTIVE);
    T_ASSERT(G_UnitAutocastIsOn(necro, arai));
    T_ASSERT(G_UnitIsRaisableCorpse(corpse));
    do_run(DO_WAIT);
    T_ASSERT(!corpse->inuse);
    T_EQ(do_count(DO('u','s','k','e'), arai), (uint32_t)DO_SKELETONS);
    T_FEQ(necro->mana.value, 200.0f - DO_RAISE_COST, 1.0f);
    do_run(DO_WAIT * 4);
    T_EQ(do_count(DO('u','s','k','e'), arai), (uint32_t)DO_SKELETONS);
    do_restore(rows);
}

/* Switched off by the player, Raise Dead stays off: a corpse in reach is left alone. */
TEST(wc3_autocast_default_on, necromancer_switched_off_stays_off) {
    uint32_t const arai = DO('A','r','a','i');
    doRows_t rows = do_install();
    edict_t *necro = do_spawn(DO('u','n','e','c'), 0), *corpse;
    T_ASSERT(G_SetUnitAutocast(necro, arai, true));
    T_ASSERT(G_UnitAutocastIsOn(necro, arai));
    T_ASSERT(G_SetUnitAutocast(necro, arai, false));
    corpse = do_corpse(150);
    do_run(DO_WAIT * 2);
    T_ASSERT(corpse->inuse);
    T_ASSERT(!G_UnitAutocastIsOn(necro, arai));
    T_ASSERT(!(necro->aiflags & AI_AUTOCAST_ACTIVE));
    T_FEQ(necro->mana.value, 200.0f, 1.0f);
    do_restore(rows);
}

/* A Moon Well restores a wounded friend inside its Area by itself, for DataB well mana per life point; one that
 * the player switched off leaves the next wounded unit as it is. */
TEST(wc3_autocast_default_on, moon_well_replenishes_by_itself_until_switched_off) {
    uint32_t const ambt = DO('A','m','b','t');
    doRows_t rows = do_install();
    edict_t *well = do_spawn(DO('e','m','o','w'), 0), *first = do_wounded(300, 40), *far = do_wounded(500, 40), *next;
    edict_t *alone = do_wounded(-900, 40); /* what a unit's own regeneration does to 40 life in the same time */
    T_EQ(well->unit_state ? well->unit_state->autocast : 0u, ambt);
    T_ASSERT(G_UnitAutocastIsOn(well, ambt));
    do_run(DO_WAIT);
    T_FEQ(first->health.value, 100.0f, 0.5f);
    T_FEQ(well->mana.value, 200.0f - 60.0f * DO_WELL_COST, 1.0f);
    T_FEQ(far->health.value, alone->health.value, 0.01f); /* outside Area 400 */
    T_ASSERT(G_SetUnitAutocast(well, ambt, false));
    next = do_wounded(-300, 40);
    alone->health.value = 40;
    do_run(DO_WAIT * 2);
    T_FEQ(next->health.value, alone->health.value, 0.01f);
    T_ASSERT(next->health.value < 60.0f);
    T_ASSERT(!G_UnitAutocastIsOn(well, ambt));
    do_restore(rows);
}

/* Custom Ambt aliases start on via `code` with blank `auto`, blank-`auto` Raise Dead (ACrd) starts off (1.29.2),
 * the Heretic's `auto=Arai` still resolves to the ACrd it carries, and where `auto` names another ability the unit
 * carries, that one takes the unit's single autocast slot. */
TEST(wc3_autocast_default_on, aliases_are_covered_and_auto_wins) {
    doRows_t rows = do_install();
    edict_t *creep = do_spawn(DO('n','0','r','d'), 0), *heretic = do_spawn(DO('n','h','h','r'), 200);
    edict_t *healer = do_spawn(DO('n','0','n','p'), 400), *well = do_spawn(DO('n','0','m','w'), 600);
    T_ASSERT(!G_UnitAutocastIsOn(creep, DO('A','C','r','d')));
    T_ASSERT(G_UnitAutocastIsOn(well, DO('A','0','m','b')));
    T_ASSERT(G_UnitAutocastIsOn(heretic, DO('A','C','r','d')));
    T_EQ(healer->unit_state ? healer->unit_state->autocast : 0u, DO('A','h','e','a'));
    T_ASSERT(!G_UnitAutocastIsOn(healer, DO('A','r','a','i')));
    do_restore(rows);
}

/* Carrion Beetles is not one of the two: a Crypt Lord that has learned it starts with it off, and leaves a corpse
 * in reach alone until the player switches it on. */
TEST(wc3_autocast_default_on, carrion_beetles_stay_off) {
    uint32_t const aucb = DO('A','U','c','b');
    doRows_t rows = do_install();
    edict_t *lord = do_spawn(DO('U','c','r','l'), 0), *corpse = do_corpse(150);
    lord->unit_state->ranks[0] = MAKE(heroability_t, .code = aucb, .level = 1);
    T_ASSERT(G_UnitAbilityLevel(lord, aucb));
    do_run(DO_WAIT * 2);
    T_ASSERT(!G_UnitAutocastIsOn(lord, aucb));
    T_ASSERT(!(lord->aiflags & AI_AUTOCAST_ACTIVE));
    T_ASSERT(corpse->inuse);
    do_restore(rows);
}

/* A Wand of Illusion copy of `of`, made by a caster of the same player. */
static edict_t *do_illusion(edict_t *of) {
    abilityitem_t item = S_AbilityItem(DO('A','I','i','l'));
    spellTarget_t st = MAKE(spellTarget_t, .type = SPELL_TARGET_UNIT, .entity = of);
    abilityCall_t call = MAKE(abilityCall_t, .item = &item, .target = &st);
    edict_t *caster = alloc_test_unit(DO('h','p','e','a'), 64, 0);
    uint32_t const before = globals.num_edicts;
    caster->s.player = of->s.player;
    caster->svflags |= SVF_MONSTER;
    if (!item.ability || !S_AbilityMessage(caster, A_EXECUTE, &call)) return NULL;
    for (uint32_t i = globals.num_edicts; i-- > before;)
        if (globals.edicts[i].inuse && (globals.edicts[i].aiflags & AI_ILLUSION)) return globals.edicts + i;
    return NULL;
}

/* MiscGame.txt `IllusionsGetAutocast=0` (stock): the copy of a unit whose default autocast is on by itself has no
 * autocast; with the constant at 1 it has, as for a default from `auto`. */
TEST(wc3_autocast_default_on, illusion_follows_illusions_get_autocast) {
    uint32_t const ambt = DO('A','m','b','t');
    stbIniCache_t const misc = game.config.misc;
    FOR_LOOP(allowed, 2) {
        doRows_t rows = do_install();
        edict_t *unit, *image;
        game.config.misc = (stbIniCache_t){0};
        T_ASSERT(Stb_IniCacheLoadBuffer(&game.config.misc, allowed ? DO_MISC("1") : DO_MISC("0")));
        unit = do_spawn(DO('h','f','o','o'), 0);
        T_ASSERT(G_UnitAutocastIsOn(unit, ambt));
        image = do_illusion(unit);
        T_NOT_NULL(image);
        if (image) T_EQ(G_UnitAutocastIsOn(image, ambt), allowed != 0);
        if (image) T_EQ((image->aiflags & AI_AUTOCAST_ACTIVE) != 0, allowed != 0);
        Stb_IniCacheFree(&game.config.misc);
        do_restore(rows);
    }
    game.config.misc = misc;
}

/* A user's Necromancer starts with Raise Dead off (#1696): 1.29.2's left two corpses alone until the script's
 * `raisedeadon` at 1 s, then raised at 4.5 s; the engine raised at 0.6 s. Switched on, it raises. A user's Moon Well
 * starts with Replenish off too (#1793): 1.29.2's kept its 100 mana beside a wounded Footman until `rechargeon`. */
TEST(wc3_autocast_default_on, a_users_necromancer_starts_with_raise_dead_off) {
    uint32_t const arai = DO('A','r','a','i');
    doRows_t rows = do_install();
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    edict_t *necro = do_spawn(DO('u','n','e','c'), 0), *corpse = do_corpse(150);
    edict_t *well = do_spawn(DO('e','m','o','w'), 1500), *hurt = do_wounded(1700, 40);
    T_EQ(necro->unit_state ? necro->unit_state->autocast : 0u, 0u);
    T_ASSERT(!G_UnitAutocastIsOn(necro, arai));
    T_ASSERT(!G_UnitAutocastIsOn(well, DO('A','m','b','t')));
    do_run(DO_WAIT * 2);
    T_ASSERT(corpse->inuse);
    T_FEQ(necro->mana.value, 200.0f, 1.0f);
    T_FEQ(well->mana.value, 200.0f, 0.01f);
    T_ASSERT(hurt->health.value < 60.0f);
    T_ASSERT(G_SetUnitAutocast(necro, arai, true));
    do_run(DO_WAIT * 3); /* raised 2.6 s after it was switched on; 1.29.2 3.5 s after `raisedeadon` */
    T_ASSERT(!corpse->inuse);
    T_EQ(do_count(DO('u','s','k','e'), arai), (uint32_t)DO_SKELETONS);
    do_restore(rows);
}
#endif
