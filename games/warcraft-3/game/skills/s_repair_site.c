/*
 * s_repair_site.c - who raises a Human building site and how fast it goes up (#3355).
 *
 * Measured in 1.29.2 (tools/parity/probes/repair-leader.j, repair-takeover.j, repair-takeover-more.j):
 * - Whoever begins at a site that has no first builder at work is that one. He raises it for nothing. The others help.
 * - A stop, a move, a pause, a stun or his death takes him off it. Then the building stands still, and nobody pays.
 * - Each helper looks once a full second of his own work whether there is a first builder. The first to find none ends
 *   his work, gives himself the order again and begins anew in his place. Two who look in the same moment both do.
 * - The speed is 1.0 when a first builder begins, whoever helps. It is counted anew when a helper comes or leaves: DataD
 *   (0.6) more for each one at work.
 * Ours made the next helper the first builder at once and let every worker add his own share, so the site went on at 1.6
 * with one helper left where 1.29.2's stood still for up to a second and went on at 1.0.
 * See docs/games/warcraft-3/building-construction/human-power-building.md.
 */
#include "s_repair_site.h"
#include "s_repair_cost.h"

#define SITE_LOOK 1000 // ms; from one look of a helper for the first builder to the next (repair-takeover.j)
#define SITE_START_LIFE 0.10f // fraction of the full life a site begins with, as WC3_BUILD_START_LIFE (g_building.c)

edict_t *S_SiteBuilder(edict_t const *building) {
    construction_t const *site = G_GetConstruction(building);
    edict_t *builder = site ? site->primary_builder : NULL;
    return builder && S_RepairWorkerAdvancingHumanConstruction(builder, building) ? builder : NULL;
}

/* The client runs the bar in the info panel at the speed it was last sent (G_GetBuildQueue). */
static void site_speed(edict_t *building, float speed) {
    construction_t *site = G_GetConstruction(building);
    if (site->speed != speed) G_InvalidateUnitInfoPanel(building);
    site->speed = speed;
}

static void site_count(edict_t *building) {
    float speed = 1.0f;
    FILTER_EDICTS(ent, S_RepairHelps(ent, building))
        speed += G_AbilityData(G_GetBuildwork(ent)->ability)->level[0].data[3].number;
    site_speed(building, speed);
}

void S_SiteJoin(edict_t *ent, edict_t *building) {
    construction_t *site = G_GetConstruction(building);
    buildwork_t *work = G_GetBuildwork(ent);
    edict_t const *builder = S_SiteBuilder(building); /* `ent` himself at the site he placed (G_StartHumanConstruction) */
    work->look = level.time + SITE_LOOK;
    work->primary = site && (!builder || builder == ent);
    if (work->primary) {
        site->primary_builder = ent, site_speed(building, 1.0f);
        S_RepairBuilderChanged(building);
    } else if (site) site_count(building);
}

void S_SiteLeave(edict_t *ent, edict_t *building) {
    construction_t *site = G_GetConstruction(building);
    buildwork_t *work = G_GetBuildwork(ent);
    bool const worked = work->look != 0, first = work->primary;
    work->look = 0, work->primary = false;
    if (!site || !worked) return;
    if (first && site->primary_builder == ent) site->primary_builder = NULL, site_speed(building, 0.0f);
    if (first || !S_SiteBuilder(building)) return;
    site_count(building);
    S_RepairHelperLeft(building);
}

/* Whether the first builder began in this very frame. He never moves his own look on. */
static bool site_begins(edict_t const *builder) { return G_GetBuildwork(builder)->look == level.time + SITE_LOOK; }

float S_SiteSeconds(edict_t const *building) {
    return site_begins(S_SiteBuilder(building)) ? 0.0f : (float)FRAMETIME / 1000.0f;
}

bool S_SiteTakesOver(edict_t *ent, edict_t const *building) {
    buildwork_t *work = G_GetBuildwork(ent);
    edict_t const *builder = S_SiteBuilder(building);
    if (work->primary || level.time < work->look) return false;
    work->look += SITE_LOOK;
    return !builder || site_begins(builder); /* he was not there yet for the others who look in the same frame */
}

/* The life follows the work, so damage done meanwhile stays. */
bool S_SiteAdvance(edict_t *building) {
    construction_t *site = G_GetConstruction(building);
    edictStat_s const *hp = &building->health;
    float const duration = MAX(1.0f, (float)building->data.UnitBalance->buildTime * 1000.0f);
    float const step = (float)FRAMETIME * site->speed;
    site->progress += step;
    G_UpdateConstructionAnimation(building);
    G_AddHealth(building, (hp->max_value - MAX(1.0f, hp->max_value * SITE_START_LIFE)) * step / duration);
#ifdef WC3_DEBUG_BUILD
    fprintf(stderr, "WC3_BUILD repair-progress building=%ld id=%.4s speed=%.3f progress=%.1f/%.1f health=%.1f/%.1f frame=%u\n",
            (long)(building - g_edicts), (cstring_t)&building->class_id, site->speed, site->progress, duration, hp->value,
            hp->max_value, building->s.frame);
#endif
    return site->progress >= duration;
}
