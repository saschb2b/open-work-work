#ifdef BZ_TESTS
/*
 * t_chat_cheats_spells.c — the whosyourdaddy, thereisnospoon and thedudeabides chat cheats (issue #623), as 1.29.2
 * measured them (docs/games/warcraft-3/chat-cheats.md): under whosyourdaddy an attack of the player's kills in one hit
 * and an attack on the player's unit does nothing; under thereisnospoon a spell costs no mana; turning thedudeabides
 * on ends every running cooldown of the player's units, and a cast after it cools down as before.
 */
#include "test.h"
#include "../skills/s_skills.h"

#define CCS_HOLY MAKEFOURCC('A', 'H', 'h', 'b')
#define CCS_MANA 255.0f // mana; the probe Paladin's, more than Holy Light's 65
#define CCS_FRAMES 10 // frames; 1 s, past the cast's effect and well inside its 5 s cooldown

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

/* Holy Light as AbilityData has it: 65 mana, a 5 s cooldown, 200 healed. */
static char const ccs_abilities[] =
    "ID;PWXL;N;E\nB;X8;Y2;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"targs1\"\nC;X5;K\"Rng1\"\nC;X6;K\"Cost1\"\n"
    "C;X7;K\"DataA1\"\nC;X8;K\"Cool1\"\n"
    "C;X1;Y2;K\"AHhb\"\nC;X2;K\"AHhb\"\nC;X3;K1\nC;X4;K\"air,ground,organic,notself,invu,vuln,nonancient\"\n"
    "C;X5;K800\nC;X6;K65\nC;X7;K200\nC;X8;K5\n"
    "E\n";

static UnitAbilities_t const ccs_paladin = { .abilList = "AHhb" };
static UnitWeapons_t const ccs_weapons = { .attacksEnabled = 3 };

typedef struct { slkTestData_t *rows, *old; edict_t *pal, *foot, *foe; } ccsWorld_t;

static uint32_t ccs_deaths;
static void ccs_die(edict_t *self, edict_t *attacker) { (void)self; (void)attacker; ccs_deaths++; }

static edict_t *ccs_unit(uint32_t player, float x, UnitAbilities_t const *abilities) {
    edict_t *unit = alloc_test_unit(MAKEFOURCC('h', 'f', 'o', 'o'), x, 0.0f);
    unit->spawn_time = G_Time(); unit->s.player = player; unit->svflags |= SVF_MONSTER; unit->targtype = TARG_GROUND;
    unit->stand = unit_stand; unit->collision = 16.0f; unit_stand(unit);
    unit->health.max_value = 420.0f; unit->health.value = 100.0f;
    unit->mana.value = unit->mana.max_value = CCS_MANA;
    unit->data.UnitAbilities = abilities;
    unit->data.UnitWeapons = &ccs_weapons;
    unit->die = ccs_die;
    return unit;
}

/* A single-player game: player 0's Paladin and hurt footman, an enemy footman of player 1. */
static ccsWorld_t ccs_begin(void) {
    ccsWorld_t w;
    reset_entities(); setup_test_world(); level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    game.clients[0].chat_cheats = 0;
    w.rows = parse_slk_string(ccs_abilities);
    w.old = G_SetSLKRows("AbilityData", w.rows);
    w.pal = ccs_unit(0, -150.0f, &ccs_paladin);
    w.foot = ccs_unit(0, 0.0f, NULL);
    w.foe = ccs_unit(1, 100.0f, NULL);
    T_ASSERT(G_IsSinglePlayer());
    return w;
}

static void ccs_end(ccsWorld_t *w) {
    game.clients[0].chat_cheats = 0;
    G_SetSLKRows("AbilityData", w->old);
    free_slk_rows(w->rows);
    reset_entities(); setup_test_world();
}

static void ccs_say(cstring_t text) { G_ClientCommand(G_GetPlayerEntityByNumber(0), 2, (cstring_t[]){ "say", text }); }

static void ccs_run(void) {
    FOR_LOOP(i, CCS_FRAMES) {
        level.time += FRAMETIME;
        G_RunEntities();
    }
}

/* Whether the Paladin takes Holy Light on the hurt footman, then runs past its effect. */
static bool ccs_cast(ccsWorld_t *w) {
    bool const took = S_CastUnitTargetSpell(w->pal, CCS_HOLY, w->foot);
    w->foot->health.value = 100.0f;
    ccs_run();
    w->foot->health.value = 100.0f;
    return took;
}

/* whosyourdaddy: the footman's attack kills the enemy in one hit and the enemy's attack does nothing. */
TEST(wc3_chat_cheats_spells, whosyourdaddy_kills_in_one_hit_and_takes_no_attack) {
    ccsWorld_t w = ccs_begin();
    w.foot->health.value = 420.0f;
    ccs_say("whosyourdaddy");
    T_DamageEx(w.foot, w.foe, 12, true);
    T_FEQ(w.foot->health.value, 420.0f, 0.01f);
    ccs_deaths = 0;
    T_DamageEx(w.foe, w.foot, 12, true);
    T_FEQ(w.foe->health.value, 0.0f, 0.01f);
    T_EQ(ccs_deaths, 1u);
    ccs_end(&w);
}

/* Off again, attacks hurt as before. */
TEST(wc3_chat_cheats_spells, whosyourdaddy_off_lets_attacks_hurt) {
    ccsWorld_t w = ccs_begin();
    w.foot->health.value = 420.0f;
    ccs_say("whosyourdaddy");
    ccs_say("whosyourdaddy");
    T_DamageEx(w.foot, w.foe, 12, true);
    T_FEQ(w.foot->health.value, 408.0f, 0.01f);
    ccs_end(&w);
}

/* thereisnospoon: Holy Light costs 65 mana before, none under the cheat; the mana is not filled. */
TEST(wc3_chat_cheats_spells, thereisnospoon_spends_no_mana) {
    ccsWorld_t w = ccs_begin();
    T_ASSERT(ccs_cast(&w));
    T_FEQ(w.pal->mana.value, CCS_MANA - 65.0f, 0.5f);
    S_SpellResetCooldowns(w.pal);
    ccs_say("thereisnospoon");
    T_ASSERT(ccs_cast(&w));
    T_FEQ(w.pal->mana.value, CCS_MANA - 65.0f, 0.5f);
    ccs_end(&w);
}

/* thedudeabides on ends the running cooldown; the next cast cools down for its 5 s as before. */
TEST(wc3_chat_cheats_spells, thedudeabides_ends_running_cooldowns) {
    ccsWorld_t w = ccs_begin();
    T_ASSERT(ccs_cast(&w));
    T_ASSERT(!ccs_cast(&w));
    ccs_say("thedudeabides");
    T_ASSERT(ccs_cast(&w));
    T_ASSERT(!ccs_cast(&w));
    ccs_end(&w);
}

#endif
