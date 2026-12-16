/* The editor's world lighting follows Map Properties without a running game. Exercise a map with no DNC row,
 * the edition's default light, a different light environment and undo through the host's real frame loop. */
#include "test_editor.h"

static bool tel_tft;

/* Fixture model names differ between archives. A second frame must reuse both handles. */
static void TEL_Daylight(void) {
    char name[MAX_PATHLEN], tag = tel_tft ? 'X' : 'R';
    cstring_t terrain = "Environment\\DNC\\DNCLordaeron\\DNCLordaeronTerrain\\DNCLordaeronTerrain-#.mdl";
    cstring_t unit = "Environment\\DNC\\DNCLordaeron\\DNCLordaeronUnit\\DNCLordaeronUnit-#.mdl";
    T_STREQ(TE_ModelName(ed.view.terrainLightModel), TE_Tagged(terrain, tag, name, sizeof(name)));
    T_STREQ(TE_ModelName(ed.view.entityLightModel), TE_Tagged(unit, tag, name, sizeof(name)));
    T_EQ(ed.view.environmentPhase, 0.5f);
    T_EQ(ed.view.camerastate[0].origin.x, ed.view.target.x);
    T_EQ(ed.view.camerastate[0].origin.y, ed.view.target.y);
}

static void TEL_Step(void) {
    if (!ed.doc.open) return;
    switch (te.stage) {
    case 0: {
        if (!te.num_ents) return;
        /* Pathing's map info selects Y, which neither fixture defines. Only TFT has the named shadow. */
        T_NULL(ed.view.terrainLightModel);
        T_NULL(ed.view.entityLightModel);
        renderEntity_t const *bridge = TE_Entity(LAYER_DOODADS, 1), *wall = TE_Entity(LAYER_DOODADS, 0);
        texture_t *shade = tel_tft ? re.LoadTexture("ReplaceableTextures\\Shadows\\TestShadeX.blp") : NULL;
        T_ASSERT(bridge && bridge->shadow == shade);
        T_ASSERT(bridge && bridge->tint_valid == tel_tft);
        T_ASSERT(wall && !wall->shadow); /* a baked doodad */
        T_ASSERT(TE_Entity(LAYER_UNITS, 4) && TE_Entity(LAYER_UNITS, 4)->frame == TE_STAND);
        Cbuf_AddText("ed_newmap 32 32 L 2\ned_camera 200 300 1800\n");
        break;
    }
    case 1:
        TEL_Daylight();
        T_EQ(ed.view.target.x, 200);
        break;
    case 2:
        TEL_Daylight();
        FOR_LOOP(i, te.num_models) if (strstr(te.models[i], "Environment\\DNC\\")) T_EQ(te.loads[i], 1u);
        if (tel_tft) Cbuf_AddText("ed_atmosphere light N\n");
        else TE_Close();
        break;
    case 3:
        T_STREQ(TE_ModelName(ed.view.terrainLightModel), "Environment\\DNC\\TestTerrain-N.mdl");
        T_STREQ(TE_ModelName(ed.view.entityLightModel), "Environment\\DNC\\TestUnit-N.mdl");
        Cbuf_AddText("ed_undo\n");
        break;
    case 4:
        TEL_Daylight();
        TE_Close();
        break;
    }
    te.stage++;
}

TEST(editor_lighting, placements_and_environment_follow_the_map) {
    FOR_LOOP(i, 2) {
        tel_tft = i;
        TE_Begin(TEL_Step);
        Cvar_Set("fs_expansion", tel_tft ? "1" : "0");
        TE_Run(tel_tft ? TE_PATHING_TFT : TE_PATHING);
        T_EQ(te.stage, tel_tft ? 5u : 3u);
        FOR_LOOP(j, te.num_models) T_EQ(te.refs[j], 0u);
    }
    Cvar_Set("fs_expansion", "0");
}
