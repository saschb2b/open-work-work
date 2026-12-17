#include "g_local.h"
#include "skills/s_skills.h"

#define WC3_BUILD_SITE_INDICATOR_ALPHA 128 // 0..255 alpha; translucent Construction Site Indicator presentation

/* Construction Site Indicator. RoC and TFT both show a translucent copy of the
 * normal building model while the worker travels to the accepted site. The
 * indicator is private order presentation: only its owner receives it in
 * snapshots. It has no collision and never bakes static pathing. Its footprint
 * still displaces friendly mobile units at placement time; the real structure
 * repeats that displacement when construction starts. */
edict_t *G_CreateBuildPreview(edict_t *builder, uint32_t building_id, vec2_t const *location) {
    edict_t *preview;
    animation_t const *stand;

    if (!builder || !location || !G_UnitIsBuilding(building_id)) return NULL;
    preview = G_Spawn();
    if (!preview) return NULL;
    preview->class_id = preview->s.class_id = building_id;
    preview->spawn_time = G_Time();
    preview->s.origin2 = *location;
    preview->s.origin.x = location->x;
    preview->s.origin.y = location->y;
    preview->s.origin.z = CM_GetHeightAtPoint(location->x, location->y);
    preview->s.scale = 1.0f;
    /* Match the cursor and the eventual structure from frame one. Setting only facing made
     * orientInterp turn the stationary indicator from zero while the builder walked. */
    preview->s.angle = preview->facing = -M_PI / 2;
    preview->s.player = builder->s.player;
    SP_CallSpawn(preview);
    preview->owner = builder; /* lets direct indicator removal detach accepted build intent */
    /* Pending construction is private player feedback, unlike the real
     * building that replaces it when construction starts. Keep the normal
     * entity/model path, but never send this marker to allies or opponents. */
    preview->svflags |= SVF_OWNER_ONLY;
    preview->collision = 0.0f;
    preview->s.collision = 0.0f;
    preview->s.flags |= EF_NOT_SELECTABLE;
    preview->s.renderfx |= RF_NO_UBERSPLAT;
    /* SP_CallSpawn binds the normal building sight radius. A construction
     * preview is only an order marker; it must not reveal terrain before the
     * worker reaches the site and starts the real building. */
    preview->s.flags &= ~EF_FOW_REVEALER;
    preview->runtime.sight_radius.day = 0.0f;
    preview->runtime.sight_radius.night = 0.0f;
    gi.LinkEntity(preview);

    /* Retail's Construction Site Indicator is the normal building model made
     * translucent, not the first frame of Birth. Freeze the completed Stand
     * presentation while the worker is still travelling to the accepted site. */
    G_SetUnitAnimation(preview, "stand");
    stand = preview->animation;
    if (stand) preview->s.frame = stand->interval[0];
    preview->aiflags |= AI_HOLD_FRAME;
    preview->vertex_color = MAKE(color32_t, 255, 255, 255, WC3_BUILD_SITE_INDICATOR_ALPHA);
    G_SetUnitFlag(preview, UNIT_FLAG_VERTEX_COLOR_SET, true);
    if (!G_DisplaceBuildOccupants(builder, preview)) {
#ifdef WC3_DEBUG_BUILD
        fprintf(stderr, "WC3_BUILD preview-displace-incomplete worker=%ld preview=%ld id=%.4s\n",
                (long)(builder - g_edicts), (long)(preview - g_edicts), (cstring_t)&building_id);
#endif
    }
#ifdef WC3_DEBUG_BUILD
    fprintf(stderr, "WC3_BUILD preview-create worker=%ld preview=%ld id=%.4s point=(%.1f,%.1f)\n",
            (long)(builder - g_edicts), (long)(preview - g_edicts), (cstring_t)&building_id,
            location->x, location->y);
#endif
    return preview;
}

void G_ClearBuildPreview(edict_t *builder) {
    edict_t *preview;

    S_BuildOrderRefund(builder); /* the pending order's cost comes back with its indicator (#1704) */
    if (!builder || !builder->orders || !(preview = builder->orders->build_preview)) return;
#ifdef WC3_DEBUG_BUILD
    fprintf(stderr, "WC3_BUILD preview-clear worker=%ld preview=%ld id=%.4s\n",
            (long)(builder - g_edicts), (long)(preview - g_edicts), (cstring_t)&preview->class_id);
#endif
    builder->orders->build_preview = NULL;
    G_FreeEdict(preview);
}
