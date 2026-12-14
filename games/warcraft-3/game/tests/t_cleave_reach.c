#ifdef BZ_TESTS
/* Cleaving Attack's area is a circle of Area centred Area ahead of the attacker, toward its target, and it reaches a
 * unit whose collision circle touches it (#1729). 1.29.2 (tools/parity/probes/cleave-shape.j, cleave-offset.j and
 * cleave-creep.j): Footmen on grids round the targets of Pit Lords 120 and 80 away (Area 200) and of an Overlord
 * (ACce, Area 150) were cleaved exactly when this held, 229 of 229. Ours took units within Area of the target's
 * centre: it missed a Footman 290 beyond the target and cleaved ones beside the attacker. */
#include "test.h"
#include "t_utils.h"
#include "../skills/s_skills.h"

#define CLV_HIT 40.0f    // damage; the hit S_ResolveAttackHit lands on the target, armor 0, so also the pre-armor one
#define CLV_SHARE 0.5f   // the fixture's ANca DataA1, not a stock share, so a hardcoded fraction cannot pass
#define CLV_LIFE 500.0f  // hit points; every unit's
#define CLV_X 448.0f     // world x of the target; the attacker stands CLV_GAP north of it
#define CLV_Y 400.0f     // world y of the target
#define CLV_GAP 120.0f   // distance from the attacker to the target, as the Pit Lord in cleave-shape.j

/* A certain Cleave: DataA1 is the share, Area1 the area. */
static char const clv_slk[] =
    "ID;PWXL;N;EBB;Y2;X4\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"DataA1\"\nC;Y1;X4;K\"Area1\"\n"
    "C;Y2;X1;K\"ANca\"\nC;Y2;X2;K\"ANca\"\nC;Y2;X3;K\"0.5\"\nC;Y2;X4;K\"200\"\nE\n";

/* A paused-like enemy of player 1 at (dx, dy) from the target, with collision coll. */
static edict_t *clv_unit(float dx, float dy, float coll) {
    edict_t *u = alloc_test_unit(MAKEFOURCC('h','f','o','o'), CLV_X + dx, CLV_Y + dy);
    u->s.player = 1, u->svflags |= SVF_MONSTER, u->targtype = TARG_GROUND, u->collision = coll;
    u->health.value = u->health.max_value = CLV_LIFE;
    u->unit_state->armor_value = 0.0f;
    return u;
}

TEST(wc3_cleave_reach, the_area_is_centred_area_ahead_of_the_attacker) {
    slkTestData_t *rows, *old;
    edict_t *atk, *t, *far, *beside, *near, *wide, *big;
    reset_entities(); setup_test_world();
    memset(level.alliances, 0, sizeof(level.alliances));
    FOR_LOOP(i, 2) ((mapInfo_t *)level.mapinfo)->players[i].playerType = kPlayerTypeHuman;
    rows = parse_slk_string(clv_slk), old = G_SetSLKRows("AbilityData", rows);
    atk = alloc_test_unit(MAKEFOURCC('N','p','l','h'), CLV_X, CLV_Y + CLV_GAP);
    atk->s.player = 0, atk->svflags |= SVF_MONSTER, atk->targtype = TARG_GROUND;
    atk->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = WPN_NORMAL, .range = 100.0f,
                                    .targetsAllowed = G_TargetFlagForType(TARG_GROUND));
    atk->unit_state->attack2 = MAKE(unitAttack_t, .type = ATK_NONE);
    atk->unit_state->ranks[0] = MAKE(heroability_t, .code = MAKEFOURCC('A','N','c','a'), .level = 1);
    t = clv_unit(0.0f, 0.0f, 16.0f);
    /* The centre is 80 beyond the target (200 ahead of the attacker); a unit is cleaved within 200 plus its collision. */
    far = clv_unit(0.0f, -290.0f, 16.0f);     /* 210 from the centre: cleaved; 290 from the target */
    beside = clv_unit(-160.0f, 110.0f, 16.0f); /* 248 from the centre: not cleaved; 194 from the target */
    near = clv_unit(150.0f, 0.0f, 16.0f);     /* 170 from the centre: cleaved */
    wide = clv_unit(110.0f, -290.0f, 16.0f);  /* 237 from the centre, 221 past its edge: not cleaved */
    big = clv_unit(0.0f, -310.0f, 40.0f);     /* 230 from the centre, 190 past its edge: cleaved */
    S_ResolveAttackHit(atk, t, CLV_HIT);
    T_FEQ(CLV_LIFE - t->health.value, CLV_HIT, 0.001f);
    T_FEQ(CLV_LIFE - far->health.value, CLV_HIT * CLV_SHARE, 0.001f);
    T_FEQ(CLV_LIFE - beside->health.value, 0.0f, 0.001f);
    T_FEQ(CLV_LIFE - near->health.value, CLV_HIT * CLV_SHARE, 0.001f);
    T_FEQ(CLV_LIFE - wide->health.value, 0.0f, 0.001f);
    T_FEQ(CLV_LIFE - big->health.value, CLV_HIT * CLV_SHARE, 0.001f);
    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
}
#endif
