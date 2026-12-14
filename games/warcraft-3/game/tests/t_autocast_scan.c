#ifdef BZ_TESTS

/* An idle unit's autocast comes on a scan of its own, every 3 s from the unit's creation, and an order moves it a
 * frame after the order (#1247). Measured in 1.29.2 with tools/parity/probes/autocast-cadence.j, autocast-cadence-2.j
 * and autocast-foe-cadence.j (docs/games/warcraft-3/autocast.md#the-idle-scan): idle Priests whose Footmen were
 * wounded 0 to 1.75 s apart healed together 3.52 s after creation, and those wounded at 3 to 6 s at 3.52, 6.52 and
 * 9.52 s; attackless Sorceresses and Banshees ordered Slow and Curse at 6.03 s for an enemy that arrived 3.5 to 5.75 s
 * after creation; a Priest given healon at 1.00 s healed off that scan. The engine tried at every 500 ms acquisition
 * slot, 0.25 to 0.8 s after the need arose. A unit that attacks or attack-moves keeps its own turn at the slot. */

#include "test.h"
#include "../skills/s_skills.h"

#define ACS(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define ACS_SLOW ACS('A', 's', 'l', 'o')
#define ACS_HEAL ACS('A', 'h', 'e', 'a')
#define ACS_BSLO ACS('B', 's', 'l', 'o')
#define ACS_START 20000 // ms; the game clock when the caster is made, well into a game
#define ACS_LIFE 5000.0f // hit points; nothing dies while a test runs
#define ACS_MANA 500.0f // mana; enough for every cast here

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);
void CM_ProcessPathJobs(uint32_t work_budget);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);
bool WriteGame(cstring_t filename);
bool ReadGame(cstring_t filename);

/* Slow and Heal as 1.29.2's AbilityData.slk has them. */
static char const acs_abilities[] =
    "ID;PWXL;N;E\nB;X11;Y3;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"targs1\"\nC;X5;K\"Cost1\"\nC;X6;K\"Cool1\"\n"
    "C;X7;K\"Rng1\"\nC;X8;K\"Dur1\"\nC;X9;K\"HeroDur1\"\nC;X10;K\"BuffID1\"\nC;X11;K\"DataA1\"\n"
    "C;X1;Y2;K\"Aslo\"\nC;X2;K\"Aslo\"\nC;X3;K1\nC;X4;K\"air,ground,enemy\"\n"
    "C;X5;K50\nC;X6;K1\nC;X7;K700\nC;X8;K60\nC;X9;K10\nC;X10;K\"Bslo\"\nC;X11;K0.6\n"
    "C;X1;Y3;K\"Ahea\"\nC;X2;K\"Ahea\"\nC;X3;K1\nC;X4;K\"air,ground,friend,vuln,invu,self,organic,nonancient,neutral\"\n"
    "C;X5;K5\nC;X6;K1\nC;X7;K450\nC;X8;K0\nC;X9;K0\nC;X10;K\"Bhea\"\nC;X11;K25\n"
    "E\n";

static UnitAbilities_t const acs_sorceress = { .abilList = "Aslo" }, acs_priest = { .abilList = "Ahea" };
static UnitWeapons_t const acs_weapons = { .attacksEnabled = 1 }; /* Attack 1 only, as the Sorceress has it */

typedef struct { slkTestData_t *abils, *old; } acsWorld_t;

static acsWorld_t acs_begin(void) {
    acsWorld_t w = { parse_slk_string(acs_abilities) };
    reset_entities(); setup_test_world(); level.time = ACS_START;
    FOR_LOOP(i, 2) ((mapInfo_t *)level.mapinfo)->players[i].playerType = kPlayerTypeHuman;
    memset(level.alliances, 0, sizeof(level.alliances));
    w.old = G_SetSLKRows("AbilityData", w.abils);
    return w;
}

static void acs_end(acsWorld_t w) {
    reset_entities();
    G_SetSLKRows("AbilityData", w.old);
    free_slk_rows(w.abils);
}

