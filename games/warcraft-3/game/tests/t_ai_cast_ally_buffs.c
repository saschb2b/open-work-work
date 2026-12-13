#ifdef BZ_TESTS

/* Issue #581, the buffs on a friend: the computer's and the creeps' cast policy cast none of Spirit Link, Unholy
 * Frenzy, Invisibility and Lightning Shield. 1.29.2's creep casters, measured with
 * tools/parity/probes/ai-cast-left-out.j, linked and frenzied the friends fighting beside them again and again (never
 * themselves), and never cast Invisibility or Lightning Shield in 40 s. Each test puts the casters into a fight
 * through the ordinary thinkers and runs simulation frames: no test calls the cast policy itself. */

#include "test.h"
#include "../skills/s_skills.h"

#define AY(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define AY_BOT 2 // player slot; the computer player whose AI script runs
#define AY_FOE 1 // player slot; the human enemy of every caster
#define AY_PERSON 0 // player slot; a human player's caster, which casts nothing by itself
#define AY_MANA 500.0f // mana; every caster's pool, more than any fixture spell costs
#define AY_LIFE 5000.0f // hit points; nothing dies of 10-damage attacks while a test runs
#define AY_LINK_COST 73.0f // mana; the fixture's Spirit Link, not the stock 75, so no constant can pass for it
#define AY_FRENZY_COST 47.0f // mana; the fixture's Unholy Frenzy, not the stock 50
#define AY_WAIT 30 // frames; ten 300 ms cast slots
#define AY_FIGHT 40 // frames; two full 1.5 s weapon cooldowns

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);
void CM_ProcessPathJobs(uint32_t work_budget);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

/* The rows as 1.29.2's AbilityData.slk has them (target lists, cooldown, range, Area, data, durations, BuffID),
 * except the costs. Unholy Frenzy's list names no side, Spirit Link's `friend,self`, Lightning Shield's `friend` and
 * `enemy` both. */
static char const ay_abilities[] =
    "ID;PWXL;N;E\nB;X12;Y5;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"Cost1\"\nC;X5;K\"Cool1\"\nC;X6;K\"Rng1\"\n"
    "C;X7;K\"Area1\"\nC;X8;K\"DataA1\"\nC;X9;K\"DataB1\"\nC;X10;K\"Dur1\"\nC;X11;K\"HeroDur1\"\nC;X12;K\"BuffID1\"\n"
    "C;X1;Y2;K\"Aspl\"\nC;X2;K\"Aspl\"\nC;X3;K\"air,ground,friend,self,organic\"\n"
    "C;X4;K73\nC;X5;K0\nC;X6;K750\nC;X7;K500\nC;X8;K0.5\nC;X9;K4\nC;X10;K75\nC;X11;K75\nC;X12;K\"Bspl\"\n"
    "C;X1;Y3;K\"Auhf\"\nC;X2;K\"Auhf\"\nC;X3;K\"air,ground,organic\"\n"
    "C;X4;K47\nC;X5;K1\nC;X6;K500\nC;X8;K0.75\nC;X9;K4\nC;X10;K45\nC;X11;K45\nC;X12;K\"BUhf\"\n"
    "C;X1;Y4;K\"Aivs\"\nC;X2;K\"Aivs\"\nC;X3;K\"air,ground,organic,friend,nonsapper,neutral\"\n"
    "C;X4;K53\nC;X5;K0\nC;X6;K300\nC;X8;K0\nC;X10;K120\nC;X11;K120\nC;X12;K\"Binv\"\n"
    "C;X1;Y5;K\"Alsh\"\nC;X2;K\"Alsh\"\nC;X3;K\"ground,friend,enemy,neutral\"\n"
    "C;X4;K97\nC;X5;K3\nC;X6;K600\nC;X7;K160\nC;X8;K20\nC;X10;K20\nC;X11;K20\nC;X12;K\"Blsh,Blsa\"\n"
    "E\n";

