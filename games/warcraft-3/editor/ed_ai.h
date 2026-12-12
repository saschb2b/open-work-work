/*
 * ed_ai.h - high-level AI map-building and inspection commands (docs/editor/ai-bridge.md): every command logs to
 * stderr and emits structured lines to ed.ei.Reply (client/cl_editor_bridge.c), and every mutation flows through the
 * map document's real undo history (Ed_Push).
 *
 *   ed_ai.c         map inspection (ed_info, ed_list), placement/edit (ed_spawn, ed_doodad, ed_region, ed_cam_add,
 *                   ed_move_obj, ed_delete_obj, ed_unit_prop), lifecycle (ed_undo, ed_redo, ed_save, ed_saveas, ed_open)
 *   ed_ai_terrain.c terrain queries (ed_terrain_query), sculpting/painting (ed_terrain), new map (ed_newmap)
 *   ed_ai_obj.c     Object Editor (ed_obj_list/new/get/set/reset/delete), triggers & JASS (ed_trig_list/new/code,
 *                   ed_validate)
 *   ed_ai_trig.c    a trigger's Enabled and Initially On (ed_trig_set), its deletion (ed_trig_delete)
 *   ed_ai_scen.c    players (ed_player) and Map Properties' description texts (ed_mapinfo)
 *   ed_ai_atmos.c   Map Properties' fog, weather, light and sound environments, water tint (ed_atmosphere)
 *   ed_ai_scatter.c doodads strewn where the ground takes them (ed_scatter)
 *   ed_ai_tileset.c the map's tile lists, a ground tile of any tileset added or removed (ed_tileset)
 *   ed_ai_bounds.c  the camera margins, playable area and camera bounds, the margins set with the map edge (ed_bounds)
 */
#ifndef ed_ai_h
#define ed_ai_h

#include "ed_local.h"

#define ED_AI_LINE 1536 // bytes; one structured reply line (fits Object Editor values up to W3O_MAX_VALUE + prefix)

/* Emit one structured reply line to both stderr ("editor: ...") and ed.ei.Reply. */
void Ed_Reply(cstring_t fmt, ...);
/* Emit one error line ("error: ...") to both stderr and ed.ei.Reply (marks the bridge response ok:false). */
void Ed_ReplyError(cstring_t fmt, ...);
bool Ed_AINeedMap(cstring_t cmd);
bool Ed_AIId(cstring_t arg, uint32_t *out);
cstring_t Ed_AIIdStr(uint32_t id, char out[5]);
/* A comma-separated list of four-character ids (ground tiles or cliff types) into out, cut where size ends. */
void Ed_AIIdList(uint32_t const *ids, uint32_t count, char *out, size_t size);
bool Ed_AIFloat(cstring_t arg, float *out);
bool Ed_AIInt(cstring_t arg, int32_t *out);
/* A text file the bridge names, read whole for a command; NULL, with the reply's error for cmd, when it cannot be. */
char *Ed_AIReadText(cstring_t cmd, cstring_t path);
/* The open map's war3map.wts, NULL when it has none: W3_TextOf then gives a field as it stands. */
wtsFile_t const *Ed_AIWts(void);

void Ed_AIInit(void);
void Ed_AIShutdown(void);
void Ed_AITerrainInit(void);
void Ed_AITerrainShutdown(void);
void Ed_AIObjInit(void);
void Ed_AIObjShutdown(void);
void Ed_AITrigInit(void);
void Ed_AITrigShutdown(void);
void Ed_AIScenInit(void);
void Ed_AIScenShutdown(void);
void Ed_AIAtmosInit(void);
void Ed_AIAtmosShutdown(void);
void Ed_AIScatterInit(void);
void Ed_AIScatterShutdown(void);
void Ed_AITilesetInit(void);
void Ed_AITilesetShutdown(void);
void Ed_AIBoundsInit(void);
void Ed_AIBoundsShutdown(void);

#endif
