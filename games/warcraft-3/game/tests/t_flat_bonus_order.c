#ifdef BZ_TESTS
/* A weapon hit is built from the raw roll: the flat bonuses added, then Hardened Skin, critical strike, and last the
 * attack type and armor (#2217). 1.29.2 (tools/parity/probes/flat-bonus-armor.j, armor 10 = x0.625): Black Arrow 3
 * dealt 0.625 x (roll + 20) and Searing Arrows 3 0.625 x (roll + 30); a Blademaster's Critical Strike x4 dealt at most
 * 152 = 4 x (50 - 12) to a Hardened Skin Mountain Giant (Assk: 12 off). Ours mitigated the roll first and added the
 * bonuses after armor (20 x 0.625 + 9 = 21.5 below), and crit before Hardened Skin (4 x 50 - 12 = 188). */
#include "test.h"
#include "t_utils.h"
#include "../skills/s_skills.h"

#define FBO_LIFE 1000.0f   // hit points; every target's, far above one hit
#define FBO_ARMOR10 0.625f // damage factor of armor 10 with constants unloaded, 1 / (1 + 0.06 x 10)
#define FBO_LARGE 2u       // WC3 defType index for Large; Normal deals 1.0 to it

/* Non-stock rows: Black Arrow +9 (DataA), a certain Critical Strike x3 (DataA chance, DataB factor), Hardened Skin
 * 7 off and at least 3 (DataC, DataB) on the creep alias Ansk; and the stock ones, Critical Strike 3 x4 at 100 %
 * (retail's 15 % made certain) and Hardened Skin 12 / 3. */
static char const fbo_slk[] =
    "ID;PWXL;N;EBB;Y6;X6\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\nC;Y1;X4;K\"DataA1\"\nC;Y1;X5;K\"DataB1\"\n"
    "C;Y1;X6;K\"DataC1\"\n"
    "C;Y2;X1;K\"ANba\"\nC;Y2;X2;K\"ANba\"\nC;Y2;X3;K1\nC;Y2;X4;K9\nC;Y2;X5;K1\nC;Y2;X6;K80\n"
    "C;Y3;X1;K\"AOcr\"\nC;Y3;X2;K\"AOcr\"\nC;Y3;X3;K1\nC;Y3;X4;K100\nC;Y3;X5;K3\n"
    "C;Y4;X1;K\"Ansk\"\nC;Y4;X2;K\"Assk\"\nC;Y4;X3;K1\nC;Y4;X4;K100\nC;Y4;X5;K3\nC;Y4;X6;K7\n"
    "C;Y5;X1;K\"ACct\"\nC;Y5;X2;K\"AOcr\"\nC;Y5;X3;K1\nC;Y5;X4;K100\nC;Y5;X5;K4\n"
    "C;Y6;X1;K\"Assk\"\nC;Y6;X2;K\"Assk\"\nC;Y6;X3;K1\nC;Y6;X4;K100\nC;Y6;X5;K3\nC;Y6;X6;K12\nE\n";

static slkTestData_t *fbo_rows, *fbo_old;

/* A Normal melee attacker of player 0 and a Large target of player 1 at `armor`, enemies. */
static edict_t *fbo_setup(edict_t **target, float armor) {
    edict_t *atk;
    reset_entities(); setup_test_world();
    fbo_rows = parse_slk_string(fbo_slk), fbo_old = G_SetSLKRows("AbilityData", fbo_rows);
    FOR_LOOP(i, 2) ((mapInfo_t *)level.mapinfo)->players[i].playerType = kPlayerTypeHuman;
    memset(level.alliances, 0, sizeof(level.alliances));
    atk = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 0, 0);
    *target = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 64, 0);
    atk->s.player = 0, (*target)->s.player = 1;
    (*target)->targtype = TARG_GROUND;
    atk->unit_state->attack1.type = ATK_NORMAL, atk->unit_state->attack1.weapon = WPN_NORMAL;
    (*target)->unit_state->defense_type = FBO_LARGE, (*target)->unit_state->armor_value = armor;
    (*target)->health.value = (*target)->health.max_value = FBO_LIFE;
    return atk;
}

static void fbo_teardown(void) { G_SetSLKRows("AbilityData", fbo_old); free_slk_rows(fbo_rows); }

/* The life one hit of roll `roll` takes, with the arrow `arrow` on it (0 none). */
static float fbo_hit(edict_t *atk, edict_t *target, float roll, uint32_t arrow) {
    target->health.value = FBO_LIFE;
    S_ResolveAttackHitWithArrow(atk, target, roll, arrow, arrow ? 1 : 0);
    return FBO_LIFE - target->health.value;
}

TEST(wc3_flat_bonus_order, an_arrow_bonus_takes_armor_with_the_roll) {
    bool const loaded = game.constants.combatConstantsLoaded;
    edict_t *target, *atk;
    game.constants.combatConstantsLoaded = false;
    atk = fbo_setup(&target, 10.0f);
    T_FEQ(fbo_hit(atk, target, 20.0f, 0), 20.0f * FBO_ARMOR10, 0.001f);
    T_FEQ(fbo_hit(atk, target, 20.0f, MAKEFOURCC('A','N','b','a')), (20.0f + 9.0f) * FBO_ARMOR10, 0.001f);
    game.constants.combatConstantsLoaded = loaded;
    fbo_teardown();
}

TEST(wc3_flat_bonus_order, hardened_skin_comes_before_critical_strike) {
    static UnitAbilities_t const skin = { .abilList = "Ansk" }, stock_skin = { .abilList = "Assk" };
    edict_t *target, *atk = fbo_setup(&target, 0.0f);
    target->data.UnitAbilities = (UnitAbilities_t *)&skin;
    atk->unit_state->ranks[0] = MAKE(heroability_t, .code = MAKEFOURCC('A','O','c','r'), .level = 1);
    T_FEQ(fbo_hit(atk, target, 20.0f, 0), 3.0f * (20.0f - 7.0f), 0.001f);
    /* Stock-shaped: x4 and 12 off, the probe's largest critical hit from a roll of 50. */
    target->data.UnitAbilities = (UnitAbilities_t *)&stock_skin;
    atk->unit_state->ranks[0] = MAKE(heroability_t, .code = MAKEFOURCC('A','C','c','t'), .level = 1);
    T_FEQ(fbo_hit(atk, target, 50.0f, 0), 152.0f, 0.001f);
    fbo_teardown();
}
#endif
