/*
 * ed_ai_atmos.c - a map's atmosphere for the AI bridge (ed_ai.h, docs/editor/ai-atmosphere.md): ed_atmosphere sets
 * what Map Properties' Options page sets in The Frozen Throne's format, the terrain fog, the global weather, the light
 * and sound environments and the water tint (ed_props.c's Ed_Fog and Ed_Environments), one at a time. Each is one
 * undoable edit of the dialogs' kind (CMD_PROPS through Ed_WorkOpen and Ed_WorkOK), so war3map.j's config and main
 * (SetTerrainFogEx, AddWeatherEffect, SetDayNightModels, NewSoundEnvironment, SetWaterBaseColor) follow.
 */
#include "ed_ai.h"
#include "ed_props.h"
#include "games/warcraft-3/common/w3_props.h"

#define ED_AI_ATMOS_FORMAT 25 // war3map.w3i format; the first with fog, weather, environments and water tint

/* ed_atmosphere fog's styles, war3map.w3i's fogStyle 0 to 2 (SetTerrainFogEx's style). */
static cstring_t const ed_ai_fogs[] = { "linear", "exp", "exp2" };

/* "off", or the bytes of a colour given as r g b [a] (0 to 255; a 255 when left out) into BGRA, war3map.w3i's order. */
static bool Ed_AIColor(uint32_t from, uint8_t bgra[4]) {
    int32_t c[4] = { 0, 0, 0, 255 };
    uint32_t const argc = (uint32_t)ed.ei.Argc();
    if (argc != from + 3 && argc != from + 4) return false;
    for (uint32_t i = 0; from + i < argc; i++)
        if (!Ed_AIInt(ed.ei.Argv(from + i), &c[i]) || c[i] < 0 || c[i] > 255) return false;
    bgra[0] = (uint8_t)c[2], bgra[1] = (uint8_t)c[1], bgra[2] = (uint8_t)c[0], bgra[3] = (uint8_t)c[3];
    return true;
}

/* The five settings as they stand, one line. */
static void Ed_AIAtmosReply(w3iFile_t const *w) {
    char fog[128] = "off", water[32] = "off", sky[5] = "off", light[4] = "off";
    if (w->flags & W3I_TERRAIN_FOG)
        snprintf(fog, sizeof(fog), "%s,%g,%g,%g,%u,%u,%u", w->fogStyle < 3 ? ed_ai_fogs[w->fogStyle] : "?", w->fogStart,
                 w->fogEnd, w->fogDense, w->fogColor[2], w->fogColor[1], w->fogColor[0]);
    if (w->flags & W3I_WATER_TINT)
        snprintf(water, sizeof(water), "%u,%u,%u,%u", w->water[2], w->water[1], w->water[0], w->water[3]);
    if (w->weather) Ed_AIIdStr(w->weather, sky);
    if (w->light) snprintf(light, sizeof(light), "%c", w->light);
    Ed_Reply("atmosphere fog=%s weather=%s light=%s sound=%s water=%s", fog, sky, light,
             w->soundEnv && *w->soundEnv ? w->soundEnv : "off", water);
}

/* fog off | fog <linear|exp|exp2> <z start> <z end> <density> <r> <g> <b> */
static bool Ed_AIFog(w3iFile_t *w) {
    int32_t style = -1;
    float n[3];
    if (ed.ei.Argc() == 3 && !strcasecmp(ed.ei.Argv(2), "off")) return w->flags &= ~W3I_TERRAIN_FOG, true;
    FOR_LOOP(i, 3) if (!strcasecmp(ed.ei.Argv(2), ed_ai_fogs[i])) style = (int32_t)i;
    if (style < 0 || ed.ei.Argc() != 9) return false;
    FOR_LOOP(i, 3) if (!Ed_AIFloat(ed.ei.Argv(3 + i), &n[i]) || n[i] < 0) return false;
    if (n[1] <= n[0] || !Ed_AIColor(6, w->fogColor)) return false;
    w->flags |= W3I_TERRAIN_FOG, w->fogStyle = (uint32_t)style, w->fogStart = n[0], w->fogEnd = n[1], w->fogDense = n[2];
    return true;
}

