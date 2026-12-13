#ifdef BZ_TESTS

/* A computer player's healers out of a fight heal as the creeps' do (#904). 1.29.2, measured on Plunder Isle with a
 * Human computer's healer beside its own Footman at 40% of 2000 life and no enemy near (ai-heal-computer-2.j and -3.j,
 * in the AI workers' notes): its Shadow Hunter and Furbolg Shaman healed nobody in 14 s, its Shadow Hunter not after a
 * fight either; its Paladin lit the Footman at full mana and nothing at half mana. The engine healed at once with all
 * three. The tests run the computer's AI script and the ordinary thinkers. */

#include "test.h"
#include "../skills/s_skills.h"

#define CI(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define CI_LIGHT CI('A', 'H', 'h', 'b')
#define CI_WAVE CI('A', 'O', 'h', 'w')
#define CI_BOT 2 // player slot; the computer player whose AI script runs
#define CI_MANA 500.0f // mana; every unit's pool
#define CI_LIFE 1000.0f // hit points; every unit's maximum
#define CI_HURT 400.0f // hit points; the probes' 40%
#define CI_LIGHT_COST 67.0f // mana; the fixture's Holy Light, not the stock 65
#define CI_LIGHT_HEAL 210.0f // hit points; the fixture's Holy Light, not the stock 200
#define CI_REGEN 10.0f // hit points or mana; more than a fixture unit's own regeneration over CI_QUIET
#define CI_QUIET 140 // frames; 14 s, the probes' scenes

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);
void CM_ProcessPathJobs(uint32_t work_budget);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

/* Holy Light, Rejuvenation (the Furbolg Shaman's ACr2, an alias of Arej) and Healing Wave as 1.29.2's AbilityData.slk
 * has them at rank 1, except the costs and amounts. */
static char const ci_abilities[] =
    "ID;PWXL;N;E\nB;X13;Y4;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"Cost1\"\nC;X5;K\"Cool1\"\nC;X6;K\"Rng1\"\n"
    "C;X7;K\"Area1\"\nC;X8;K\"DataA1\"\nC;X9;K\"DataB1\"\nC;X10;K\"DataC1\"\nC;X11;K\"Dur1\"\nC;X12;K\"BuffID1\"\n"
    "C;X13;K\"levels\"\n"
    "C;X1;Y2;K\"AHhb\"\nC;X2;K\"AHhb\"\nC;X3;K\"air,ground,organic,notself,invu,vuln,nonancient\"\n"
    "C;X4;K67\nC;X5;K5\nC;X6;K800\nC;X7;K0\nC;X8;K210\nC;X9;K0\nC;X13;K3\n"
    "C;X1;Y3;K\"ACr2\"\nC;X2;K\"Arej\"\nC;X3;K\"air,ground,friend,vuln,invu,self,organic,neutral\"\n"
    "C;X4;K141\nC;X5;K0\nC;X6;K400\nC;X7;K0\nC;X8;K400\nC;X9;K0\nC;X11;K12\nC;X12;K\"Brej\"\nC;X13;K1\n"
    "C;X1;Y4;K\"AOhw\"\nC;X2;K\"AOhw\"\nC;X3;K\"air,ground,friend,self,vuln,invu,organic\"\n"
    "C;X4;K87\nC;X5;K9\nC;X6;K700\nC;X7;K500\nC;X8;K140\nC;X9;K3\nC;X10;K0.25\nC;X13;K3\n"
    "E\n";

static UnitAbilities_t const ci_shaman = { .abilList = "ACr2" };
static UnitWeapons_t const ci_weapons = { .attacksEnabled = 1 };
static UnitBalance_t const ci_stats = { .strength = 20, .agility = 10, .intelligence = 15 };

typedef struct { slkTestData_t *rows, *old; } ciWorld_t;

/* Player CI_BOT is a computer whose AI script runs. */
static ciWorld_t ci_begin(void) {
    ciWorld_t w = { parse_slk_string(ci_abilities), NULL };
    reset_entities();
    setup_test_world();
    level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[CI_BOT].playerType = kPlayerTypeComputer;
    memset(level.alliances, 0, sizeof(level.alliances));
    w.old = G_SetSLKRows("AbilityData", w.rows);
    game.clients[CI_BOT].ps.number = CI_BOT;
    T_ASSERT(G_BotStart(&game.clients[CI_BOT].ps, "test_idle.ai", BOT_MELEE));
    return w;
}