static UnitWeapons_t const ay_weapons = { .attacksEnabled = 1 };
static UnitAbilities_t const ay_walker = { .abilList = "Aspl" }, ay_necro = { .abilList = "Auhf" };
static UnitAbilities_t const ay_sorc = { .abilList = "Aivs" }, ay_shaman = { .abilList = "Alsh" };

/* The swapped-in AbilityData and what it replaced. */
typedef struct { slkTestData_t *rows, *old; } ayWorld_t;

/* Player AY_BOT is a computer whose AI script runs; AY_FOE and AY_PERSON are humans. */
static ayWorld_t ay_begin(void) {
    ayWorld_t w = { parse_slk_string(ay_abilities), NULL };
    mapInfo_t *info;
    reset_entities();
    setup_test_world();
    level.time = 1000;
    info = (mapInfo_t *)level.mapinfo;
    info->players[AY_PERSON].playerType = info->players[AY_FOE].playerType = kPlayerTypeHuman;
    info->players[AY_BOT].playerType = kPlayerTypeComputer;
    memset(level.alliances, 0, sizeof(level.alliances));
    w.old = G_SetSLKRows("AbilityData", w.rows);
    game.clients[AY_BOT].ps.number = AY_BOT;
    T_ASSERT(G_BotStart(&game.clients[AY_BOT].ps, "test_idle.ai", BOT_MELEE));
    return w;
}

static void ay_end(ayWorld_t w) {
    G_BotStop(AY_BOT);
    G_SetSLKRows("AbilityData", w.old);
    free_slk_rows(w.rows);
}

/* A live armed ground unit on the ordinary thinker, carrying `abilities` when given; a creep guards its camp. */
static edict_t *ay_unit(uint32_t class_id, float x, float y, uint32_t player, UnitAbilities_t const *abilities) {
    edict_t *unit = alloc_test_unit(class_id, x, y);
    unit->s.player = player;
    unit->svflags |= SVF_MONSTER;
    unit->stand = unit_stand; unit->die = unit_die; unit->think = monster_think;
    unit->movetype = MOVETYPE_STEP;
    unit->unitinfo.MoveSpeed = 270.0f;
    unit->collision = 16.0f;
    unit->targtype = TARG_GROUND;
    unit->health.value = unit->health.max_value = AY_LIFE;
    unit->mana.value = unit->mana.max_value = AY_MANA;
    unit->runtime.acquisition_range = 600.0f;
    unit->data.UnitWeapons = &ay_weapons;
    if (abilities) unit->data.UnitAbilities = abilities;
    unit->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = WPN_NORMAL, .damageBase = 10, .numberOfDice = 1, .sidesPerDie = 1, .cooldown = 1.5f, .damagePoint = 0.3f, .range = 100.0f, .targetsAllowed = WC3_TARGET_FLAG_GROUND);
    gi.LinkEntity(unit); /* acquisition finds units through the area grid */
    unit->stand(unit);
    if (player == PLAYER_NEUTRAL_AGGRESSIVE) G_CreepGuardInit(unit);
    return unit;
}

static void ay_run(uint32_t frames) {
    FOR_LOOP(i, frames) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
        CM_ProcessPathJobs(65536);
    }
}

/* Runs until `unit`'s mana has dropped, a fight and ten cast slots at most: the proof of a cast. */
static bool ay_spent(edict_t *unit) {
    FOR_LOOP(i, AY_FIGHT + AY_WAIT) {
        if (unit->mana.value < AY_MANA - 0.5f) break;
        ay_run(1);
    }
    return unit->mana.value < AY_MANA - 0.5f;
}

/* A caster of `player` at the origin carrying `abilities`, two enemy Footmen in its reach, and a Footman of its side
 * fighting them beside it when `friend` is set. Returns the caster; the friend, if any, through `pal`. */
