/*
 * ed_region.h - the Region and Camera palettes (ed_region.c, ed_camera.c, docs/editor/regions-and-cameras.md): their
 * strings, the parts of RegionPropsDialog, CameraPropsDialog and ColorDialog from UI\WorldEditLayout.txt, the drag
 * under way and the fields of the dialog that is up. ed_we.c has them read with the strings, ed_ui.c shows the palettes
 * and dialogs, ed_view.c hands them the mouse and draws their overlays, and the edits are ed_doc.c's (CMD_PLACE,
 * CMD_DELETE, CMD_MODIFY on war3map.w3r's and war3map.w3c's lists).
 */
#ifndef ed_region_h
#define ed_region_h

#include "ed_local.h"
#include "games/warcraft-3/common/w3_regions.h"

#define ED_CAMERA_VALUES 9 // CameraPropsDialog's rows: war3map.w3c's nine floats from the target on (target x and y, z
                           // offset, rotation, angle of attack, distance, roll, field of view, far clipping)
#define ED_FIELD 32        // bytes; a number field of the dialogs
/* TODO: how near an edge World Editor 1.29.2 grabs a region, and the look of its camera markers, are not in its data;
 * these are the editor's own. */
#define ED_EDGE_GRAB 5.0f  // pixels; a press this near a side of the selected region resizes it by that side
#define ED_CAMERA_LINE 1.5f // pixels; the line from a camera's target to its eye

/* The palettes' and dialogs' strings: one key of UI\WorldEditStrings.txt each (ed_region.c's ed_region_keys). */
typedef enum {
    R_REGION, R_CAMERA, R_REGIONPROPS, R_MINX, R_MAXX, R_MINY, R_MAXY, R_EDITCOLOR, R_HASWEATHER, R_HASSOUND,
    R_NOSOUNDS, R_REGION_EDIT, R_REGION_VIEW, R_REGION_RENAME, R_REGION_DELETE, R_ENTERREGION, R_REGIONEXISTS,
    R_REGIONSPACES, R_CAMERA_CREATE, R_CAMERA_MOVETO, R_CAMERA_COPY, R_CAMERAPROPS, R_CAMERA_NAME, R_CAMERA_VALUES,
    R_CAMERA_PREVIEW, R_TARGX, R_TARGY, R_ZOFF, R_DIR, R_AOA, R_DIST, R_ROLL, R_FOV, R_FARZ, R_CAMERA_EDIT,
    R_CAMERA_VIEW, R_CAMERA_RENAME, R_CAMERA_DELETE, R_ENTERCAMERA, R_CAMERAEXISTS, R_CAMERASPACES, R_CHOOSECOLOR,
    R_RED, R_GREEN, R_BLUE, R_COUNT
} edRegionString_t;

/* The dialogs' parts, each from a key of a WorldEditLayout.txt section (ed_region_parts): RegionPropsDialog's,
 * CameraPropsDialog's (a value row's label and field count from the row, CamValRowHeight apart, from CamValRowStart;
 * the preview checkbox from the row after the last) and ColorDialog's. */
typedef enum {
    RP_DLG, RP_ICON, RP_NAME, RP_MINX_LABEL, RP_MINX, RP_MAXX_LABEL, RP_MAXX, RP_MINY_LABEL, RP_MINY, RP_MAXY_LABEL,
    RP_MAXY, RP_COLOR_BUTTON, RP_COLOR_IMAGE, RP_WEATHER_CHECK, RP_WEATHER_MENU, RP_SOUND_CHECK, RP_SOUND_MENU,
    CP_DLG, CP_NAME_LABEL, CP_NAME, CP_VALS_LABEL, CP_ROW, CP_LABEL, CP_EDIT, CP_SNAP,
    CD_DLG, CD_BOX, CD_RED_LABEL, CD_RED, CD_GREEN_LABEL, CD_GREEN, CD_BLUE_LABEL, CD_BLUE,
    RP_COUNT
} edRegionPart_t;