/* A live unit on the ordinary thinker, made now; a caster (`abilities`) has no attack, the others a melee one. */
static edict_t *acs_unit(float x, uint32_t player, UnitAbilities_t const *abilities) {
    edict_t *unit = alloc_test_unit(ACS('h', 'f', 'o', 'o'), x, 0);
    unit->spawn_time = G_Time();
    unit->s.player = player; unit->svflags |= SVF_MONSTER;
    unit->stand = unit_stand; unit->die = unit_die; unit->think = monster_think;
    unit->movetype = MOVETYPE_STEP; unit->collision = 16.0f; unit->targtype = TARG_GROUND;
    unit->health.value = unit->health.max_value = ACS_LIFE;
    unit->mana.value = unit->mana.max_value = ACS_MANA;
    unit->unit_state->attack1.type = ATK_NORMAL; unit->unit_state->attack1.range = 100.0f;
    unit->unit_state->attack1.targetsAllowed = WC3_TARGET_FLAG_GROUND;
    if (abilities) unit->data.UnitAbilities = abilities, unit->unit_state->attack1.type = ATK_NONE;
    gi.LinkEntity(unit);
    unit->stand(unit);
    return unit;
}

/* Runs the world until `ms` after ACS_START. */
static void acs_run_to(uint32_t ms) {
    while (level.time < ACS_START + ms) {
        level.time += FRAMETIME; level.framenum++;
        G_RunEntities(); CM_ProcessPathJobs(65536);
    }
}

static bool acs_cast(edict_t const *caster) { return caster->mana.value < ACS_MANA; }

/* A friend wounded 1 s after the Priest was made is healed at the scan 3 s after it, not at the next slot. */
TEST(wc3_autocast_scan, an_idle_heal_waits_for_the_scan_after_creation) {
    acsWorld_t w = acs_begin();
    edict_t *priest = acs_unit(0, 0, &acs_priest), *friend = acs_unit(100, 0, NULL);
    T_ASSERT(G_SetUnitAutocast(priest, ACS_HEAL, true));
    acs_run_to(1000);
    friend->health.value = 100.0f;
    acs_run_to(2900);
    T_ASSERT(!acs_cast(priest));
    acs_run_to(3300);
    T_ASSERT(acs_cast(priest));
    acs_end(w);
}

/* One wounded 3.5 s after waits for the next scan, 6 s after: the scan comes every 3 s. */
TEST(wc3_autocast_scan, the_scan_comes_every_three_seconds) {
    acsWorld_t w = acs_begin();
    edict_t *priest = acs_unit(0, 0, &acs_priest), *friend = acs_unit(100, 0, NULL);
    T_ASSERT(G_SetUnitAutocast(priest, ACS_HEAL, true));
    acs_run_to(3500);
    friend->health.value = 100.0f;
    acs_run_to(5900);
    T_ASSERT(!acs_cast(priest));
    acs_run_to(6300);
    T_ASSERT(acs_cast(priest));
    acs_end(w);
}

/* A Stop at 1 s moves the scan to 1.1 s and so the next one to 4.1 s: a friend wounded at 1.5 s waits for it. */
TEST(wc3_autocast_scan, an_order_moves_the_scan) {
    acsWorld_t w = acs_begin();
    edict_t *priest = acs_unit(0, 0, &acs_priest), *friend = acs_unit(100, 0, NULL);
    T_ASSERT(G_SetUnitAutocast(priest, ACS_HEAL, true));
    acs_run_to(1000);
    T_ASSERT(G_IssueImmediateOrderById(priest, G_OrderId("stop")));
    T_EQ(priest->unit_state->autocast_scan, level.time + FRAMETIME);
    acs_run_to(1500);
    friend->health.value = 100.0f;
    acs_run_to(4000);
    T_ASSERT(!acs_cast(priest));
    acs_run_to(4400);
    T_ASSERT(acs_cast(priest));
    acs_end(w);
}

/* An enemy that starts attacking the Sorceress's Peasant 3.5 s after she was made is slowed at the 6 s scan. */
TEST(wc3_autocast_scan, a_foe_arriving_waits_for_the_scan) {
    acsWorld_t w = acs_begin();
    edict_t *sorc = acs_unit(0, 0, &acs_sorceress), *peasant = acs_unit(200, 0, NULL), *foe;
    T_ASSERT(G_SetUnitAutocast(sorc, ACS_SLOW, true));
    acs_run_to(3500);
    foe = acs_unit(260, 1, NULL);
    order_attack(foe, peasant);
    acs_run_to(5900);
    T_ASSERT(!G_UnitStatusLevel(foe, ACS_BSLO));
    T_ASSERT(!acs_cast(sorc));
    acs_run_to(6400);
    T_ASSERT(G_UnitStatusLevel(foe, ACS_BSLO));
    acs_end(w);
}

