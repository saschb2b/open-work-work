#ifndef T_SWARM_CONTACT_H
#define T_SWARM_CONTACT_H
#ifdef BZ_TESTS
#include "t_utils.h"

#define SWARM_CODE MAKEFOURCC('A', 'U', 'c', 's')
#define SWARM_BUFF MAKEFOURCC('B', 'U', 'c', 's')

static char const swarm_contact_slk[] =
    "ID;PWXL;N;EBB;Y2;X13\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"targs\"\n"
    "C;Y1;X4;K\"Area1\"\nC;Y1;X5;K\"Rng1\"\nC;Y1;X6;K\"Cost1\"\nC;Y1;X7;K\"Cool1\"\n"
    "C;Y1;X8;K\"DataA1\"\nC;Y1;X9;K\"DataB1\"\nC;Y1;X10;K\"DataC1\"\nC;Y1;X11;K\"DataD1\"\n"
    "C;Y1;X12;K\"BuffID1\"\nC;Y1;X13;K\"levels\"\n"
    "C;Y2;X1;K\"AUcs\"\nC;Y2;X2;K\"AUcs\"\nC;Y2;X3;K\"ground,air\"\n"
    "C;Y2;X4;K100\nC;Y2;X5;K700\nC;Y2;X6;K0\nC;Y2;X7;K0\n"
    "C;Y2;X8;K75\nC;Y2;X9;K400\nC;Y2;X10;K800\nC;Y2;X11;K300\n"
    "C;Y2;X12;K\"BUcs\"\nC;Y2;X13;K1\nE\n";

static edict_t *swarm_contact_target(uint32_t type, float x, float y, float collision, uint32_t target_type) {
    static UnitBalance_t const no_regen = { .healthRegenType = "none" };
    edict_t *target = alloc_test_unit(type, x, y);
    target->s.player = 1;
    target->svflags |= SVF_MONSTER;
    target->targtype = target_type;
    target->data.UnitBalance = &no_regen;
    target->health.value = target->health.max_value = 2000.0f;
    target->collision = collision;
    return target;
}

#endif
#endif
