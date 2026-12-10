#ifndef api_frame_h
#define api_frame_h

#include "jass/jass.h"

/* TODO: Reforged frame UI (BlzCreateFrame, BlzGetOriginFrame, TOC files, frame events) needs script-created FDF
 * frames in the server-authored layout, which does not exist yet. Until then these natives keep a map script
 * running: frame getters and constructors give null, setters do nothing, TOC loads fail and frame events never
 * fire. Said once per process. See docs/games/warcraft-3/reforged-maps.md. */
static uint32_t JassFrameUnsupported(cstring_t native) {
    static bool warned;
    if (!warned) {
        warned = true;
        fprintf(stderr, "WC3: frame UI natives are not supported (first: %s); frames are null and do nothing\n", native);
    }
    return 0;
}

#define JASS_FRAME_STUB(NAME, PUSH) \
uint32_t NAME(jass_t *j) { JassFrameUnsupported(#NAME); return PUSH; }

JASS_FRAME_STUB(BlzGetOriginFrame, jass_pushnullhandle(j, "framehandle"))
JASS_FRAME_STUB(BlzGetFrameByName, jass_pushnullhandle(j, "framehandle"))
JASS_FRAME_STUB(BlzCreateFrame, jass_pushnullhandle(j, "framehandle"))
JASS_FRAME_STUB(BlzCreateSimpleFrame, jass_pushnullhandle(j, "framehandle"))
JASS_FRAME_STUB(BlzCreateFrameByType, jass_pushnullhandle(j, "framehandle"))
JASS_FRAME_STUB(BlzLoadTOCFile, jass_pushboolean(j, false))
JASS_FRAME_STUB(BlzTriggerRegisterFrameEvent, jass_pushnullhandle(j, "event"))
JASS_FRAME_STUB(BlzGetTriggerFrame, jass_pushnullhandle(j, "framehandle"))
JASS_FRAME_STUB(BlzGetTriggerFrameValue, jass_pushnumber(j, 0.0f))
JASS_FRAME_STUB(BlzGetTriggerFrameText, jass_pushstring(j, ""))
JASS_FRAME_STUB(BlzFrameGetValue, jass_pushnumber(j, 0.0f))
JASS_FRAME_STUB(BlzFrameGetWidth, jass_pushnumber(j, 0.0f))
JASS_FRAME_STUB(BlzFrameGetHeight, jass_pushnumber(j, 0.0f))
JASS_FRAME_STUB(BlzFrameGetText, jass_pushstring(j, ""))
JASS_FRAME_STUB(BlzFrameIsVisible, jass_pushboolean(j, false))
JASS_FRAME_STUB(BlzFrameClick, 0)
JASS_FRAME_STUB(BlzDestroyFrame, 0)
JASS_FRAME_STUB(BlzFrameClearAllPoints, 0)
JASS_FRAME_STUB(BlzFrameSetAbsPoint, 0)
JASS_FRAME_STUB(BlzFrameSetPoint, 0)
JASS_FRAME_STUB(BlzFrameSetAllPoints, 0)
JASS_FRAME_STUB(BlzFrameSetEnable, 0)
JASS_FRAME_STUB(BlzFrameSetLevel, 0)
JASS_FRAME_STUB(BlzFrameSetMinMaxValue, 0)
JASS_FRAME_STUB(BlzFrameSetScale, 0)
JASS_FRAME_STUB(BlzFrameSetSize, 0)
JASS_FRAME_STUB(BlzFrameSetStepSize, 0)
JASS_FRAME_STUB(BlzFrameSetText, 0)
JASS_FRAME_STUB(BlzFrameSetTextAlignment, 0)
JASS_FRAME_STUB(BlzFrameSetTextColor, 0)
JASS_FRAME_STUB(BlzFrameSetTexture, 0)
JASS_FRAME_STUB(BlzFrameSetValue, 0)
JASS_FRAME_STUB(BlzFrameSetVisible, 0)
JASS_FRAME_STUB(BlzFrameSetAlpha, 0)
JASS_FRAME_STUB(BlzFrameSetTooltip, 0)
JASS_FRAME_STUB(BlzEnableUIAutoPosition, 0)
JASS_FRAME_STUB(BlzFrameGetParent, jass_pushnullhandle(j, "framehandle"))
JASS_FRAME_STUB(BlzFrameSetModel, 0)
JASS_FRAME_STUB(BlzFrameSetSpriteAnimate, 0)
JASS_FRAME_STUB(BlzGetTriggerFrameEvent, jass_pushnullhandle(j, "frameeventtype"))
JASS_FRAME_STUB(BlzGetTriggerPlayerKey, jass_pushnullhandle(j, "oskeytype"))
JASS_FRAME_STUB(BlzGetTriggerPlayerMetaKey, jass_pushinteger(j, 0))
JASS_FRAME_STUB(BlzGetTriggerPlayerIsKeyDown, jass_pushboolean(j, false))
JASS_FRAME_STUB(BlzGetTriggerPlayerMouseButton, jass_pushnullhandle(j, "mousebuttontype"))
/* Non-zero 16:9 fallback dimensions so aspect-ratio math (width / height) never divides by zero. */
JASS_FRAME_STUB(BlzGetLocalClientWidth, jass_pushinteger(j, 1920))
JASS_FRAME_STUB(BlzGetLocalClientHeight, jass_pushinteger(j, 1080))

#endif
