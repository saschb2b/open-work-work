/* g_jass_frame.c — Server-side Reforged 1.31+ Blz*Frame* registry and BlzLoadTOCFile. */
#include "g_jass_frame.h"
#include "hud/hud_local.h"

static jassFrame_t g_jass_frames[MAX_JASS_FRAMES];
static uint32_t g_jass_frame_high_water;

void G_ClearJassFrames(void) {
    memset(g_jass_frames, 0, sizeof(g_jass_frames));
    g_jass_frame_high_water = 0;
}

static jassFrame_t *G_JassFrameAlloc(void) {
    FOR_LOOP(i, MAX_JASS_FRAMES) {
        if (!g_jass_frames[i].inuse) {
            jassFrame_t *f = &g_jass_frames[i];
            memset(f, 0, sizeof(*f));
            f->inuse = true;
            f->id = i + 1;
            f->origin_type = -1;
            f->visible = true;
            f->enabled = true;
            f->scale = 1.0f;
            f->alpha = 255;
            f->text_color = 0xFFFFFFFFu;
            f->vertex_color = 0xFFFFFFFFu;
            if (i + 1 > g_jass_frame_high_water) g_jass_frame_high_water = i + 1;
            return f;
        }
    }
    fprintf(stderr, "WC3: BlzCreateFrame pool full (%u frames)\n", (unsigned)MAX_JASS_FRAMES);
    return NULL;
}

jassFrame_t *G_JassFrameById(uint32_t id) {
    if (!id || id > MAX_JASS_FRAMES) return NULL;
    return g_jass_frames[id - 1].inuse ? &g_jass_frames[id - 1] : NULL;
}

jassFrame_t *G_JassFrameFromHandle(handle_t h) {
    jassFrame_t *f = (jassFrame_t *)h;
    if (!f || f < g_jass_frames || f >= g_jass_frames + MAX_JASS_FRAMES) return NULL;
    if ((uintptr_t)((uint8_t *)f - (uint8_t *)g_jass_frames) % sizeof(jassFrame_t) != 0) return NULL;
    return f->inuse ? f : NULL;
}

bool G_LoadTOCFile(cstring_t toc_path) {
    uint32_t size = 0;
    char *raw;
    char *p;
    bool loaded_any = false, failed = false;

    if (!toc_path || !*toc_path) return false;
    raw = Game_ReadAsset(&gi, toc_path, GAME_ASSET_READ, &size);
    if (!raw || !size) {
        if (raw) gi.MemFree(raw);
        return false;
    }
    {
        char *copy = gi.MemAlloc((long)(size + 1));
        memcpy(copy, raw, size);
        copy[size] = '\0';
        gi.MemFree(raw);
        p = copy;
        if (size >= 3 && (uint8_t)p[0] == 0xEF && (uint8_t)p[1] == 0xBB && (uint8_t)p[2] == 0xBF) p += 3;
        while (*p) {
            char *line = p;
            char *end;
            while (*p && *p != '\n' && *p != '\r') p++;
            end = p;
            while (*p == '\n' || *p == '\r') p++;
            while (line < end && (*line == ' ' || *line == '\t')) line++;
            while (end > line && (end[-1] == ' ' || end[-1] == '\t')) end--;
            *end = '\0';
            if (!*line || (line[0] == '/' && line[1] == '/')) continue;
            if (UI_EnsureFDF(line)) loaded_any = true;
            else failed = true;
        }
        gi.MemFree(copy);
    }
    return loaded_any && !failed;
}

jassFrame_t *G_JassFrameGetOrigin(int32_t origin_type, int32_t index) {
    jassFrame_t *f;
    if (origin_type < 0 || index < 0) return NULL;
    FOR_LOOP(i, g_jass_frame_high_water) {
        jassFrame_t *cand = &g_jass_frames[i];
        if (cand->inuse && cand->origin_type == origin_type && cand->origin_index == index) return cand;
    }
    f = G_JassFrameAlloc();
    if (!f) return NULL;
    f->origin_type = origin_type;
    f->origin_index = index;
    snprintf(f->name, sizeof(f->name), "OriginFrame_%d_%d", (int)origin_type, (int)index);
    strlcpy(f->type_name, "ORIGIN", sizeof(f->type_name));
    if (origin_type == 0 || origin_type == 1) { /* ORIGIN_FRAME_GAME_UI / WORLD_FRAME */
        f->width = 0.8f;
        f->height = 0.6f;
    }
    return f;
}

static void G_JassFrameSeedFromFDF(jassFrame_t *f, cstring_t template_name) {
    frameDef_t const *tpl;
    if (!f || !template_name || !*template_name) return;
    tpl = UI_FindFrame(template_name);
    if (!tpl) return;
    if (tpl->Width > 0.0f) f->width = tpl->Width;
    if (tpl->Height > 0.0f) f->height = tpl->Height;
    if (tpl->Text && *tpl->Text && !f->text[0]) strlcpy(f->text, tpl->Text, sizeof(f->text));
}

