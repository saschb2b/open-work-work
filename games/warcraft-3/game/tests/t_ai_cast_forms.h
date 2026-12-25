#ifndef T_AI_CAST_FORMS_H
#define T_AI_CAST_FORMS_H
#ifdef BZ_TESTS

/* #581. Run the normal idle and fighting turns. A stationary, unarmed enemy lets us hold life exactly
 * one hit point either side of the measured thresholds. */
#include "test.h"
#include "../skills/s_skills.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

#define ACF_CREEP PLAYER_NEUTRAL_AGGRESSIVE
#define ACF_STONE MAKEFOURCC('u','g','r','m')
#define ACF_BEAR MAKEFOURCC('e','d','c','m')
#define ACF_TECH MAKEFOURCC('R','o','w','t')

static char const acf_data[] =
    "ID;PWXL;N;E\nB;X12;Y9;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"Cost1\"\nC;X5;K\"Cool1\"\n"
    "C;X6;K\"Rng1\"\nC;X7;K\"DataA1\"\nC;X8;K\"DataB1\"\nC;X9;K\"UnitID1\"\nC;X10;K\"Dur1\"\n"
    "C;X11;K\"Area1\"\nC;X12;K\"BuffID1\"\n"
    "C;X1;Y2;K\"Astn\"\nC;X2;K\"Astn\"\nC;X3;K\"_\"\nC;X5;K30\nC;X7;K\"ugar\"\nC;X9;K\"ugrm\"\n"
    "C;X1;Y3;K\"Abrf\"\nC;X2;K\"Abrf\"\nC;X3;K\"_\"\nC;X4;K25\nC;X7;K\"edoc\"\nC;X9;K\"edcm\"\nC;X10;K1.45\n"
    "C;X1;Y4;K\"AEme\"\nC;X2;K\"AEme\"\nC;X3;K\"_\"\nC;X4;K150\nC;X7;K\"Edem\"\nC;X9;K\"Edmm\"\nC;X10;K60\n"
    "C;X1;Y5;K\"Aast\"\nC;X2;K\"Aast\"\nC;X3;K\"ground,player,dead\"\nC;X4;K250\nC;X5;K30\n"
    "C;X6;K350\nC;X7;K0.6\nC;X8;K0.25\n"
    "C;X1;Y6;K\"AEim\"\nC;X2;K\"AEim\"\nC;X4;K25\nC;X7;K10\nC;X8;K7\nC;X11;K160\n"
    "C;X1;Y7;K\"ANms\"\nC;X2;K\"ANms\"\nC;X7;K1\nC;X8;K1\nC;X12;K\"BNms\"\n"
    "C;X1;Y8;K\"Acan\"\nC;X2;K\"Acan\"\nC;X3;K\"ground,dead,organic\"\nC;X7;K10\nC;X8;K800\nC;X10;K33\n"
    "C;X1;Y9;K\"Acn2\"\nC;X2;K\"Acn2\"\nC;X3;K\"ground,dead,organic\"\nC;X7;K15\nC;X8;K800\nC;X10;K33\nE\n";
static char const acf_ui[] =
    "ID;PWXL;N;E\nB;X2;Y4;D0\nC;X1;Y1;K\"unitUIID\"\nC;X2;K\"file\"\n"
    "C;X1;Y2;K\"ugrm\"\nC;X2;K\"TestUI\\Models\\anim_projectile.mdx\"\n"
    "C;X1;Y3;K\"edcm\"\nC;X2;K\"TestUI\\Models\\anim_projectile.mdx\"\n"
    "C;X1;Y4;K\"ugar\"\nC;X2;K\"TestUI\\Models\\anim_projectile.mdx\"\nE\n";
static UnitAbilities_t const acf_gargoyle = { .abilList = "Astn" }, acf_druid = { .abilList = "Abrf" };
static UnitAbilities_t const acf_walker = { .abilList = "Aast" }, acf_demon = { .abilList = "AEme" };
static UnitWeapons_t const acf_weapons = { .attacksEnabled = 1 };

/* Tables owned by one test. */
typedef struct { slkTestData_t *data, *ui, *old, *old_ui; } acfWorld_t;

/* static inline: a file that includes this header for acf_actor alone (t_ai_cast_pair.c) leaves the rest unused. */
static inline acfWorld_t acf_begin(void) {
    acfWorld_t w = { .data = parse_slk_string(acf_data), .ui = parse_slk_string(acf_ui) };
    reset_entities();
    setup_test_world();
    level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    w.old = G_SetSLKRows("AbilityData", w.data);
    w.old_ui = G_SetSLKRows("UnitUI", w.ui);
    T_ASSERT(G_TestPushAbilityConfig("[Astn]\nOrder=stoneform\n[Abrf]\nOrder=bearform\n[Aast]\nOrder=ancestralspirit\n"
                                    "[AEim]\nOrder=immolation\nUnorder=unimmolation\n"
                                    "[ANms]\nOrderon=manashieldon\nOrderoff=manashieldoff\n"
                                    "[Acan]\nOrder=cannibalize\n[Acn2]\nOrder=cannibalize\n"));
    return w;
}

static inline void acf_end(acfWorld_t w) {
    reset_entities();
    G_TestPopAbilityConfig();
    G_SetSLKRows("UnitUI", w.old_ui);
    G_SetSLKRows("AbilityData", w.old);
    free_slk_rows(w.ui);
    free_slk_rows(w.data);
}

/* Gives `u` a weapon. Without one it is an enemy but no fighter, which Sleep counts. */
static inline edict_t *acf_armed(edict_t *u) {
    u->data.UnitWeapons = &acf_weapons;
    u->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = WPN_NORMAL, .damageBase = 1,
        .cooldown = 1.5f, .damagePoint = 0.3f, .range = 500, .targetsAllowed = WC3_TARGET_FLAG_GROUND);
    return u;
}

/* Casters acquire the inert enemy on their own. */
static inline edict_t *acf_actor(cstring_t type, UnitAbilities_t const *skills, float x) {
    edict_t *u = alloc_test_unit(FS_SLKKey(type), x, 0);
    u->s.player = skills ? ACF_CREEP : 1;
    u->spawn_time = level.time;
    u->svflags |= SVF_MONSTER;
    u->stand = unit_stand;
    u->die = unit_die;
    u->think = monster_think;
    u->movetype = MOVETYPE_STEP;
    u->targtype = TARG_GROUND;
    u->collision = 32;
    u->health.value = u->health.max_value = 1000;
    u->mana.value = u->mana.max_value = 600;
    u->data.UnitAbilities = skills;
    u->runtime.acquisition_range = 600;
    if (skills) acf_armed(u);
    gi.LinkEntity(u);
    u->stand(u);
    return u;
}

static inline void acf_run(uint32_t frames) {
    FOR_LOOP(i, frames) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
    }
}

#endif /* BZ_TESTS */
#endif
