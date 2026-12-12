/*
 * test_editor_ai_atmosphere.c - ed_atmosphere (games/warcraft-3/editor/ed_ai_atmos.c, docs/editor/ai-atmosphere.md):
 * the terrain fog, the global weather, the light and sound environments and the water tint of Map Properties' Options
 * page, set one per command as undoable edits, with war3map.j's config and main following. The fixture's Weather.slk,
 * EnvironmentSounds.slk and [TileSets] hold rows no retail file has (RLlr, Dungeon, N), so the choices come from the
 * data. A map in Reign of Chaos' format has no such fields and is refused. The commands run from the command buffer
 * in the host's real loop, as a bridge request's lines do.
 */
#include <stdio.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/common/w3_props.h"

static struct { cstring_t expansion, map; bool tft; } const ta_editions[] = {
    { "0", TE_PATHING, false },
    { "1", TE_PATHING_TFT, true },
};

static uint32_t ta_ran, ta_edition, ta_done;

static void TA_Run(cstring_t cmds) {
    char text[512];
    T_ASSERT(snprintf(text, sizeof(text), "%s\nset ta_done %u\n", cmds, ++ta_ran) < (int)sizeof(text));
    Cbuf_AddText(text);
    te.stage++;
}

#define TA_SAVED "Maps\\AI\\Atmosphere.w3x" /* the TFT run's map, saved so its war3map.j is generated */

static char ta_script[1 << 20]; /* the saved map's war3map.j, terminated */

/* The saved map's war3map.j, read back through the game's codecs. */
static void TA_ReadScript(void) {
    uint32_t size = 0;
    uint8_t *saved = TE_ReadSaved(TA_SAVED, &size);
    w3MapDoc_t doc;
    char err[160] = "";
    ta_script[0] = '\0';
    T_ASSERT(saved && W3Map_Open(&doc, saved, size, err, sizeof(err)));
    if (!saved) return;
    W3Map_Decode(&doc);
    w3MapFile_t const *f = W3Map_Find(&doc, "war3map.j");
    blobFile_t const *b = f ? f->data : NULL;
    T_ASSERT(b && ARRAY_COUNT(b->bytes) < sizeof(ta_script));
    if (b && ARRAY_COUNT(b->bytes) < sizeof(ta_script))
        memcpy(ta_script, b->bytes, ARRAY_COUNT(b->bytes)), ta_script[ARRAY_COUNT(b->bytes)] = '\0';
    W3Map_Free(&doc);
    free(saved);
}

static void TA_Step(void) {
    w3iFile_t const *w = ed.doc.w3i;
    if (Cvar_Integer("ta_done", 0) != (int)ta_ran || !ed.doc.open) return;
    if (!ta_editions[ta_edition].tft) {
        /* Reign of Chaos' format: refused, nothing changes */
        if (te.stage == 0) return ta_done = ed.doc.done, TA_Run("ed_atmosphere fog exp2 100 3000 0.5 40 90 60");
        T_EQ(ed.doc.done, ta_done);
        T_ASSERT(!(w->flags & W3I_TERRAIN_FOG));
        return TE_Close(), (void)(te.stage = 4);
    }
    switch (te.stage) {
    case 0: /* a new map: its war3map.j is in World Editor's form, which the fixture's stub script is not */
        TA_Run("ed_newmap 32 32 L 2");
        break;
    case 1:
        T_ASSERT(w && w->format >= 25);
        ta_done = ed.doc.done;
        TA_Run("ed_atmosphere fog exp2 100 3000 0.5 40 90 60\ned_atmosphere weather RLlr\ned_atmosphere light N\n"
               "ed_atmosphere sound Dungeon\ned_atmosphere water 20 120 90 200");
        break;
    case 2:
        T_EQ(ed.doc.done, ta_done + 5);
        T_ASSERT(w->flags & W3I_TERRAIN_FOG);
        T_EQ(w->fogStyle, 2u);
        T_EQ(w->fogStart, 100.0f);
        T_EQ(w->fogEnd, 3000.0f);
        T_EQ(w->fogDense, 0.5f);
        T_EQ(w->fogColor[2], 40u);
        T_EQ(w->fogColor[1], 90u);
        T_EQ(w->fogColor[0], 60u); /* BGRA */
        T_EQ(w->weather, MAKEFOURCC('R', 'L', 'l', 'r'));
        T_EQ(w->light, (uint8_t)'N');
        T_STREQ(w->soundEnv, "Dungeon");
        T_ASSERT(w->flags & W3I_WATER_TINT);
        T_EQ(w->water[2], 20u);
        T_EQ(w->water[1], 120u);
        T_EQ(w->water[0], 90u);
        T_EQ(w->water[3], 200u);
        /* what the data does not offer, and bad numbers, change nothing */
        TA_Run("ed_atmosphere weather XXXX\ned_atmosphere light Q\ned_atmosphere sound Cave\n"
               "ed_atmosphere fog exp2 3000 100 0.5 0 0 0\ned_atmosphere water 300 0 0\ned_atmosphere haze on");
        break;
    case 3:
        T_EQ(ed.doc.done, ta_done + 5);
        T_EQ(w->weather, MAKEFOURCC('R', 'L', 'l', 'r'));
        TA_Run("ed_saveas " TA_SAVED);
        break;
    case 4: /* the saved script's config and main set them */
        TA_ReadScript();
        T_ASSERT(strstr(ta_script, "call SetTerrainFogEx( 2, 100.0, 3000.0, 0.500, 0.157, 0.353, 0.235 )"));
        T_ASSERT(strstr(ta_script, "call SetWaterBaseColor( 20, 120, 90, 200 )"));
        T_ASSERT(strstr(ta_script, "'RLlr'"));
        T_ASSERT(strstr(ta_script, "call NewSoundEnvironment( \"Dungeon\" )"));
        TA_Run("ed_atmosphere fog off\ned_atmosphere weather off\ned_atmosphere light off\ned_atmosphere sound off\n"
               "ed_atmosphere water off");
        break;
    case 5:
        T_ASSERT(!(w->flags & (W3I_TERRAIN_FOG | W3I_WATER_TINT)));
        T_EQ(w->weather, 0u);
        T_EQ(w->light, 0u);
        T_STREQ(w->soundEnv, "");
        TA_Run("ed_undo 5");
        break;
    case 6: /* the map as saved, so it closes without asking to save */
        T_EQ(w->weather, MAKEFOURCC('R', 'L', 'l', 'r'));
        TE_Close(), te.stage++;
        break;
    }
}

TEST(editor_ai_atmosphere, ed_atmosphere_sets_fog_weather_light_sound_and_water_undoably) {
    FOR_LOOP(e, sizeof(ta_editions) / sizeof(*ta_editions)) {
        ta_edition = e, ta_ran = 0;
        TE_Begin(TA_Step);
        Cvar_Set("fs_expansion", ta_editions[e].expansion);
        Cvar_Set("ta_done", "0");
        TE_Run(ta_editions[e].map);
        T_EQ(te.stage, ta_editions[e].tft ? 7u : 4u);
        if (ta_editions[e].tft) TE_RemoveSaved(TA_SAVED);
    }
    Cvar_Set("fs_expansion", "0");
}