jassFrame_t *G_JassFrameCreate(cstring_t type_name, cstring_t name, jassFrame_t *owner,
                               cstring_t inherits, int32_t priority, int32_t create_context) {
    jassFrame_t *f;
    if (!name || !*name) return NULL;
    f = G_JassFrameAlloc();
    if (!f) return NULL;
    f->parent_id = owner ? owner->id : 0;
    f->priority = priority;
    f->create_context = create_context;
    strlcpy(f->name, name, sizeof(f->name));
    if (type_name && *type_name) strlcpy(f->type_name, type_name, sizeof(f->type_name));
    if (inherits && *inherits) strlcpy(f->inherits, inherits, sizeof(f->inherits));
    G_JassFrameSeedFromFDF(f, inherits);
    G_JassFrameSeedFromFDF(f, name);
    return f;
}

jassFrame_t *G_JassFrameByName(cstring_t name, int32_t create_context) {
    if (!name || !*name) return NULL;
    for (uint32_t i = g_jass_frame_high_water; i > 0; --i) {
        jassFrame_t *f = &g_jass_frames[i - 1];
        if (f->inuse && f->origin_type < 0 && f->create_context == create_context &&
            !strcmp(f->name, name))
            return f;
    }
    return NULL;
}

void G_JassFrameDestroy(jassFrame_t *frame) {
    uint32_t id;
    if (!frame || !frame->inuse || frame->origin_type >= 0) return;
    id = frame->id;
    frame->inuse = false;
    FOR_LOOP(i, g_jass_frame_high_water) {
        if (g_jass_frames[i].inuse && g_jass_frames[i].parent_id == id)
            G_JassFrameDestroy(&g_jass_frames[i]);
    }
}

uint32_t G_JassFrameChildrenCount(jassFrame_t const *parent) {
    uint32_t count = 0;
    if (!parent || !parent->inuse) return 0;
    FOR_LOOP(i, g_jass_frame_high_water) {
        if (g_jass_frames[i].inuse && g_jass_frames[i].parent_id == parent->id) count++;
    }
    return count;
}

jassFrame_t *G_JassFrameGetChild(jassFrame_t const *parent, int32_t index) {
    int32_t seen = 0;
    if (!parent || !parent->inuse || index < 0) return NULL;
    FOR_LOOP(i, g_jass_frame_high_water) {
        if (g_jass_frames[i].inuse && g_jass_frames[i].parent_id == parent->id) {
            if (seen == index) return &g_jass_frames[i];
            seen++;
        }
    }
    return NULL;
}

void G_JassFrameSetText(jassFrame_t *frame, cstring_t text) {
    size_t max_len;
    if (!frame || !frame->inuse) return;
    max_len = sizeof(frame->text) - 1;
    if (frame->text_size_limit > 0 && frame->text_size_limit < max_len)
        max_len = frame->text_size_limit;
    snprintf(frame->text, max_len + 1, "%s", text ? text : "");
}

void G_JassFrameAddText(jassFrame_t *frame, cstring_t text) {
    size_t cur, max_len;
    if (!frame || !frame->inuse || !text || !*text) return;
    max_len = sizeof(frame->text) - 1;
    if (frame->text_size_limit > 0 && frame->text_size_limit < max_len)
        max_len = frame->text_size_limit;
    cur = strlen(frame->text);
    if (cur >= max_len) return;
    snprintf(frame->text + cur, max_len - cur + 1, "%s", text);
}

void G_JassFrameSetValue(jassFrame_t *frame, float value) {
    if (!frame || !frame->inuse) return;
    if (frame->has_min_max) {
        if (value < frame->min_value) value = frame->min_value;
        if (value > frame->max_value) value = frame->max_value;
    }
    frame->value = value;
}

void G_JassFrameSetAbsPoint(jassFrame_t *frame, uint32_t point, float x, float y) {
    if (!frame || !frame->inuse || point >= JASS_FRAME_POINTS) return;
    frame->points[point] = (jassFramePoint_t){ .used = true, .relative = false, .x = x, .y = y };
}

void G_JassFrameSetPoint(jassFrame_t *frame, uint32_t point, jassFrame_t const *relative,
                         uint32_t relative_point, float x, float y) {
    if (!frame || !frame->inuse || !relative || !relative->inuse ||
        point >= JASS_FRAME_POINTS || relative_point >= JASS_FRAME_POINTS) return;
    frame->points[point] = (jassFramePoint_t){
        .used = true,
        .relative = true,
        .relative_id = relative->id,
        .relative_point = (uint8_t)relative_point,
        .x = x,
        .y = y,
    };
}

void G_JassFrameSetAllPoints(jassFrame_t *frame, jassFrame_t const *relative) {
    if (!frame || !frame->inuse || !relative || !relative->inuse) return;
    G_JassFrameClearAllPoints(frame);
    G_JassFrameSetPoint(frame, FRAMEPOINT_TOPLEFT, relative, FRAMEPOINT_TOPLEFT, 0.0f, 0.0f);
    G_JassFrameSetPoint(frame, FRAMEPOINT_BOTTOMRIGHT, relative, FRAMEPOINT_BOTTOMRIGHT, 0.0f, 0.0f);
    if (relative->width > 0.0f) frame->width = relative->width;
    if (relative->height > 0.0f) frame->height = relative->height;
}

void G_JassFrameClearAllPoints(jassFrame_t *frame) {
    if (!frame || !frame->inuse) return;
    memset(frame->points, 0, sizeof(frame->points));
}

void G_JassFramePoolRange(jassFrame_t const **out_frames, uint32_t *out_count) {
    if (out_frames) *out_frames = g_jass_frames;
    if (out_count) *out_count = g_jass_frame_high_water;
}
