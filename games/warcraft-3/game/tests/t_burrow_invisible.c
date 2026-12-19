#ifdef BZ_TESTS

/* A burrowed Crypt Fiend is invisible to enemies (issue #1685). Retail 1.29.2 (the discovery sweep's
 * unit-stealth-cargo.j, IsUnitInvisible(u, Player(1)) logged on every change): four Fiends ordered burrow at map start
 * turned invisible at 1.5 s, the burrow's end, and a fifth ordered at 1 s at 2.5 s; all stayed so to 30 s. Neither
 * form's data has Permanent Invisibility (ucrm lists Aspa, Abur, Aiun), so Burrow gives it. The engine's stayed
 * visible. */

#include "t_utils.h"
#include "world/unit_tint.h"

#define BIV_START 1000u // milliseconds; level.time when every test orders
#define BIV_FRAMES 20u // frames; 2.0 s, past the 1.45 s burrow
#define BIV_ENEMY 1u // player; the one that looks at player 0's Fiend

static char const biv_abilities[] =
    "ID;PWXL;N;E\nB;X7;Y2;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"Dur1\"\nC;X5;K\"DataA1\"\nC;X6;K\"DataB1\"\n"
    "C;X7;K\"UnitID1\"\n"
    "C;X1;Y2;K\"Abur\"\nC;X2;K\"Abur\"\nC;X3;K1\nC;X4;K1.45\nC;X5;K\"ucry\"\nC;X6;K1\nC;X7;K\"ucrm\"\nE\n";
static char const biv_unit_ui[] =
    "ID;PWXL;N;EBB;Y3;X2\nC;Y1;X1;K\"unitUIID\"\nC;Y1;X2;K\"file\"\n"
    "C;Y2;X1;K\"ucry\"\nC;Y2;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\n"
    "C;Y3;X1;K\"ucrm\"\nC;Y3;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\nE\n";
static char const biv_unit_data[] =
    "ID;PWXL;N;EBB;Y3;X3\nC;Y1;X1;K\"unitID\"\nC;Y1;X2;K\"targType\"\nC;Y1;X3;K\"movetp\"\n"
    "C;Y2;X1;K\"ucry\"\nC;Y2;X2;K\"ground\"\nC;Y2;X3;K\"foot\"\n"
    "C;Y3;X1;K\"ucrm\"\nC;Y3;X2;K\"ground\"\nC;Y3;X3;K\"\"\nE\n";
static char const biv_unit_balance[] =
    "ID;PWXL;N;EBB;Y3;X2\nC;Y1;X1;K\"unitBalanceID\"\nC;Y1;X2;K\"realHP\"\n"
    "C;Y2;X1;K\"ucry\"\nC;Y2;X2;K550\nC;Y3;X1;K\"ucrm\"\nC;Y3;X2;K550\nE\n";
static char const biv_unit_abilities[] =
    "ID;PWXL;N;E\nB;X2;Y3;D0\nC;X1;Y1;K\"unitAbilID\"\nC;X2;K\"abilList\"\n"
    "C;X1;Y2;K\"ucry\"\nC;X2;K\"Abur\"\nC;X1;Y3;K\"ucrm\"\nC;X2;K\"Abur\"\nE\n";
static char const biv_profile[] = "[Abur]\nOrder=burrow\nUnorder=unburrow\n";
#define BIV_TABLES 5 // the SLK tables Burrow reads, each with its fixture text
static char const *const biv_tables[BIV_TABLES] = { "AbilityData", "UnitUI", "UnitData", "UnitBalance", "UnitAbilities" };

typedef struct { slkTestData_t *rows[BIV_TABLES], *old[BIV_TABLES]; cstring_t (*cvar)(cstring_t, cstring_t); } bivFix_t;

/* Burrow is The Frozen Throne's, unlocked by Rubu. */
static cstring_t biv_cvar(cstring_t name, cstring_t fallback) { return !strcmp(name, "fs_expansion") ? "1" : fallback; }

/* Player 0's Fiend of `type` at the origin, with Burrow researched; player 1 its enemy with no shared vision. */
static edict_t *biv_begin(bivFix_t *fix, uint32_t type) {
    char const *const texts[BIV_TABLES] = {
        biv_abilities, biv_unit_ui, biv_unit_data, biv_unit_balance, biv_unit_abilities
    };
    gameClient_t *const owner = &game.clients[0];
    edict_t *unit;

    reset_entities(); setup_test_world(); level.time = BIV_START;
    FOR_LOOP(i, BIV_TABLES) fix->rows[i] = parse_slk_string(texts[i]), fix->old[i] = G_SetSLKRows(biv_tables[i], fix->rows[i]);
    T_ASSERT(G_TestPushAbilityConfig(biv_profile));
    owner->ps.number = 0;
    fix->cvar = gi.CvarString, gi.CvarString = biv_cvar;
    G_SetPlayerTechMaxAllowed(owner, MAKEFOURCC('R','u','b','u'), 1);
    G_SetPlayerTechResearched(owner, MAKEFOURCC('R','u','b','u'), 1);
    unit = alloc_test_unit(type, 0, 0);
    unit->svflags |= SVF_MONSTER; unit->s.player = 0; unit->targtype = TARG_GROUND;
    unit->stand = unit_stand; unit->die = unit_die; unit->think = monster_think; unit->movetype = MOVETYPE_STEP;
    SP_SpawnUnit(unit); /* the spawn's A_UNIT_INIT, as a map-placed unit gets it */
    unit_stand(unit);
    return unit;
}

