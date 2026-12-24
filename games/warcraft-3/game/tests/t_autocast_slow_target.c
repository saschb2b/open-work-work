#ifdef BZ_TESTS

/* Who an autocast debuff and Inner Fire go to (issue #622). Measured in 1.29.2 with JASS probe maps (autocast.md):
 * Slow, Curse and Faerie Fire went only to an enemy attacking a unit of the caster's own or an allied player, also
 * while it walked there under an Attack order; never to one that stood, walked by or attacked another player's or a
 * neutral unit. Inner Fire went to a friend attacking, never to one walking by. The engine took any unit of the side
 * in range. Each case lets the idle thinker cast in simulation frames. */

#include "test.h"
#include "../skills/s_skills.h"

#define AST(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define AST_MANA 500.0f // mana; every caster's start, of 1000, so a cast shows and nothing regenerates past it
#define AST_LIFE 5000.0f // hit points; nothing dies while a test runs
#define AST_NEAR 120.0f // world units; the nearer unit from the caster, inside every cast range here
#define AST_FAR 300.0f // world units; the farther unit, inside every cast range too (Inner Fire's 500 is the least)
#define AST_WAIT 12 // frames; four 300 ms acquisition slots, the "few scheduler intervals" a cast may take
#define AST_ALLY 2 // player; allied with the caster's player 0 in every test
#define AST_OTHER 3 // player; an enemy of players 0 and 1 alike
#define AST_START 5000 // ms; the game clock, past the 3 s a debuff caster waits after it was made (issue #737)

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);
void CM_ProcessPathJobs(uint32_t work_budget);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

/* The four rows as 1.29.2's AbilityData.slk has them. */
static char const ast_abilities[] =
    "ID;PWXL;N;E\nB;X11;Y5;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"targs1\"\nC;X5;K\"Cost1\"\nC;X6;K\"Cool1\"\n"
    "C;X7;K\"Rng1\"\nC;X8;K\"Dur1\"\nC;X9;K\"HeroDur1\"\nC;X10;K\"BuffID1\"\nC;X11;K\"DataA1\"\n"
    "C;X1;Y2;K\"Aslo\"\nC;X2;K\"Aslo\"\nC;X3;K1\nC;X4;K\"air,ground,enemy\"\n"
    "C;X5;K50\nC;X6;K1\nC;X7;K700\nC;X8;K60\nC;X9;K10\nC;X10;K\"Bslo\"\nC;X11;K0.6\n"
    "C;X1;Y3;K\"Acrs\"\nC;X2;K\"Acrs\"\nC;X3;K1\nC;X4;K\"air,ground,enemy,organic,neutral\"\n"
    "C;X5;K40\nC;X6;K1\nC;X7;K700\nC;X8;K120\nC;X9;K60\nC;X10;K\"Bcrs\"\nC;X11;K0.33\n"
    "C;X1;Y4;K\"Afae\"\nC;X2;K\"Afae\"\nC;X3;K1\nC;X4;K\"air,ground,enemy,neutral\"\n"
    "C;X5;K45\nC;X6;K1\nC;X7;K700\nC;X8;K90\nC;X9;K60\nC;X10;K\"Bfae\"\nC;X11;K2\n"
    "C;X1;Y5;K\"Ainf\"\nC;X2;K\"Ainf\"\nC;X3;K1\nC;X4;K\"air,ground,friend,neutral,self\"\n"
    "C;X5;K35\nC;X6;K1\nC;X7;K500\nC;X8;K60\nC;X9;K60\nC;X10;K\"Binf\"\nC;X11;K0.1\n"
    "E\n";

/* One autocast ability: the caster's list, the rawcode, the buff it leaves. */
typedef struct { UnitAbilities_t abils; uint32_t code; cstring_t buff; } astCase_t;

static astCase_t const ast_debuffs[] = {
    { { .abilList = "Aslo" }, AST('A','s','l','o'), "Bslo" }, /* Sorceress */
    { { .abilList = "Acrs" }, AST('A','c','r','s'), "Bcrs" }, /* Banshee */
    { { .abilList = "Afae" }, AST('A','f','a','e'), "Bfae" }, /* Druid of the Talon */
};
static astCase_t const ast_inner_fire = { { .abilList = "Ainf" }, AST('A','i','n','f'), "Binf" }; /* Priest */