/* weather <Weather.slk effectID|off>, light <[TileSets] letter|off>, sound <EnvironmentSounds.slk type|off>,
 * water <r g b [a]|off>: false for an argument the data does not offer. */
static bool Ed_AISetting(w3iFile_t *w, cstring_t what, cstring_t arg) {
    bool const off = !strcasecmp(arg, "off");
    uint32_t id;
    if (!strcasecmp(what, "weather")) {
        if (off) return w->weather = 0, true;
        if (!Ed_AIId(arg, &id)) return false;
        FOR_LOOP(i, edp.num_weather) if (edp.weather[i].value == id) return w->weather = id, true;
    } else if (!strcasecmp(what, "light")) {
        if (off) return w->light = 0, true;
        FOR_LOOP(i, ed.num_tilesets) if (arg[1] == '\0' && toupper(arg[0]) == ed.tilesets[i].id) return w->light = ed.tilesets[i].id, true;
    } else if (!strcasecmp(what, "sound")) {
        if (off) return Ed_SetString(&w->soundEnv, ""), true;
        FOR_LOOP(i, edp.num_sounds) if (!strcasecmp(edp.sounds[i].id, arg)) return Ed_SetString(&w->soundEnv, edp.sounds[i].id), true;
    } else if (!strcasecmp(what, "water")) {
        if (off) return w->flags &= ~W3I_WATER_TINT, ed.ei.Argc() == 3;
        return Ed_AIColor(2, w->water) && (w->flags |= W3I_WATER_TINT, true);
    }
    return false;
}

/* ed_atmosphere [fog ...|weather ...|light ...|sound ...|water ...]: one setting, as Map Properties' OK makes it.
 * Without arguments: the five as they are. */
static void Ed_Atmosphere_f(void) {
    edCopies_t work;
    if (!Ed_AINeedMap("ed_atmosphere")) return;
    if (!ed.doc.w3i) return Ed_ReplyError("ed_atmosphere: %s keeps war3map.w3i as read", ed.doc.path);
    if (ed.ei.Argc() == 1) return Ed_AIAtmosReply(ed.doc.w3i);
    if (ed.doc.w3i->format < ED_AI_ATMOS_FORMAT)
        return Ed_ReplyError("ed_atmosphere: %s is in Reign of Chaos' format %u, which has no atmosphere settings", ed.doc.path, ed.doc.w3i->format);
    if (ed.ei.Argc() < 3) return Ed_ReplyError("usage: ed_atmosphere [fog <off|linear|exp|exp2 zstart zend density r g b>|weather <id|off>|light <tileset|off>|sound <type|off>|water <r g b [a]|off>]");
    if (!Ed_WorkOpen(&work)) return Ed_ReplyError("ed_atmosphere: %s", ed.status);
    bool const ok = !strcasecmp(ed.ei.Argv(1), "fog") ? Ed_AIFog(work.w3i) : Ed_AISetting(work.w3i, ed.ei.Argv(1), ed.ei.Argv(2));
    if (!ok) return Ed_WorkClose(&work), Ed_ReplyError("ed_atmosphere: %s %s is not a setting this map's data offers", ed.ei.Argv(1), ed.ei.Argv(2));
    if (!Ed_WorkOK(&work, S_MAPPROPS)) return Ed_WorkClose(&work), Ed_ReplyError("ed_atmosphere: %s", ed.status);
    Ed_AIAtmosReply(ed.doc.w3i);
}

void Ed_AIAtmosInit(void) { ed.ei.AddCommand("ed_atmosphere", Ed_Atmosphere_f); }
void Ed_AIAtmosShutdown(void) { ed.ei.RemoveCommand("ed_atmosphere"); }
