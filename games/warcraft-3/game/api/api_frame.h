#ifndef api_frame_h
#define api_frame_h

#include "jass/jass.h"
#include "../g_jass_frame.h"

/* Placeholders kept for not-yet-implemented frame events (next PR) and OS key/mouse input. */
static uint32_t JassFrameUnsupported(cstring_t native) {
    static bool warned;
    if (!warned) {
        warned = true;
        fprintf(stderr, "WC3: frame event/input native not yet implemented (first: %s)\n", native);
    }
    return 0;
}

#define JASS_FRAME_STUB(NAME, PUSH) \
uint32_t NAME(jass_t *j) { JassFrameUnsupported(#NAME); return PUSH; }

static uint32_t JassFramePush(jass_t *j, jassFrame_t *f) {
    return f ? jass_pushlighthandle(j, f, "framehandle") : jass_pushnullhandle(j, "framehandle");
}

static jassFrame_t *JassCheckFrame(jass_t *j, int idx) {
    return G_JassFrameFromHandle(jass_checkhandle(j, idx, "framehandle"));
}

static uint32_t JassCheckEnumHandle(jass_t *j, int idx, cstring_t type) {
    uint32_t const *val = jass_checkhandle(j, idx, type);
    return val ? *val : 0u;
}

uint32_t BlzLoadTOCFile(jass_t *j) {
    return jass_pushboolean(j, G_LoadTOCFile(jass_checkstring(j, 1)));
}

uint32_t BlzGetOriginFrame(jass_t *j) {
    uint32_t const *type = jass_checkhandle(j, 1, "originframetype");
    int32_t const index = jass_checkinteger(j, 2);
    return JassFramePush(j, type ? G_JassFrameGetOrigin((int32_t)*type, index) : NULL);
}

uint32_t BlzGetFrameByName(jass_t *j) {
    return JassFramePush(j, G_JassFrameByName(jass_checkstring(j, 1), jass_checkinteger(j, 2)));
}

uint32_t BlzCreateFrame(jass_t *j) {
    cstring_t name = jass_checkstring(j, 1);
    jassFrame_t *owner = JassCheckFrame(j, 2);
    int32_t priority = jass_checkinteger(j, 3);
    int32_t ctx = jass_checkinteger(j, 4);
    return JassFramePush(j, G_JassFrameCreate("FRAME", name, owner, NULL, priority, ctx));
}

uint32_t BlzCreateSimpleFrame(jass_t *j) {
    cstring_t name = jass_checkstring(j, 1);
    jassFrame_t *owner = JassCheckFrame(j, 2);
    int32_t ctx = jass_checkinteger(j, 3);
    return JassFramePush(j, G_JassFrameCreate("SIMPLEFRAME", name, owner, NULL, 0, ctx));
}

uint32_t BlzCreateFrameByType(jass_t *j) {
    cstring_t type_name = jass_checkstring(j, 1);
    cstring_t name = jass_checkstring(j, 2);
    jassFrame_t *owner = JassCheckFrame(j, 3);
    cstring_t inherits = jass_checkstring(j, 4);
    int32_t ctx = jass_checkinteger(j, 5);
    return JassFramePush(j, G_JassFrameCreate(type_name, name, owner, inherits, 0, ctx));
}

uint32_t BlzDestroyFrame(jass_t *j) { G_JassFrameDestroy(JassCheckFrame(j, 1)); return 0; }
uint32_t BlzFrameGetName(jass_t *j) {
    jassFrame_t *f = JassCheckFrame(j, 1);
    return jass_pushstring(j, f ? f->name : "");
}
uint32_t BlzFrameGetParent(jass_t *j) {
    jassFrame_t *f = JassCheckFrame(j, 1);
    return JassFramePush(j, f ? G_JassFrameById(f->parent_id) : NULL);
}
uint32_t BlzFrameSetParent(jass_t *j) {
    jassFrame_t *f = JassCheckFrame(j, 1), *p = JassCheckFrame(j, 2);
    if (f && p && f != p && f->origin_type < 0) f->parent_id = p->id;
    return 0;
}
uint32_t BlzFrameGetChildrenCount(jass_t *j) {
    return jass_pushinteger(j, (int32_t)G_JassFrameChildrenCount(JassCheckFrame(j, 1)));
}
uint32_t BlzFrameGetChild(jass_t *j) {
    return JassFramePush(j, G_JassFrameGetChild(JassCheckFrame(j, 1), jass_checkinteger(j, 2)));
}

uint32_t BlzFrameClearAllPoints(jass_t *j) { G_JassFrameClearAllPoints(JassCheckFrame(j, 1)); return 0; }
uint32_t BlzFrameSetAbsPoint(jass_t *j) {
    G_JassFrameSetAbsPoint(JassCheckFrame(j, 1), JassCheckEnumHandle(j, 2, "framepointtype"),
                           jass_checknumber(j, 3), jass_checknumber(j, 4));
    return 0;
}
uint32_t BlzFrameSetPoint(jass_t *j) {
    G_JassFrameSetPoint(JassCheckFrame(j, 1), JassCheckEnumHandle(j, 2, "framepointtype"),
                        JassCheckFrame(j, 3), JassCheckEnumHandle(j, 4, "framepointtype"),
                        jass_checknumber(j, 5), jass_checknumber(j, 6));
    return 0;
}
uint32_t BlzFrameSetAllPoints(jass_t *j) {
    G_JassFrameSetAllPoints(JassCheckFrame(j, 1), JassCheckFrame(j, 2));
    return 0;
}

uint32_t BlzFrameSetSize(jass_t *j) {
    jassFrame_t *f = JassCheckFrame(j, 1);
    if (f) { f->width = jass_checknumber(j, 2); f->height = jass_checknumber(j, 3); }
    return 0;
}
uint32_t BlzFrameGetWidth(jass_t *j) {
    jassFrame_t *f = JassCheckFrame(j, 1);
    return jass_pushnumber(j, f ? f->width : 0.0f);
}
uint32_t BlzFrameGetHeight(jass_t *j) {
    jassFrame_t *f = JassCheckFrame(j, 1);
    return jass_pushnumber(j, f ? f->height : 0.0f);
}
uint32_t BlzFrameSetScale(jass_t *j) {
    jassFrame_t *f = JassCheckFrame(j, 1);
    if (f) f->scale = jass_checknumber(j, 2);
    return 0;
}
uint32_t BlzFrameSetLevel(jass_t *j) {
    jassFrame_t *f = JassCheckFrame(j, 1);
    if (f) f->level = jass_checkinteger(j, 2);
    return 0;
}

uint32_t BlzFrameSetText(jass_t *j) { G_JassFrameSetText(JassCheckFrame(j, 1), jass_checkstring(j, 2)); return 0; }
uint32_t BlzFrameAddText(jass_t *j) { G_JassFrameAddText(JassCheckFrame(j, 1), jass_checkstring(j, 2)); return 0; }
uint32_t BlzFrameGetText(jass_t *j) {
    jassFrame_t *f = JassCheckFrame(j, 1);
    return jass_pushstring(j, f ? f->text : "");
}
uint32_t BlzFrameSetTextSizeLimit(jass_t *j) {
    jassFrame_t *f = JassCheckFrame(j, 1);
    int32_t limit = jass_checkinteger(j, 2);
    if (f) f->text_size_limit = limit > 0 ? (uint32_t)limit : 0u;
    return 0;
}
uint32_t BlzFrameGetTextSizeLimit(jass_t *j) {
    jassFrame_t *f = JassCheckFrame(j, 1);
    return jass_pushinteger(j, f ? (int32_t)f->text_size_limit : 0);
}
uint32_t BlzFrameSetTextColor(jass_t *j) {
    jassFrame_t *f = JassCheckFrame(j, 1);
    if (f) f->text_color = (uint32_t)jass_checkinteger(j, 2);
    return 0;
}
uint32_t BlzFrameSetTextAlignment(jass_t *j) {
    jassFrame_t *f = JassCheckFrame(j, 1);
    if (f) {
        f->vert_align = (uint8_t)JassCheckEnumHandle(j, 2, "textaligntype");
        f->horz_align = (uint8_t)JassCheckEnumHandle(j, 3, "textaligntype");
    }
    return 0;
}
uint32_t BlzFrameSetFont(jass_t *j) {
    jassFrame_t *f = JassCheckFrame(j, 1);
    if (f) {
        strlcpy(f->font, jass_checkstring(j, 2), sizeof(f->font));
        f->font_height = jass_checknumber(j, 3);
        f->font_flags = jass_checkinteger(j, 4);
    }
    return 0;
}

uint32_t BlzFrameSetVisible(jass_t *j) {
    jassFrame_t *f = JassCheckFrame(j, 1);
    if (f) f->visible = jass_checkboolean(j, 2);
    return 0;
}
uint32_t BlzFrameIsVisible(jass_t *j) {
    jassFrame_t *f = JassCheckFrame(j, 1);
    return jass_pushboolean(j, f && f->visible);
}
uint32_t BlzFrameSetEnable(jass_t *j) {
    jassFrame_t *f = JassCheckFrame(j, 1);
    if (f) f->enabled = jass_checkboolean(j, 2);
    return 0;
}
uint32_t BlzFrameGetEnable(jass_t *j) {
    jassFrame_t *f = JassCheckFrame(j, 1);
    return jass_pushboolean(j, f && f->enabled);
}
uint32_t BlzFrameSetAlpha(jass_t *j) {
    jassFrame_t *f = JassCheckFrame(j, 1);
    int32_t a = jass_checkinteger(j, 2);
    if (f) f->alpha = (uint8_t)(a < 0 ? 0 : (a > 255 ? 255 : a));
    return 0;
}
uint32_t BlzFrameGetAlpha(jass_t *j) {
    jassFrame_t *f = JassCheckFrame(j, 1);
    return jass_pushinteger(j, f ? (int32_t)f->alpha : 0);
}
uint32_t BlzFrameSetFocus(jass_t *j) {
    jassFrame_t *f = JassCheckFrame(j, 1);
    if (f) f->focused = jass_checkboolean(j, 2);
    return 0;
}
uint32_t BlzFrameCageMouse(jass_t *j) {
    jassFrame_t *f = JassCheckFrame(j, 1);
    if (f) f->cage_mouse = jass_checkboolean(j, 2);
    return 0;
}

uint32_t BlzFrameSetValue(jass_t *j) { G_JassFrameSetValue(JassCheckFrame(j, 1), jass_checknumber(j, 2)); return 0; }
uint32_t BlzFrameGetValue(jass_t *j) {
    jassFrame_t *f = JassCheckFrame(j, 1);
    return jass_pushnumber(j, f ? f->value : 0.0f);
}
uint32_t BlzFrameSetMinMaxValue(jass_t *j) {
    jassFrame_t *f = JassCheckFrame(j, 1);
    if (f) {
        f->min_value = jass_checknumber(j, 2);
        f->max_value = jass_checknumber(j, 3);
        f->has_min_max = true;
        G_JassFrameSetValue(f, f->value);
    }
    return 0;
}
uint32_t BlzFrameSetStepSize(jass_t *j) {
    jassFrame_t *f = JassCheckFrame(j, 1);
    if (f) f->step_size = jass_checknumber(j, 2);
    return 0;
}

uint32_t BlzFrameSetTexture(jass_t *j) {
    jassFrame_t *f = JassCheckFrame(j, 1);
    if (f) {
        strlcpy(f->texture, jass_checkstring(j, 2), sizeof(f->texture));
        f->texture_flag = jass_checkinteger(j, 3);
        f->texture_blend = jass_checkboolean(j, 4);
    }
    return 0;
}
uint32_t BlzFrameSetVertexColor(jass_t *j) {
    jassFrame_t *f = JassCheckFrame(j, 1);
    if (f) f->vertex_color = (uint32_t)jass_checkinteger(j, 2);
    return 0;
}
uint32_t BlzFrameSetModel(jass_t *j) {
    jassFrame_t *f = JassCheckFrame(j, 1);
    if (f) {
        strlcpy(f->model, jass_checkstring(j, 2), sizeof(f->model));
        f->model_camera = jass_checkinteger(j, 3);
    }
    return 0;
}
uint32_t BlzFrameSetSpriteAnimate(jass_t *j) { (void)j; return 0; }
uint32_t BlzFrameSetTooltip(jass_t *j) {
    jassFrame_t *f = JassCheckFrame(j, 1), *tip = JassCheckFrame(j, 2);
    if (f) f->tooltip_id = tip ? tip->id : 0;
    return 0;
}
uint32_t BlzEnableUIAutoPosition(jass_t *j) { (void)j; return 0; }

JASS_FRAME_STUB(BlzTriggerRegisterFrameEvent, jass_pushnullhandle(j, "event"))
JASS_FRAME_STUB(BlzGetTriggerFrame, jass_pushnullhandle(j, "framehandle"))
JASS_FRAME_STUB(BlzGetTriggerFrameEvent, jass_pushnullhandle(j, "frameeventtype"))
JASS_FRAME_STUB(BlzGetTriggerFrameValue, jass_pushnumber(j, 0.0f))
JASS_FRAME_STUB(BlzGetTriggerFrameText, jass_pushstring(j, ""))
JASS_FRAME_STUB(BlzFrameClick, 0)
JASS_FRAME_STUB(BlzGetTriggerPlayerKey, jass_pushnullhandle(j, "oskeytype"))
JASS_FRAME_STUB(BlzGetTriggerPlayerMetaKey, jass_pushinteger(j, 0))
JASS_FRAME_STUB(BlzGetTriggerPlayerIsKeyDown, jass_pushboolean(j, false))
JASS_FRAME_STUB(BlzGetTriggerPlayerMouseButton, jass_pushnullhandle(j, "mousebuttontype"))

/* The engine has no mouse event context yet. These are the 1.29.2
 * results outside a mouse event. */
uint32_t BlzGetTriggerPlayerMouseX(jass_t *j) {
    return jass_pushnumber(j, 0.0f);
}
uint32_t BlzGetTriggerPlayerMouseY(jass_t *j) {
    return jass_pushnumber(j, 0.0f);
}
uint32_t BlzGetTriggerPlayerMousePosition(jass_t *j) {
    return jass_pushnullhandle(j, "location");
}

/* Non-zero 16:9 fallback dimensions so aspect-ratio math (width / height) never divides by zero. */
JASS_FRAME_STUB(BlzGetLocalClientWidth, jass_pushinteger(j, 1920))
JASS_FRAME_STUB(BlzGetLocalClientHeight, jass_pushinteger(j, 1080))

#endif
