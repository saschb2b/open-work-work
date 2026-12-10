#ifndef g_jass_frame_h
#define g_jass_frame_h

#include "g_local.h"

#define MAX_JASS_FRAMES 1024u
#define JASS_FRAME_POINTS 9u /* FRAMEPOINT_TOPLEFT (0) .. FRAMEPOINT_BOTTOMRIGHT (8) */

typedef struct {
    bool used;
    bool relative;
    uint32_t relative_id;
    uint8_t relative_point;
    float x, y;
} jassFramePoint_t;

typedef struct {
    bool inuse;
    bool visible;
    bool enabled;
    bool focused;
    bool cage_mouse;
    bool has_min_max;
    bool texture_blend;
    uint32_t id;
    uint32_t parent_id;
    uint32_t tooltip_id;
    int32_t create_context;
    int32_t priority;
    int32_t level;
    int32_t origin_type; /* -1 for script-created frames, >= 0 for BlzGetOriginFrame */
    int32_t origin_index;
    int32_t texture_flag;
    int32_t model_camera;
    int32_t font_flags;
    char name[128];
    char type_name[64];
    char inherits[128];
    char text[512];
    char texture[256];
    char model[256];
    char font[256];
    float font_height;
    float width, height, scale;
    float value, min_value, max_value, step_size;
    uint32_t text_color, vertex_color;
    uint32_t text_size_limit;
    uint8_t alpha;
    uint8_t vert_align, horz_align;
    jassFramePoint_t points[JASS_FRAME_POINTS];
} jassFrame_t;

void G_ClearJassFrames(void);
bool G_LoadTOCFile(cstring_t toc_path);
jassFrame_t *G_JassFrameGetOrigin(int32_t origin_type, int32_t index);
jassFrame_t *G_JassFrameCreate(cstring_t type_name, cstring_t name, jassFrame_t *owner,
                               cstring_t inherits, int32_t priority, int32_t create_context);
jassFrame_t *G_JassFrameByName(cstring_t name, int32_t create_context);
jassFrame_t *G_JassFrameById(uint32_t id);
jassFrame_t *G_JassFrameFromHandle(handle_t h);
void G_JassFrameDestroy(jassFrame_t *frame);
uint32_t G_JassFrameChildrenCount(jassFrame_t const *parent);
jassFrame_t *G_JassFrameGetChild(jassFrame_t const *parent, int32_t index);
void G_JassFrameSetText(jassFrame_t *frame, cstring_t text);
void G_JassFrameAddText(jassFrame_t *frame, cstring_t text);
void G_JassFrameSetValue(jassFrame_t *frame, float value);
void G_JassFrameSetAbsPoint(jassFrame_t *frame, uint32_t point, float x, float y);
void G_JassFrameSetPoint(jassFrame_t *frame, uint32_t point, jassFrame_t const *relative,
                         uint32_t relative_point, float x, float y);
void G_JassFrameSetAllPoints(jassFrame_t *frame, jassFrame_t const *relative);
void G_JassFrameClearAllPoints(jassFrame_t *frame);
void G_JassFramePoolRange(jassFrame_t const **out_frames, uint32_t *out_count);

#endif