/* The swapped-in table and what it replaced. */
typedef struct { slkTestData_t *abils, *old; } astWorld_t;

static astWorld_t ast_begin(void) {
    astWorld_t w = { parse_slk_string(ast_abilities) };
    reset_entities(); setup_test_world(); level.time = AST_START;
    FOR_LOOP(i, 4) ((mapInfo_t *)level.mapinfo)->players[i].playerType = kPlayerTypeHuman;
    memset(level.alliances, 0, sizeof(level.alliances));
    level.alliances[0][AST_ALLY] = level.alliances[AST_ALLY][0] =
        1u << ALLIANCE_PASSIVE | 1u << ALLIANCE_SHARED_SPELLS; // an ally; passive alone is neutral (#2931)
    w.old = G_SetSLKRows("AbilityData", w.abils);
    return w;
}

static void ast_end(astWorld_t w) {
    G_SetSLKRows("AbilityData", w.old);
    free_slk_rows(w.abils);
}

/* A live unit on the ordinary thinker with a melee attack it only uses when ordered: it stands otherwise. */
static edict_t *ast_unit(float x, float y, uint32_t player, UnitAbilities_t const *abilities) {
    edict_t *unit = alloc_test_unit(AST('h', 'f', 'o', 'o'), x, y);
    unit->s.player = player; unit->svflags |= SVF_MONSTER;
    unit->stand = unit_stand; unit->die = unit_die; unit->think = monster_think;
    unit->movetype = MOVETYPE_STEP; unit->collision = 16.0f; unit->targtype = TARG_GROUND;
    unit->health.value = unit->health.max_value = AST_LIFE;
    unit->mana.value = AST_MANA; unit->mana.max_value = 2.0f * AST_MANA;
    unit->unit_state->attack1.type = ATK_NORMAL; unit->unit_state->attack1.range = 100.0f;
    unit->unit_state->attack1.targetsAllowed = WC3_TARGET_FLAG_GROUND;
    if (abilities) unit->data.UnitAbilities = abilities;
    gi.LinkEntity(unit);
    unit->stand(unit);
    return unit;
}

static void ast_run(uint32_t frames) {
    FOR_LOOP(i, frames) {
        level.time += FRAMETIME; level.framenum++;
        G_RunEntities(); CM_ProcessPathJobs(65536);
    }
}

static bool ast_has(edict_t *unit, cstring_t buff) { return G_UnitStatusLevel(unit, FS_SLKKey(buff)) != 0; }

/* A caster of player 0 with the case's autocast on. */
static edict_t *ast_caster(astCase_t const *c) {
    edict_t *caster = ast_unit(0, 0, 0, &c->abils);
    caster->unit_state->attack1.type = ATK_NONE;
    T_ASSERT(G_SetUnitAutocast(caster, c->code, true));
    return caster;
}

/* An enemy standing nearer than one fighting another player's unit: neither is cast on. */
TEST(wc3_autocast_slow_target, a_debuff_passes_over_an_enemy_that_does_not_attack_its_side) {
    FOR_LOOP(i, sizeof(ast_debuffs) / sizeof(ast_debuffs[0])) {
        astCase_t const *c = ast_debuffs + i;
        astWorld_t w = ast_begin();
        edict_t *caster = ast_caster(c), *idle = ast_unit(AST_NEAR, 0, 1, NULL);
        edict_t *brawler = ast_unit(AST_FAR, 0, 1, NULL), *other = ast_unit(AST_FAR + 60.0f, 0, AST_OTHER, NULL);
        order_attack(brawler, other);
        ast_run(AST_WAIT);
        T_ASSERT(!ast_has(idle, c->buff));
        T_ASSERT(!ast_has(brawler, c->buff));
        T_FEQ(caster->mana.value, AST_MANA, 0.001f);
        ast_end(w);
    }
}

