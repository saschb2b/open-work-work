/* units/ghost_draw.h - which units 1.29.2 draws as light added onto the scene; core/g_main.c marks their snapshots. */
#ifndef UNITS_GHOST_DRAW_H
#define UNITS_GHOST_DRAW_H

#include "g_local.h"

/* True while a Hero plays its Dissipate after its death time (m_unit.c owns the move). */
bool G_UnitIsDissipating(edict_t const *ent);

/* A dissipating Hero and an ethereal unit (Banish, the ethereal Spirit Walker) draw additively: EF_ADDITIVE
 * (docs/games/warcraft-3/ghost-draw.md). Their tint's alpha, from G_ClientVertexColor, weighs the added light. */
bool G_UnitDrawsAdditive(edict_t const *ent);

#endif
