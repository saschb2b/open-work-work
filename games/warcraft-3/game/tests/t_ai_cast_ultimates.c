#ifdef BZ_TESTS

/* Issue #581, the ultimates: the computer's and the creeps' cast policy (docs/games/warcraft-3/ai-spell-casting.md)
 * cast none of Bladestorm, Stampede, Doom, Tornado and Big Bad Voodoo. 1.29.2's creep heroes, measured with
 * tools/parity/probes/ai-cast-left-out.j, cast the first three at once in a fight against six Footmen and never the
 * last two in 40 s. ai-spell-crowds.j found how many each of them wants. Each test puts a hero into a fight through the
 * ordinary thinkers (acquisition, the attack loop) and runs simulation frames: no test calls the cast policy itself. */

#include "t_utils.h"

#define CU(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define CU_STORM CU('A', 'O', 'w', 'w')
#define CU_HERD CU('A', 'N', 's', 't')
#define CU_DOOM CU('A', 'N', 'd', 'o')
#define CU_WIND CU('A', 'N', 't', 'o')
#define CU_VOODOO CU('A', 'O', 'v', 'd')
#define CU_BOT 2 // player slot; the computer player whose AI script runs
#define CU_FOE 1 // player slot; the human enemy of every caster
#define CU_PERSON 0 // player slot; a human player's caster, which casts nothing by itself
#define CU_MANA 500.0f // mana; every caster's pool, more than any fixture spell costs
#define CU_LIFE 5000.0f // hit points; nothing dies of 10-damage attacks and the fixture's spells while a test runs
#define CU_STORM_COST 197.0f // mana; the fixture's Bladestorm, not the stock 200, so no constant can pass for it
#define CU_HERD_COST 147.0f // mana; the fixture's Stampede, not the stock 150
#define CU_DOOM_COST 153.0f // mana; the fixture's Doom, not the stock 150
#define CU_WAIT 30 // frames; ten 300 ms cast slots
#define CU_FIGHT 40 // frames; two full 1.5 s weapon cooldowns

void G_RunEntities(void);
void CM_ProcessPathJobs(uint32_t work_budget);

/* The rows as 1.29.2's AbilityData.slk has them (target lists, cooldown, range, Area, data, durations, BuffID,
 * UnitID), except the costs. Doom's list names no side; Tornado's is empty; Big Bad Voodoo's names `friend`. */
static char const cu_abilities[] =
    "ID;PWXL;N;E\nB;X17;Y6;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"Cost1\"\nC;X5;K\"Cool1\"\nC;X6;K\"Rng1\"\n"
    "C;X7;K\"Area1\"\nC;X8;K\"DataA1\"\nC;X9;K\"DataB1\"\nC;X10;K\"DataC1\"\nC;X11;K\"DataD1\"\nC;X12;K\"DataE1\"\n"
    "C;X13;K\"Dur1\"\nC;X14;K\"HeroDur1\"\nC;X15;K\"BuffID1\"\nC;X16;K\"UnitID1\"\nC;X17;K\"Cast1\"\n"
    "C;X1;Y2;K\"AOww\"\nC;X2;K\"AOww\"\nC;X3;K\"ground,structure,debris,enemy,neutral\"\n"
    "C;X4;K197\nC;X5;K180\nC;X7;K200\nC;X8;K110\nC;X9;K0\nC;X13;K7\nC;X14;K5\nC;X15;K\"BOww\"\nC;X17;K0\n"
    "C;X1;Y3;K\"ANst\"\nC;X2;K\"ANst\"\nC;X3;K\"ground,structure,debris,enemy,neutral\"\n"
    "C;X4;K147\nC;X5;K180\nC;X6;K300\nC;X7;K1000\nC;X8;K2\nC;X9;K55\nC;X10;K60\nC;X11;K275\nC;X12;K0.2\n"
    "C;X13;K30\nC;X14;K30\nC;X15;K\"BNst\"\nC;X17;K0\n"
    "C;X1;Y4;K\"ANdo\"\nC;X2;K\"ANdo\"\nC;X3;K\"air,ground,nonhero,organic\"\n"
    "C;X4;K153\nC;X5;K120\nC;X6;K650\nC;X8;K40\nC;X9;K1\nC;X10;K120\nC;X11;K5\nC;X13;K0\nC;X14;K0\n"
    "C;X15;K\"BNdo,BNdi\"\nC;X16;K\"nba2\"\nC;X17;K0\n"
    "C;X1;Y5;K\"ANto\"\nC;X2;K\"ANto\"\nC;X3;K\"_\"\n"
    "C;X4;K203\nC;X5;K120\nC;X6;K700\nC;X13;K40\nC;X14;K40\nC;X15;K\"BNto\"\nC;X16;K\"ntor\"\nC;X17;K0\n"
    "C;X1;Y6;K\"AOvd\"\nC;X2;K\"AOvd\"\nC;X3;K\"air,ground,friend,vuln,invu\"\n"
    "C;X4;K193\nC;X5;K180\nC;X7;K800\nC;X13;K30\nC;X14;K30\nC;X15;K\"BOvd,BOvc\"\nC;X17;K0\n"
    "E\n";

