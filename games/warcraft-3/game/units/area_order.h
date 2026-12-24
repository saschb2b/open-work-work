#ifndef UNITS_AREA_ORDER_H
#define UNITS_AREA_ORDER_H

#include "../g_local.h"

/* The order in which 1.29.2 meets the units of an area (#2035, docs/games/warcraft-3/group-member-order.md): it goes
 * through the map's 256-unit cells, the bottom row first and each row from the left (0x8092A0); a unit counts in the
 * first one its collision box touches. Within a cell it starts with the last unit to come in, which is the newest here:
 * a unit that walked in from another cell keeps its age. Used by GroupEnumUnits* and by spells that take units one
 * after another. */

#define AREA_CELL 256.0f // world units; the side of the cells 1.29.2 keeps units in, measured with group-cells.j

typedef struct {
    edict_t *unit;
    uint32_t serial;
    int32_t row, column; /* the cell the unit is met in; 0 leaves the age alone to decide, newest first */
} areaVisit_t;

/* `corner`: the lower left one of the area's box. */
static inline areaVisit_t G_AreaVisit(edict_t *unit, vec2_t corner) {
    corner.x = MAX(corner.x, unit->s.origin2.x - unit->collision);
    corner.y = MAX(corner.y, unit->s.origin2.y - unit->collision);
    return (areaVisit_t){
        .unit = unit, .serial = unit->serial,
        .row = (int32_t)floorf(corner.y / AREA_CELL), .column = (int32_t)floorf(corner.x / AREA_CELL),
    };
}

/* For qsort. */
static inline int G_AreaVisitOrder(void const *a, void const *b) {
    areaVisit_t const *left = a, *right = b;
    if (left->row != right->row) return left->row < right->row ? -1 : 1;
    if (left->column != right->column) return left->column < right->column ? -1 : 1;
    return (left->serial < right->serial) - (left->serial > right->serial);
}

#endif