static void ci_end(ciWorld_t w) {
    G_BotStop(CI_BOT);
    reset_entities();
    G_SetSLKRows("AbilityData", w.old);
    free_slk_rows(w.rows);
}

/* A live armed ground unit of the computer on the ordinary thinker, with `life` hit points. */
static edict_t *ci_unit(uint32_t class_id, float x, float y, float life) {
    edict_t *unit = alloc_test_unit(class_id, x, y);
    unit->s.player = CI_BOT;
    unit->svflags |= SVF_MONSTER;
    unit->stand = unit_stand; unit->die = unit_die; unit->think = monster_think;
    unit->movetype = MOVETYPE_STEP;
    unit->unitinfo.MoveSpeed = 270.0f;
    unit->collision = 16.0f;
    unit->targtype = TARG_GROUND;
    unit->health.max_value = CI_LIFE;
    unit->health.value = life;
    unit->mana.value = unit->mana.max_value = CI_MANA;
    unit->runtime.acquisition_range = 600.0f;
    unit->data.UnitWeapons = &ci_weapons;
    unit->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = WPN_NORMAL, .damageBase = 10, .numberOfDice = 1, .sidesPerDie = 1, .cooldown = 1.5f, .damagePoint = 0.3f, .range = 100.0f, .targetsAllowed = WC3_TARGET_FLAG_GROUND);
    gi.LinkEntity(unit); /* acquisition finds units through the area grid */
    unit->stand(unit);
    return unit;
}

/* The probes' scene: the healer at the origin, a Footman 300 south at 40%. A hero has learned `code`. */
static edict_t *ci_scene(uint32_t class_id, uint32_t code, edict_t **mate) {
    edict_t *healer = ci_unit(class_id, 0, 0, CI_LIFE);
    *mate = ci_unit(CI('h', 'f', 'o', 'o'), 0, -300, CI_HURT);
    if (code) healer->data.UnitBalance = &ci_stats, unit_learnability(healer, code);
    else healer->data.UnitAbilities = &ci_shaman;
    return healer;
}

static void ci_run(uint32_t frames) {
    FOR_LOOP(i, frames) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
        G_BotRunFrame();
        CM_ProcessPathJobs(65536);
    }
}

/* The Shadow Hunter sends no Healing Wave in 14 s. */
TEST(wc3_ai_computer_idle_heal, shadow_hunter_waits_for_a_fight) {
    ciWorld_t w = ci_begin();
    edict_t *mate, *hunter = ci_scene(CI('O', 's', 'h', 'd'), CI_WAVE, &mate);
    ci_run(CI_QUIET);
    T_FEQ(hunter->mana.value, CI_MANA, 0.001f);
    T_FEQ(mate->health.value, CI_HURT, CI_REGEN);
    ci_end(w);
}

/* The Furbolg Shaman casts no Rejuvenation in 14 s. */
TEST(wc3_ai_computer_idle_heal, shaman_waits_for_a_fight) {
    ciWorld_t w = ci_begin();
    edict_t *mate, *shaman = ci_scene(CI('n', 'f', 'r', 's'), 0, &mate);
    ci_run(CI_QUIET);
    T_NULL(unit_findstatus(mate, CI('B', 'r', 'e', 'j')));
    T_FEQ(shaman->mana.value, CI_MANA, 0.001f);
    ci_end(w);
}

/* At half its mana the Paladin lights nobody in 14 s. */
TEST(wc3_ai_computer_idle_heal, paladin_at_half_mana_lights_nobody) {
    ciWorld_t w = ci_begin();
    edict_t *mate, *paladin = ci_scene(CI('H', 'p', 'a', 'l'), CI_LIGHT, &mate);
    paladin->mana.value = CI_MANA * 0.5f;
    ci_run(CI_QUIET);
    T_ASSERT(paladin->mana.value > CI_MANA * 0.5f - 0.5f);
    T_FEQ(mate->health.value, CI_HURT, CI_REGEN);
    ci_end(w);
}

/* At full mana it lights the Footman once. */
TEST(wc3_ai_computer_idle_heal, paladin_at_full_mana_lights_once) {
    ciWorld_t w = ci_begin();
    edict_t *mate, *paladin = ci_scene(CI('H', 'p', 'a', 'l'), CI_LIGHT, &mate);
    ci_run(CI_QUIET);
    T_FEQ(paladin->mana.value, CI_MANA - CI_LIGHT_COST, CI_REGEN);
    T_FEQ(mate->health.value, CI_HURT + CI_LIGHT_HEAL, CI_REGEN);
    ci_end(w);
}

#endif
