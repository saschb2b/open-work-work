#ifndef T_AI_CAST_BOULDER_H
#define T_AI_CAST_BOULDER_H
#ifdef BZ_TESTS

/* #1125. Check the Rock Golem's first cast turn as an enemy passes, attacks or holds position. */
#include "test.h"
#include "../skills/s_skills.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void G_RunEntities(void);
void CM_ProcessPathJobs(uint32_t work_budget);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

static char const boulder_data[] =
    "ID;PWXL;N;E\nB;X10;Y2;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"Cost1\"\nC;X5;K\"Cool1\"\nC;X6;K\"Rng1\"\n"
    "C;X7;K\"DataA1\"\nC;X8;K\"Dur1\"\nC;X9;K\"HeroDur1\"\nC;X10;K\"BuffID1\"\n"
    "C;X1;Y2;K\"ACtb\"\nC;X2;K\"ACtb\"\nC;X3;K\"air,ground,organic,enemy,neutral\"\n"
    "C;X4;K75\nC;X5;K8\nC;X6;K800\nC;X7;K100\nC;X8;K2\nC;X9;K2\nC;X10;K\"BPSE\"\nE\n";

static edict_t *boulder_unit(cstring_t type, uint32_t owner, float x) {
    static UnitWeapons_t const weapons = { .attacksEnabled = 1 };
    edict_t *u = alloc_test_unit(FS_SLKKey(type), x, 0);
    u->s.player = owner;
    u->svflags |= SVF_MONSTER;
    u->movetype = MOVETYPE_STEP;
    u->stand = unit_stand;
    u->die = unit_die;
    u->think = monster_think;
    u->collision = 24;
    u->targtype = TARG_GROUND;
    u->health.value = u->health.max_value = 420;
    u->unitinfo.MoveSpeed = 270;
    u->runtime.acquisition_range = 500;
    u->data.UnitWeapons = &weapons;
    u->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = WPN_NORMAL, .damageBase = 10,
        .cooldown = 1.5f, .damagePoint = 0.3f, .range = 90, .targetsAllowed = WC3_TARGET_FLAG_GROUND);
    unit_stand(u);
    gi.LinkEntity(u);
    if (owner == PLAYER_NEUTRAL_AGGRESSIVE) G_CreepGuardInit(u);
    return u;
}

#endif
#endif