static void biv_end(bivFix_t *fix) {
    G_SetPlayerTechResearched(&game.clients[0], MAKEFOURCC('R','u','b','u'), 0);
    G_SetPlayerTechMaxAllowed(&game.clients[0], MAKEFOURCC('R','u','b','u'), -1);
    gi.CvarString = fix->cvar;
    G_TestPopAbilityConfig();
    reset_entities();
    FOR_LOOP(i, BIV_TABLES) G_SetSLKRows(biv_tables[i], fix->old[i]), free_slk_rows(fix->rows[i]);
}

static void biv_run(uint32_t frames) {
    FOR_LOOP(i, frames) level.time += FRAMETIME, level.framenum++, G_RunEntities();
}

TEST(wc3_burrow_invisible, fiend_turns_invisible_when_the_burrow_ends_and_visible_when_it_rises) {
    bivFix_t fix;
    edict_t *fiend = biv_begin(&fix, MAKEFOURCC('u','c','r','y'));

    T_ASSERT(!S_UnitIsInvisibleToPlayer(fiend, BIV_ENEMY));
    T_ASSERT(unit_issueimmediateorder(fiend, "burrow"));
    biv_run(14);
    T_EQ(fiend->class_id, MAKEFOURCC('u','c','r','y'));
    T_ASSERT(!S_UnitIsInvisibleToPlayer(fiend, BIV_ENEMY)); /* not while it digs */
    biv_run(1);
    T_EQ(fiend->class_id, MAKEFOURCC('u','c','r','m'));
    T_ASSERT(S_UnitIsInvisibleToPlayer(fiend, BIV_ENEMY));
    T_ASSERT(!S_UnitIsInvisibleToPlayer(fiend, 0)); /* its owner sees it */
    biv_run(BIV_FRAMES);
    T_ASSERT(S_UnitIsInvisibleToPlayer(fiend, BIV_ENEMY));
    T_ASSERT(unit_issueimmediateorder(fiend, "unburrow"));
    /* Both enemy queries change on the order, before the unit changes form (#1820). */
    T_ASSERT(!S_UnitIsInvisibleToPlayer(fiend, BIV_ENEMY));
    biv_run(14);
    T_EQ(fiend->class_id, MAKEFOURCC('u','c','r','m'));
    T_ASSERT(!S_UnitIsInvisibleToPlayer(fiend, BIV_ENEMY));
    biv_run(1);
    T_EQ(fiend->class_id, MAKEFOURCC('u','c','r','y'));
    T_ASSERT(!S_UnitIsInvisibleToPlayer(fiend, BIV_ENEMY));
    biv_end(&fix);
}

TEST(wc3_burrow_invisible, fiend_placed_burrowed_is_invisible) {
    bivFix_t fix;
    edict_t *fiend = biv_begin(&fix, MAKEFOURCC('u','c','r','m'));
    T_ASSERT(S_UnitIsInvisibleToPlayer(fiend, BIV_ENEMY));
    biv_end(&fix);
}

/* Its owner sees a burrowed Fiend whole, in its type's own colour; every other invisibility is half (tint-morph.j,
 * #2989). A script that colours it there gives the RGB alone, and that stays as the Fiend rises. */
TEST(wc3_burrow_invisible, its_owner_sees_a_burrowed_fiend_whole) {
    bivFix_t fix;
    edict_t *fiend = biv_begin(&fix, MAKEFOURCC('u','c','r','y')), *view = &g_edicts[0];
    color32_t color;
    view->client = &game.clients[0];
    fiend->vertex_color = MAKE(color32_t, 200, 100, 50, 64);
    G_SetUnitFlag(fiend, UNIT_FLAG_VERTEX_COLOR_SET | UNIT_FLAG_VERTEX_COLOR_OVERRIDE_SET, true);
    T_ASSERT(unit_issueimmediateorder(fiend, "burrow"));
    biv_run(BIV_FRAMES);
    T_EQ(fiend->class_id, MAKEFOURCC('u','c','r','m'));
    T_ASSERT(!G_UnitHasFlag(fiend, UNIT_FLAG_VERTEX_COLOR_OVERRIDE_SET));
    T_ASSERT(!G_UnitTint(view, fiend, &color) || color.a == 255);
    fiend->vertex_color = MAKE(color32_t, 200, 100, 50, 64);
    G_SetUnitFlag(fiend, UNIT_FLAG_VERTEX_COLOR_SET | UNIT_FLAG_VERTEX_COLOR_OVERRIDE_SET, true);
    T_ASSERT(G_UnitTint(view, fiend, &color));
    T_EQ(color.r, 200); T_EQ(color.g, 100); T_EQ(color.b, 50); T_EQ(color.a, 255);
    T_ASSERT(unit_issueimmediateorder(fiend, "unburrow"));
    biv_run(BIV_FRAMES);
    T_EQ(fiend->class_id, MAKEFOURCC('u','c','r','y'));
    T_ASSERT(G_UnitTint(view, fiend, &color));
    T_EQ(color.r, 200); T_EQ(color.g, 100); T_EQ(color.b, 50); T_EQ(color.a, 255);
    biv_end(&fix);
}

#endif
