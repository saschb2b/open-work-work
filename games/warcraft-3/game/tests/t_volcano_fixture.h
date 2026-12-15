#pragma once
#ifdef BZ_TESTS
#include "t_utils.h"
#include "../g_local.h"
#include "../game/skills/s_skills.h"

#define VR_LIFE 500.0f // hit points; every unit's life, well above the rocks' damage
#define VR_FULL 40.0f // damage; fixture DataE, not stock 100
#define VR_HALF 10.0f // damage; DataE x fixture DataF 0.25, not stock 0.5
#define VR_BUILDING 3.0f // factor; fixture DataD, not stock 2
#define VR_INTERVAL 4000u // milliseconds; fixture DataC, not stock 5
#define VR_WAVES 2u // waves; fixture DataB, not stock 8
#define VR_COLLISION 31.0f // map units; a Footman's collision, the measured reach adds it
#define VR_LAUNCH_FIRST 900u // milliseconds; a wave's first rock leaves this long after the wave starts
#define VR_LAUNCH_LAST 2650u // milliseconds; and its last by this long (0.93..2.67 s measured)
#define VR_START 1000u // milliseconds; level.time when the test casts

static char const vr_format[] =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\nC;Y1;X4;K\"targs1\"\nC;Y1;X5;K\"Cost1\"\n"
    "C;Y1;X6;K\"Rng1\"\nC;Y1;X7;K\"Dur1\"\nC;Y1;X8;K\"HeroDur1\"\nC;Y1;X9;K\"Area1\"\nC;Y1;X10;K\"DataA1\"\n"
    "C;Y1;X11;K\"DataB1\"\nC;Y1;X12;K\"DataC1\"\nC;Y1;X13;K\"DataD1\"\nC;Y1;X14;K\"DataE1\"\nC;Y1;X15;K\"DataF1\"\n"
    "C;Y1;X16;K\"BuffID1\"\n"
    "C;Y2;X1;K\"ANvc\"\nC;Y2;X2;K\"ANvc\"\nC;Y2;X3;K1\nC;Y2;X4;K\"ground,structure,notself\"\nC;Y2;X5;K0\n"
    "C;Y2;X6;K800\nC;Y2;X7;K1\nC;Y2;X8;K1\nC;Y2;X9;K500\nC;Y2;X10;K%u\nC;Y2;X11;K2\nC;Y2;X12;K4\nC;Y2;X13;K3\n"
    "C;Y2;X14;K40\nC;Y2;X15;K0.25\nC;Y2;X16;K\"BNvc,BNva\"\nE\n";
static UnitBalance_t const vr_unit = { .maxHealth = 500, .healthRegenType = "none" };
static UnitBalance_t const vr_hero = { .maxHealth = 500, .strength = 20, .healthRegenType = "none" };

typedef struct {
    slkTestData_t *rows, *old;
    edict_t *caster;
} vrFix_t;

static edict_t *vr_spawn(uint32_t class_id, uint32_t player, float x, float y, UnitBalance_t const *bal) {
    edict_t *ent = alloc_test_unit(class_id, x, y);
    ent->svflags |= SVF_MONSTER; ent->s.player = player;
    ent->targtype = bal->isBuilding ? TARG_STRUCTURE : TARG_GROUND;
    ent->health.value = ent->health.max_value = VR_LIFE;
    ent->collision = VR_COLLISION;
    ent->data.UnitBalance = (UnitBalance_t *)bal;
    return ent;
}

/* Installs Volcano with `rings` as DataA and a Firelord stand-in for player 0 at (0, -700). */
static void vr_setup(vrFix_t *fix, uint32_t rings) {
    char slk[sizeof(vr_format) + 16];
    snprintf(slk, sizeof(slk), vr_format, rings);
    fix->rows = parse_slk_string(slk), fix->old = G_SetSLKRows("AbilityData", fix->rows);
    reset_entities(); setup_test_world(); level.time = VR_START; memset(level.alliances, 0, sizeof(level.alliances));
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman; /* players 0 and 1 are enemies */
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    fix->caster = vr_spawn(MAKEFOURCC('H','p','a','l'), 0, 0, -700, &vr_hero);
    fix->caster->unit_state->ranks[0] = MAKE(heroability_t, .code = MAKEFOURCC('A','N','v','c'), .level = 1);
}

static void vr_done(vrFix_t *fix) {
    reset_entities();
    G_SetSLKRows("AbilityData", fix->old); free_slk_rows(fix->rows);
}

static uint32_t vr_rocks(edict_t **out, uint32_t max) {
    uint32_t n = 0;
    FILTER_EDICTS(ent, ent->think == volcano_rock_launch) { if (n < max) out[n] = ent; n++; }
    return n;
}

static inline void vr_frame(void) { level.time += FRAMETIME, level.framenum++, G_RunEntities(); }
#endif