/* An attack-moving Priest heals on the scan too: ordered at 0, its scan comes at 0.1 s and 3.1 s, so a friend hurt on
 * its way at 1.0 s is healed at 3.1 s, as 1.29.2's was (heal-repeat.j). The engine healed at its next 500 ms slot. */
TEST(wc3_autocast_scan, an_attack_moving_priest_heals_on_the_scan) {
    acsWorld_t w = acs_begin();
    edict_t *priest = acs_unit(0, 0, &acs_priest), *friend = acs_unit(700, 0, NULL);
    priest->unit_state->attack1.type = ATK_NORMAL;
    T_ASSERT(G_SetUnitAutocast(priest, ACS_HEAL, true));
    T_ASSERT(G_IssuePointOrderById(priest, G_OrderId("attack"), &MAKE(vec2_t, 4000.0f, 0.0f)));
    acs_run_to(1000);
    friend->health.value = 100.0f;
    friend->unitinfo.MoveSpeed = 0.0f;
    acs_run_to(3000);
    T_ASSERT(!acs_cast(priest));
    acs_run_to(3400);
    T_ASSERT(acs_cast(priest));
    acs_end(w);
}

/* A Sorceress that fights: two enemy Footmen made 0.3 s after her, after her first scan, attack her Peasant, and she
 * attacks them; her Slow waits for the scan 3 s after she was made, as 1.29.2's Sorceresses made 0.5 to 3 s into
 * the game ordered theirs 3.03 to 3.07 s after (aq2.j, aq4.j). */
TEST(wc3_autocast_scan, a_fighting_sorceress_slows_on_the_scan) {
    acsWorld_t w = acs_begin();
    edict_t *sorc = acs_unit(0, 0, &acs_sorceress), *peasant = acs_unit(150, 0, NULL), *a, *b;
    sorc->data.UnitWeapons = &acs_weapons, sorc->runtime.acquisition_range = 600.0f, sorc->unitinfo.MoveSpeed = 270.0f;
    sorc->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_MAGIC, .weapon = WPN_MISSILE, .damageBase = 10, .numberOfDice = 1, .sidesPerDie = 1, .cooldown = 1.5f, .damagePoint = 0.3f, .range = 600.0f, .targetsAllowed = WC3_TARGET_FLAG_GROUND, .projectile = { .speed = 900.0f });
    T_ASSERT(G_SetUnitAutocast(sorc, ACS_SLOW, true));
    acs_run_to(300);
    a = acs_unit(220, 1, NULL), b = acs_unit(230, 1, NULL);
    order_attack(a, peasant), order_attack(b, peasant);
    acs_run_to(2900);
    T_ASSERT(sorc->goalentity == a || sorc->goalentity == b);
    T_ASSERT(!G_UnitStatusLevel(a, ACS_BSLO) && !G_UnitStatusLevel(b, ACS_BSLO));
    acs_run_to(3400);
    T_ASSERT(G_UnitStatusLevel(a, ACS_BSLO) || G_UnitStatusLevel(b, ACS_BSLO));
    acs_end(w);
}

/* The next scan is the unit's own and survives a save (version 231). */
TEST(wc3_autocast_scan, the_next_scan_round_trips_a_save) {
    cstring_t filename = Test_TempPath("wc3-autocast-scan-save.bin");
    acsWorld_t w = acs_begin();
    edict_t *priest = acs_unit(0, 0, &acs_priest);
    uint32_t const index = (uint32_t)(priest - g_edicts);
    T_ASSERT(G_SetUnitAutocast(priest, ACS_HEAL, true));
    acs_run_to(1000);
    T_EQ(priest->unit_state->autocast_scan, ACS_START + AUTOCAST_SCAN_PERIOD);
    T_ASSERT(WriteGame(filename));
    priest->unit_state->autocast_scan = 0; /* only the save can bring it back */
    T_ASSERT(ReadGame(filename));
    T_EQ(g_edicts[index].unit_state->autocast_scan, ACS_START + AUTOCAST_SCAN_PERIOD);
    remove(filename);
    acs_end(w);
}

#endif