/* An enemy attacking the caster's Peasant is cast on, though an idle enemy stands nearer. */
TEST(wc3_autocast_slow_target, a_debuff_goes_to_an_enemy_attacking_its_side) {
    FOR_LOOP(i, sizeof(ast_debuffs) / sizeof(ast_debuffs[0])) {
        astCase_t const *c = ast_debuffs + i;
        astWorld_t w = ast_begin();
        edict_t *caster = ast_caster(c), *idle = ast_unit(AST_NEAR, 0, 1, NULL);
        edict_t *brawler = ast_unit(AST_FAR, 0, 1, NULL), *mine = ast_unit(AST_FAR + 60.0f, 0, 0, NULL);
        order_attack(brawler, mine);
        ast_run(AST_WAIT);
        T_ASSERT(ast_has(brawler, c->buff));
        T_ASSERT(!ast_has(idle, c->buff));
        ast_end(w);
        (void)caster;
    }
}

/* An attack on an ally's unit, and one still walking to the caster's unit under an Attack order, count too. */
TEST(wc3_autocast_slow_target, slow_goes_to_an_enemy_attacking_an_ally_or_walking_to_attack) {
    astWorld_t w = ast_begin();
    ast_caster(ast_debuffs);
    edict_t *ally = ast_unit(AST_NEAR + 60.0f, 0, AST_ALLY, NULL), *brawler = ast_unit(AST_NEAR, 0, 1, NULL);
    order_attack(brawler, ally);
    ast_run(AST_WAIT);
    T_ASSERT(ast_has(brawler, "Bslo"));
    ast_end(w);
    w = ast_begin();
    ast_caster(ast_debuffs);
    edict_t *far = ast_unit(-2000.0f, 0, 0, NULL), *walker = ast_unit(AST_FAR, 0, 1, NULL);
    order_attack(walker, far);
    ast_run(AST_WAIT);
    T_ASSERT(ast_has(walker, "Bslo"));
    T_ASSERT(Vector2_distance(&walker->s.origin2, &far->s.origin2) > 1000.0f);
    ast_end(w);
}

/* An enemy paused in its attack attacks nobody (#3358, crow-landing-autocast.j foe-druid); let go, it is cast on. */
TEST(wc3_autocast_slow_target, a_debuff_waits_for_a_paused_attacker) {
    FOR_LOOP(i, sizeof(ast_debuffs) / sizeof(ast_debuffs[0])) {
        astCase_t const *c = ast_debuffs + i;
        astWorld_t w = ast_begin();
        ast_caster(c);
        edict_t *brawler = ast_unit(AST_FAR, 0, 1, NULL), *mine = ast_unit(AST_FAR + 60.0f, 0, 0, NULL);
        order_attack(brawler, mine);
        G_PauseUnit(brawler, true);
        ast_run(AST_WAIT);
        T_ASSERT(!ast_has(brawler, c->buff));
        G_PauseUnit(brawler, false);
        ast_run(AUTOCAST_SCAN_PERIOD / FRAMETIME); /* seen at the caster's next idle scan (#1247) */
        T_ASSERT(ast_has(brawler, c->buff));
        ast_end(w);
    }
}

/* Inner Fire goes to a friend attacking, not to a nearer one standing. */
TEST(wc3_autocast_slow_target, inner_fire_goes_to_a_friend_attacking) {
    astWorld_t w = ast_begin();
    edict_t *priest = ast_caster(&ast_inner_fire), *idle = ast_unit(AST_NEAR, 0, 0, NULL);
    edict_t *fighter = ast_unit(AST_FAR, 0, 0, NULL), *enemy = ast_unit(AST_FAR + 60.0f, 0, 1, NULL);
    ast_run(AST_WAIT);
    T_ASSERT(!ast_has(idle, "Binf"));
    T_ASSERT(!ast_has(fighter, "Binf"));
    T_FEQ(priest->mana.value, AST_MANA, 0.001f);
    order_attack(fighter, enemy);
    ast_run(AUTOCAST_SCAN_PERIOD / FRAMETIME); /* the fighter is seen at the Priest's next idle scan (#1247) */
    T_ASSERT(ast_has(fighter, "Binf"));
    T_ASSERT(!ast_has(idle, "Binf"));
    ast_end(w);
}

#endif