static edict_t *ay_scene(uint32_t class_id, uint32_t player, UnitAbilities_t const *abilities, edict_t **pal) {
    edict_t *caster = ay_unit(class_id, 0, 0, player, abilities);
    ay_unit(AY('h', 'f', 'o', 'o'), 90, 0, AY_FOE, NULL);
    ay_unit(AY('h', 'f', 'o', 'o'), 90, 80, AY_FOE, NULL);
    if (pal) *pal = ay_unit(AY('h', 'f', 'o', 'o'), 20, 80, player, NULL);
    return caster;
}

/* The computer's Spirit Walker links the Footman fighting beside it, and alone it links nobody: not itself. */
TEST(wc3_ai_cast_ally_buffs, computer_spirit_walker_links_a_fighting_friend_not_itself) {
    ayWorld_t w = ay_begin();
    edict_t *pal, *walker = ay_scene(AY('o', 's', 'p', 'w'), AY_BOT, &ay_walker, &pal);

    T_ASSERT(ay_spent(walker));
    T_FEQ(walker->mana.value, AY_MANA - AY_LINK_COST, 0.5f);
    T_ASSERT(G_UnitStatusLevel(pal, AY('B', 's', 'p', 'l')) > 0);
    ay_end(w);

    w = ay_begin();
    walker = ay_scene(AY('o', 's', 'p', 'w'), AY_BOT, &ay_walker, NULL);
    T_ASSERT(!ay_spent(walker));
    ay_end(w);
}

/* The computer's Necromancer frenzies the Footman fighting beside it, and alone it frenzies nobody: not itself. */
TEST(wc3_ai_cast_ally_buffs, computer_necromancer_frenzies_a_fighting_friend_not_itself) {
    ayWorld_t w = ay_begin();
    edict_t *pal, *necro = ay_scene(AY('u', 'n', 'e', 'c'), AY_BOT, &ay_necro, &pal);

    T_ASSERT(ay_spent(necro));
    T_FEQ(necro->mana.value, AY_MANA - AY_FRENZY_COST, 0.5f);
    T_ASSERT(G_UnitStatusLevel(pal, AY('B', 'U', 'h', 'f')) > 0);
    ay_end(w);

    w = ay_begin();
    necro = ay_scene(AY('u', 'n', 'e', 'c'), AY_BOT, &ay_necro, NULL);
    T_ASSERT(!ay_spent(necro));
    ay_end(w);
}

/* A human player's Spirit Walker and Necromancer cast nothing by themselves. */
TEST(wc3_ai_cast_ally_buffs, human_players_casters_buff_nobody) {
    ayWorld_t w = ay_begin();
    edict_t *pal, *walker = ay_scene(AY('o', 's', 'p', 'w'), AY_PERSON, &ay_walker, &pal);
    edict_t *necro = ay_unit(AY('u', 'n', 'e', 'c'), -30, -60, AY_PERSON, &ay_necro);

    ay_run(AY_FIGHT + AY_WAIT);
    T_FEQ(walker->mana.value, AY_MANA, 0.5f);
    T_FEQ(necro->mana.value, AY_MANA, 0.5f);
    ay_end(w);
}

/* A creep Sorceress with Invisibility and a creep Shaman with Lightning Shield fight beside a creep Footman and
 * cast neither, as 1.29.2's creeps cast neither in 40 s beside four fighting Footmen. */
TEST(wc3_ai_cast_ally_buffs, creep_sorceress_and_shaman_cast_no_invisibility_or_lightning_shield) {
    ayWorld_t w = ay_begin();
    edict_t *pal, *sorc = ay_scene(AY('h', 's', 'o', 'r'), PLAYER_NEUTRAL_AGGRESSIVE, &ay_sorc, &pal);
    edict_t *shaman = ay_unit(AY('o', 's', 'h', 'm'), -30, -60, PLAYER_NEUTRAL_AGGRESSIVE, &ay_shaman);

    ay_run(AY_FIGHT + AY_WAIT);
    T_FEQ(sorc->mana.value, AY_MANA, 0.5f);
    T_FEQ(shaman->mana.value, AY_MANA, 0.5f);
    ay_end(w);
}

#endif