/* WorldEditLayout.txt's numbers that are no part: a field's height ([StandardEditBox]), a camera value row's. */
typedef enum { RV_EDIT_H, RV_ROW_H, RV_COUNT } edRegionValue_t;

/* What a drag on the map does with the Region or Camera palette shown. */
typedef enum { GRAB_NONE, GRAB_NEW, GRAB_MOVE, GRAB_EDGES, GRAB_CAMERA } edGrab_t;

typedef struct {
    char text[R_COUNT][ED_MAX_STRING];
    edRect_t parts[RP_COUNT];
    int32_t values[RV_COUNT];
    PATHSTR icon;                /* [WorldEditArt] RegionIcon: RegionPropsDialog's icon */
    uint32_t icon_gl;
    bool add;                    /* the Region palette's [RegionBrushes] Add is chosen: a drag draws a region */
    edGrab_t grab;
    uint32_t edges;              /* GRAB_EDGES: the rect's sides the drag moves, a bit per index */
    float at[2], to[2];          /* where the drag began on the map, where the pointer is */
    float from[4];               /* the dragged region's rect, or camera's target, as the drag found it */
    edLayer_t layer;             /* the record the dialog that is up edits */
    int32_t edit;
    int32_t menu;                /* the list row the right button last hit, whose context menu is up; -1 none */
    char vals[ED_CAMERA_VALUES][ED_FIELD], shown[ED_CAMERA_VALUES][ED_FIELD]; /* the number fields; as first shown */
    char rgb[3][ED_FIELD];       /* ColorDialog's red, green, blue */
    uint8_t color[4];            /* the region's colour as the dialog has it (blue, green, red, end byte) */
    bool weather, sound, preview;
    int32_t weather_at, sound_at; /* the drop-downs' rows */
} edRegions_t;

extern edRegions_t edr;

/* ed_region.c */
void Ed_LoadRegions(stbIniCache_t const *strings);
void Ed_RegionPalette(float min_w);
float Ed_ObjectListH(void);
void Ed_ObjectList(edLayer_t layer);
bool Ed_ObjectEvent(SDL_Event const *e);
void Ed_ObjectEnd(void);
void Ed_DrawObjects(struct nk_command_buffer *out);
void Ed_ObjectFrame(void);
void Ed_OpenObject(edLayer_t layer, uint32_t index);
bool Ed_NameOk(edLayer_t layer, int32_t index, cstring_t name);
void Ed_RegionPart(edRegionPart_t p, float dy);
void Ed_RegionLabel(edRegionPart_t p, float dy, cstring_t text);
float Ed_Number(uint32_t i, float old);
/* ed_camera.c */
void Ed_CameraPalette(float min_w);
bool Ed_CameraEvent(SDL_Event const *e);
void Ed_CameraEnd(void);
void Ed_DrawCameras(struct nk_command_buffer *out);
void Ed_OpenCamera(uint32_t index);
void Ed_ViewCameraAt(uint32_t index);
void Ed_CameraDialog(void);
/* ed_ground.c: the four actual corners for picking, the clipped polygon for drawing. Each plane can add at
 * most half as many points as it receives, even on uneven terrain (4, 6, 9, 13, 19, 28, 42). */
#define ED_GROUND_POINTS 42
void Ed_GroundFrame(void);
bool Ed_GroundRect(float const rect[4], float pts[8]);
uint32_t Ed_GroundPolygon(float const rect[4], float *pts);
bool Ed_GroundOutline(struct nk_command_buffer *out, float const rect[4], float width, struct nk_color color);
/* ed_view.c: the nearest marker, the view as a camera and a camera as the view */
edPick_t Ed_PickMarker(float x, float y, edLayer_t first, edLayer_t last);
void Ed_ViewCamera(w3cCamera_t *out);
void Ed_SetView(w3cCamera_t const *c);
/* ed_ui.c: [StringDialog]'s name field, lower by y; true when Enter was pressed in it */
bool Ed_NameField(float y);

#endif