static UnitWeapons_t const cu_weapons = { .attacksEnabled = 1 };
static UnitBalance_t const cu_stats = { .strength = 20, .agility = 10, .intelligence = 15 };

/* The swapped-in AbilityData and what it replaced. */
typedef struct { slkTestData_t *rows, *old; } cuWorld_t;

/* Player CU_BOT is a computer whose AI script runs; CU_FOE and CU_PERSON are humans. */
static cuWorld_t cu_begin(void) {
    cuWorld_t w = { parse_slk_string(cu_abilities), NULL };
    mapInfo_t *info;
    reset_entities();
    setup_test_world();
    level.time = 1000;
    info = (mapInfo_t *)level.mapinfo;
    info->players[CU_PERSON].playerType = info->players[CU_FOE].playerType = kPlayerTypeHuman;
    info->players[CU_BOT].playerType = kPlayerTypeComputer;
    memset(level.alliances, 0, sizeof(level.alliances));
    w.old = G_SetSLKRows("AbilityData", w.rows);
    T_ASSERT(start_test_computer(CU_BOT));
    return w;
}

static void cu_end(cuWorld_t w) {
    G_BotStop(CU_BOT);
    G_SetSLKRows("AbilityData", w.old);
    free_slk_rows(w.rows);
}

/* A live armed ground unit on the ordinary thinker. */
static edict_t *cu_unit(uint32_t class_id, float x, float y, uint32_t player) {
    edict_t *unit = alloc_test_unit(class_id, x, y);
    unit->s.player = player;
    unit->svflags |= SVF_MONSTER;
    unit->stand = unit_stand; unit->die = unit_die; unit->think = monster_think;
    unit->movetype = MOVETYPE_STEP;
    unit->unitinfo.MoveSpeed = 270.0f;
    unit->collision = 16.0f;
    unit->targtype = TARG_GROUND;
    unit->health.value = unit->health.max_value = CU_LIFE;
    unit->mana.value = unit->mana.max_value = CU_MANA;
    unit->runtime.acquisition_range = 600.0f;
    unit->data.UnitWeapons = &cu_weapons;
    unit->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = WPN_NORMAL, .damageBase = 10, .numberOfDice = 1, .sidesPerDie = 1, .cooldown = 1.5f, .damagePoint = 0.3f, .range = 100.0f, .targetsAllowed = WC3_TARGET_FLAG_GROUND);
    gi.LinkEntity(unit); /* acquisition finds units through the area grid */
    unit->stand(unit);
    return unit;
}

/* A hero at (x, 0) of `player` that has learned `code`; a creep hero guards its camp. */
static edict_t *cu_hero(uint32_t class_id, float x, uint32_t player, uint32_t code) {
    edict_t *hero = cu_unit(class_id, x, 0, player);
    hero->data.UnitBalance = &cu_stats;
    unit_learnability(hero, code);
    if (player == PLAYER_NEUTRAL_AGGRESSIVE) G_CreepGuardInit(hero);
    return hero;
}

/* `count` enemy Footmen round a hero at the origin, all in his reach. Returns the last. */
static edict_t *cu_footmen(uint32_t count) {
    static vec2_t const at[] = { { 90, 0 }, { 0, 90 }, { 0, -90 }, { -90, 0 }, { 64, 64 }, { -64, -64 } };
    edict_t *last = NULL;
    FOR_LOOP(i, count) last = cu_unit(CU('h', 'f', 'o', 'o'), at[i].x, at[i].y, CU_FOE);
    return last;
}

static void cu_run(uint32_t frames) {
    FOR_LOOP(i, frames) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
        CM_ProcessPathJobs(65536);
    }
}

/* Runs until `unit`'s mana has dropped, a fight and ten cast slots at most: the proof of a cast. */
static bool cu_spent(edict_t *unit) {
    FOR_LOOP(i, CU_FIGHT + CU_WAIT) {
        if (unit->mana.value < CU_MANA - 0.5f) break;
        cu_run(1);
    }
    return unit->mana.value < CU_MANA - 0.5f;
}

/* Does a hero of the computer's with `life` cast his ultimate against `count` Footmen? */
static bool cu_casts(uint32_t class_id, uint32_t code, float life, uint32_t count) {
    cuWorld_t w = cu_begin();
    edict_t *hero = cu_hero(class_id, 0, CU_BOT, code);
    hero->health.value = life;
    cu_footmen(count);
    bool const spent = cu_spent(hero);
    cu_end(w);
    return spent;
}

/* The computer's Blademaster spins for a single Footman, and with 300 life left not even for three: 1.29.2 wants four then
 * (ai-spell-crowds.j, whirl-one and whirl-three-half). Ours wanted two, whatever his life. */
