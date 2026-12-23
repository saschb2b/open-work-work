#pragma once
#ifdef BZ_TESTS
#include "../g_local.h"
#include "t_utils.h"

/* Fixture ability rows and actors shared by the Load order and take-off tests. */
static char const zlo_ability_slk[] =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"targs1\"\nC;Y1;X4;K\"Rng1\"\nC;Y1;X5;K\"DataA1\"\n"
    "C;Y2;X1;K\"Sch3\"\nC;Y2;X2;K\"Acar\"\nC;Y2;X3;K\"ground,friend,vuln,invu\"\nC;Y2;X4;K160\nC;Y2;X5;K8\n"
    "C;Y3;X1;K\"Aloa\"\nC;Y3;X2;K\"Aloa\"\nC;Y3;X3;K\"ground,friend,invu,vuln\"\nC;Y3;X4;K80\nC;Y3;X5;K0\n"
    "C;Y4;X1;K\"Adro\"\nC;Y4;X2;K\"Adro\"\nC;Y4;X3;K\"\"\nC;Y4;X4;K80\nC;Y4;X5;K0\n"
    "C;Y5;X1;K\"Adef\"\nC;Y5;X2;K\"Adef\"\nC;Y5;X3;K\"\"\nC;Y5;X4;K0\nC;Y5;X5;K0\nE\n";

typedef struct { slkTestData_t *rows, *old; } zloFix_t;

static void zlo_setup(zloFix_t *fix) {
    setup_test_world();
    fix->rows = parse_slk_string(zlo_ability_slk), fix->old = G_SetSLKRows("AbilityData", fix->rows);
    level.events.read = level.events.write;
}

static void zlo_done(zloFix_t *fix) { G_SetSLKRows("AbilityData", fix->old), free_slk_rows(fix->rows); }

static edict_t *zlo_unit(uint32_t class_id, float x, uint32_t player, UnitAbilities_t const *abilities, float coll) {
    edict_t *unit = alloc_test_unit(class_id, x, 0);
    unit->data.UnitAbilities = (UnitAbilities_t *)abilities;
    unit->s.player = player, unit->targtype = TARG_GROUND;
    unit->svflags |= SVF_MONSTER;
    unit->movetype = MOVETYPE_STEP;
    unit->stand = unit_stand;
    unit->think = monster_think;
    unit->unitinfo.MoveSpeed = 270;
    unit->collision = coll;
    gi.LinkEntity(unit);
    unit_stand(unit);
    return unit;
}

static edict_t *zlo_zeppelin(void) {
    static UnitAbilities_t const hold = { .abilList = "Sch3,Aloa,Adro" };
    edict_t *zep = zlo_unit(MAKEFOURCC('n','z','e','p'), 0.0f, 0, &hold, 48.0f);
    zep->aiflags |= AI_FLYING;
    return zep;
}

/* The order events of `unit` queued since the last call, as "name name ..." in out; empties the queue. */
static inline void zlo_events(edict_t *unit, char *out, size_t size) {
    out[0] = 0;
    for (uint32_t i = level.events.read; i < level.events.write; i++) {
        gameEvent_t const *evt = G_QueuedEvent(i);
        if (evt->edict != unit || (evt->type != EVENT_PLAYER_UNIT_ISSUED_ORDER &&
            evt->type != EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER && evt->type != EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER))
            continue;
        strlcat(out, G_OrderId2String((uint32_t)evt->value), size);
        strlcat(out, " ", size);
    }
}

static inline void zlo_flush(void) { level.events.read = level.events.write; }
#endif