TEST(wc3_ai_cast_ultimates, computer_blademaster_bladestorms_one_footman_and_in_need_only_four) {
    uint32_t const blade = CU('O', 'b', 'l', 'a');
    T_ASSERT(!cu_casts(blade, CU_STORM, CU_LIFE, 0));
    T_ASSERT(cu_casts(blade, CU_STORM, CU_LIFE, 1));
    T_ASSERT(!cu_casts(blade, CU_STORM, 390, 3));
    T_ASSERT(cu_casts(blade, CU_STORM, 390, 4));
}

/* The computer's Beastmaster stampedes five Footmen, as 1.29.2's creep Beastmaster did 0.5 s into a fight with six, and
 * neither four nor three (ai-spell-crowds.j, stampede-three). Ours did it for two. */
TEST(wc3_ai_cast_ultimates, computer_beastmaster_stampedes_five_footmen_not_four) {
    uint32_t const beast = CU('N', 'b', 's', 't');
    T_ASSERT(!cu_casts(beast, CU_HERD, CU_LIFE, 4));
    T_ASSERT(cu_casts(beast, CU_HERD, CU_LIFE, 5));
}

/* Does the computer's Pit Lord with `life` doom one of `count` enemies, who has `left` life? */
static bool cu_dooms(float life, uint32_t count, float left, bool hero) {
    cuWorld_t w = cu_begin();
    edict_t *lord = cu_hero(CU('N', 'p', 'l', 'h'), 0, CU_BOT, CU_DOOM), *foe = cu_footmen(count);
    lord->health.value = life;
    foe->health.value = left;
    if (hero) foe->data.UnitBalance = &cu_stats;
    bool const spent = cu_spent(lord);
    if (spent) T_FEQ(lord->mana.value, CU_MANA - CU_DOOM_COST, 0.5f);
    cu_end(w);
    return spent;
}

/* The computer's Pit Lord dooms a Footman who has little life left while two more stand by for the Doom Guard to fight, and
 * anybody when he himself is weak (ai-spell-rules.j, doom-footman and doom-caster-390). An enemy hero, whom the row's
 * `nonhero` keeps out, gets no Doom. Ours doomed whomever he fought. */
TEST(wc3_ai_cast_ultimates, computer_pit_lord_dooms_the_dying_among_three_or_when_weak) {
    T_ASSERT(!cu_dooms(CU_LIFE, 3, CU_LIFE, false));
    T_ASSERT(!cu_dooms(CU_LIFE, 2, 190, false));
    T_ASSERT(cu_dooms(CU_LIFE, 3, 190, false));
    T_ASSERT(cu_dooms(390, 1, CU_LIFE, false));
    T_ASSERT(!cu_dooms(390, 1, CU_LIFE, true));
}

/* A human player's Blademaster, Beastmaster and Pit Lord cast nothing by themselves. */
TEST(wc3_ai_cast_ultimates, human_players_heroes_keep_their_ultimates) {
    cuWorld_t w = cu_begin();
    edict_t *storm = cu_hero(CU('O', 'b', 'l', 'a'), 0, CU_PERSON, CU_STORM);
    edict_t *herd = cu_hero(CU('N', 'b', 's', 't'), 40, CU_PERSON, CU_HERD);
    edict_t *doom = cu_hero(CU('N', 'p', 'l', 'h'), -40, CU_PERSON, CU_DOOM);

    doom->health.value = 390;
    cu_footmen(6);
    cu_run(CU_FIGHT + CU_WAIT);
    T_FEQ(storm->mana.value, CU_MANA, 0.5f);
    T_FEQ(herd->mana.value, CU_MANA, 0.5f);
    T_FEQ(doom->mana.value, CU_MANA, 0.5f);
    cu_end(w);
}

/* A creep Sea Witch with Tornado and a creep Shadow Hunter with Big Bad Voodoo fight three Footmen beside a wounded
 * creep and cast neither, as 1.29.2's creeps cast neither in 40 s against six Footmen, nor the Shadow Hunter beside
 * four creep Footmen at a quarter of their life. */
TEST(wc3_ai_cast_ultimates, creep_sea_witch_and_shadow_hunter_cast_no_tornado_or_voodoo) {
    cuWorld_t w = cu_begin();
    edict_t *witch = cu_hero(CU('N', 'n', 'g', 's'), 0, PLAYER_NEUTRAL_AGGRESSIVE, CU_WIND);
    edict_t *hunter = cu_hero(CU('O', 's', 'h', 'd'), -40, PLAYER_NEUTRAL_AGGRESSIVE, CU_VOODOO);
    edict_t *creep = cu_unit(CU('h', 'f', 'o', 'o'), -60, 60, PLAYER_NEUTRAL_AGGRESSIVE);

    creep->health.value = CU_LIFE * 0.25f;
    cu_footmen(3);
    cu_run(CU_FIGHT + CU_WAIT);
    T_FEQ(witch->mana.value, CU_MANA, 0.5f);
    T_FEQ(hunter->mana.value, CU_MANA, 0.5f);
    cu_end(w);
}

#endif
