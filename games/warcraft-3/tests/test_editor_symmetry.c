/*
 * test_editor_symmetry.c - the Symmetry tool and the brush size keys (docs/editor/symmetry.md,
 * games/warcraft-3/editor/ed_sym.c, ed_brushsize.c). On the pathing maps of both editions, 9 by 9 vertices around
 * 0, 0, with a start location and a footman of player 0 added in the lower left: Mirror left | right chosen from the
 * Command Palette and a click left of the centre makes the right half the left half's mirror image (vertices,
 * doodads, units, the copies of player 0's owned by the player whose start location they land on) as one edit the
 * Edit menu names with the edition's WESTRING_UNDO_TERRAIN_FLIP, which one Undo takes back whole; ed_symmetry
 * rotate_4 turns the lower left quarter into the other three, each copy of player 0's owned by another player, the
 * map's war3map.w3i players first. [ and ] step the brush size within the palette's sizes.
 */
#include <math.h>
#include <stdlib.h>

#include "test_editor.h"
#include "editor/edp_cmd.h"
#include "games/warcraft-3/common/w3_models.h"
#include "games/warcraft-3/editor/ed_group.h"
#include "games/warcraft-3/editor/ed_sym.h"

#define TY_SIDE 9         // vertices; the pathing map's side, its centre vertex 4 at world 0, 0
#define TY_DOODADS 5      // the pathing map's doodads
#define TY_UNITS 8        // its 6 units and the test's start location and footman
#define TY_NEAR 0.01f     // world units; how far a copy may stand from where the test works out it stands
#define TY_TURN 0.001f    // radians; how far a copy's facing may differ from the one worked out

static struct {
    char tag;            /* the edition's letter in its fixture strings */
    uint32_t ran;        /* ed_symmetry runs given; the ty_done cvar says which finished */
    uint8_t *verts;      /* the vertices before a symmetry */
    dooDoodad_t doodads[TY_DOODADS];
    dooUnit_t units[TY_UNITS];
    float starts[3][2];  /* war3map.w3i players 0, 2 and 4's starts */
} ty;

static dooDoodad_t const *TY_Doodad(uint32_t i) { return &((dooDoodad_t const *)Ed_List(LAYER_DOODADS)->recs)[i]; }
static dooUnit_t const *TY_Unit(uint32_t i) { return &((dooUnit_t const *)Ed_List(LAYER_UNITS)->recs)[i]; }
static uint32_t TY_Count(edLayer_t layer) { return ARRAY_COUNT(Ed_List(layer)->recs); }
static uint8_t const *TY_Vert(uint8_t const *verts, uint32_t x, uint32_t y) { return verts + (y * TY_SIDE + x) * Ed_VertSize(); }
static bool TY_SameVert(uint32_t x, uint32_t y, uint32_t fx, uint32_t fy) {
    return !memcmp(TY_Vert(Ed_Verts(), x, y), TY_Vert(ty.verts, fx, fy), Ed_VertSize());
}
static float TY_Turn(float a, float b) { return fabsf(remainderf(a - b, 2 * (float)M_PI)); }

static void TY_Run(cstring_t cmds) {
    char text[256];
    T_ASSERT(snprintf(text, sizeof(text), "%s\nset ty_done %u\n", cmds, ++ty.ran) < (int)sizeof(text));
    Cbuf_AddText(text);
}
static bool TY_Done(void) { return Cvar_Integer("ty_done", 0) == (int)ty.ran; }

static float *TY_Start(uint32_t player) {
    FOR_LOOP(i, ARRAY_COUNT(ed.doc.w3i->playerList)) if (ed.doc.w3i->playerList[i].number == player) return ed.doc.w3i->playerList[i].start;
    return NULL;
}

/* The doodad or unit of an id standing at x, y; -1 for none. */
static int32_t TY_FindAt(edLayer_t layer, uint32_t id, float x, float y) {
    FOR_LOOP(i, TY_Count(layer)) {
        float const *pos = Ed_Pos(layer, i);
        uint32_t const rid = layer == LAYER_DOODADS ? TY_Doodad(i)->id : TY_Unit(i)->id;
        if (rid == id && fabsf(pos[0] - x) <= TY_NEAR && fabsf(pos[1] - y) <= TY_NEAR) return (int32_t)i;
    }
    return -1;
}

/* The test's own start location and footman of player 0 in the lower left quarter, as two placements. */
static void TY_Setup(void) {
    dooUnit_t start, foot;
    T_ASSERT(W3_CopyRecord(W3F_UNITS, ed.doc.place[LAYER_UNITS], TY_Unit(5), &start));
    T_ASSERT(W3_CopyRecord(W3F_UNITS, ed.doc.place[LAYER_UNITS], TY_Unit(1), &foot));
    T_EQ(start.id, (uint32_t)W3_START_LOCATION);
    start.player = 0, start.pos[0] = -256, start.pos[1] = -192, start.editorId = 300;
    foot.player = 0, foot.pos[0] = -192, foot.pos[1] = -320, foot.angle = 1.57f, foot.editorId = 301;
    T_ASSERT(Ed_Place(LAYER_UNITS, &start) && Ed_Place(LAYER_UNITS, &foot));
}

/* What the map is before a symmetry, to check it against after it and after its Undo. */
static void TY_Keep(void) {
    free(ty.verts);
    ty.verts = TE_Copy();
    T_EQ(TY_Count(LAYER_DOODADS), (uint32_t)TY_DOODADS);
    T_EQ(TY_Count(LAYER_UNITS), (uint32_t)TY_UNITS);
    FOR_LOOP(i, TY_DOODADS) ty.doodads[i] = *TY_Doodad(i);
    FOR_LOOP(i, TY_UNITS) ty.units[i] = *TY_Unit(i);
    FOR_LOOP(i, 3) memcpy(ty.starts[i], TY_Start(i * 2), sizeof(ty.starts[i]));
}

/* The map as TY_Keep found it. */
static void TY_CheckKept(void) {
    T_EQ(TE_Changed(ty.verts), 0u);
    T_EQ(TY_Count(LAYER_DOODADS), (uint32_t)TY_DOODADS);
    T_EQ(TY_Count(LAYER_UNITS), (uint32_t)TY_UNITS);
    FOR_LOOP(i, TY_DOODADS) T_ASSERT(TY_Doodad(i)->id == ty.doodads[i].id && !memcmp(TY_Doodad(i)->pos, ty.doodads[i].pos, sizeof(ty.doodads[i].pos)));
    FOR_LOOP(i, TY_UNITS) T_ASSERT(TY_Unit(i)->id == ty.units[i].id && TY_Unit(i)->player == ty.units[i].player && !memcmp(TY_Unit(i)->pos, ty.units[i].pos, sizeof(ty.units[i].pos)));
    FOR_LOOP(i, 3) T_ASSERT(!memcmp(TY_Start(i * 2), ty.starts[i], sizeof(ty.starts[i])));
    T_ASSERT(TE_RendererHasDoc());
}

/* Mirror left | right from a click at x < 0: every vertex right of the centre column is its mirror's on the left, the
 * doodads and units right of the centre are gone, those left of it have a copy at x' = -x with the facing mirrored (a
 * start location's kept), and
 * the copies of player 0's are player 1's, whose start location the copy of player 0's lands nearest. */
static void TY_CheckMirror(void) {
    edString_t name;
    FOR_LOOP(y, TY_SIDE) FOR_LOOP(x, TY_SIDE) T_ASSERT(TY_SameVert(x, y, x <= 4 ? x : TY_SIDE - 1 - x, y));
    T_EQ(TY_Count(LAYER_DOODADS), 5u); /* XTst on the axis, XBar and XNon kept, and their two copies */
    FOR_LOOP(i, TY_DOODADS) {
        dooDoodad_t const *d = &ty.doodads[i];
        int32_t const kept = TY_FindAt(LAYER_DOODADS, d->id, d->pos[0], d->pos[1]);
        int32_t const copy = TY_FindAt(LAYER_DOODADS, d->id, -d->pos[0], d->pos[1]);
        T_EQ(kept >= 0, d->pos[0] <= 0);
        T_EQ(copy >= 0, d->pos[0] <= 0);
        if (copy >= 0 && d->pos[0] < 0) T_ASSERT(TY_Turn(TY_Doodad((uint32_t)copy)->angle, (float)M_PI - d->angle) < TY_TURN);
    }
    T_EQ(TY_Count(LAYER_UNITS), 12u); /* the six left of the centre and a copy of each */
    FOR_LOOP(i, TY_UNITS) {
        dooUnit_t const *u = &ty.units[i];
        int32_t const copy = TY_FindAt(LAYER_UNITS, u->id, -u->pos[0], u->pos[1]);
        T_EQ(TY_FindAt(LAYER_UNITS, u->id, u->pos[0], u->pos[1]) >= 0, u->pos[0] < 0);
        T_EQ(copy >= 0, u->pos[0] < 0);
        if (copy < 0) continue;
        T_EQ(TY_Unit((uint32_t)copy)->player, u->player == 0 ? 1u : u->player);
        bool const kept = u->id == (uint32_t)W3_START_LOCATION; /* faces BuildingAngle in every copy */
        T_ASSERT(TY_Turn(TY_Unit((uint32_t)copy)->angle, kept ? u->angle : (float)M_PI - u->angle) < TY_TURN);
    }
    T_ASSERT(Ed_CanUndo() && Ed_GroupNamed(Ed_UndoCmd(), &name) && name == S_UNDO_TERRAIN_FLIP);
    char want[64];
    T_STREQ(Ed_Text(S_UNDO_TERRAIN_FLIP), TE_Tagged("Gelände spiegeln-#", ty.tag, want, sizeof(want)));
    T_ASSERT(TE_RendererHasDoc());
}

/* A point turned by quarter turns k about the centre, counter-clockwise. */
static void TY_Turned(float const in[2], uint32_t k, float out[2]) {
    out[0] = in[0], out[1] = in[1];
    FOR_LOOP(i, k) {
        float const x = out[0];
        out[0] = -out[1], out[1] = x;
    }
}

/* rotate_4 from the lower left quarter (x < 0, y <= 0): every vertex there is also at its three quarter turns, XBar is
 * there four times turned with its facing, the rest is gone; the start location and footman of player 0 have copies
 * of players 1 (whose start location the first lands nearest), then 2 and 4 (war3map.w3i's free players), each with
 * its start where its start location is. */
static void TY_CheckRotate(void) {
    static uint32_t const owners[4] = { 0, 1, 2, 4 };
    edString_t name;
    FOR_LOOP(y, TY_SIDE) FOR_LOOP(x, TY_SIDE) {
        if (!(x < 4 && y <= 4)) continue;
        float const at[2] = { (float)x - 4, (float)y - 4 };
        FOR_LOOP(k, 4) {
            float to[2];
            TY_Turned(at, k, to);
            T_ASSERT(TY_SameVert((uint32_t)lroundf(to[0] + 4), (uint32_t)lroundf(to[1] + 4), x, y));
        }
    }
    T_ASSERT(TY_SameVert(4, 4, 4, 4));
    T_EQ(TY_Count(LAYER_DOODADS), 4u);
    FOR_LOOP(k, 4) {
        float to[2];
        TY_Turned(ty.doodads[2].pos, k, to);
        int32_t const d = TY_FindAt(LAYER_DOODADS, ty.doodads[2].id, to[0], to[1]);
        T_ASSERT(d >= 0);
        if (d >= 0) T_ASSERT(TY_Turn(TY_Doodad((uint32_t)d)->angle, ty.doodads[2].angle + k * (float)M_PI / 2) < TY_TURN);
    }
    T_EQ(TY_Count(LAYER_UNITS), 8u);
    for (uint32_t i = 6; i < TY_UNITS; i++) FOR_LOOP(k, 4) {
        float to[2];
        TY_Turned(ty.units[i].pos, k, to);
        int32_t const u = TY_FindAt(LAYER_UNITS, ty.units[i].id, to[0], to[1]);
        T_ASSERT(u >= 0);
        if (u < 0) continue;
        T_EQ(TY_Unit((uint32_t)u)->player, owners[k]);
        float const turn = ty.units[i].id == (uint32_t)W3_START_LOCATION ? 0 : k * (float)M_PI / 2; /* kept */
        T_ASSERT(TY_Turn(TY_Unit((uint32_t)u)->angle, ty.units[i].angle + turn) < TY_TURN);
        if (i == 6 && k > 1) T_ASSERT(fabsf(TY_Start(owners[k])[0] - to[0]) <= TY_NEAR && fabsf(TY_Start(owners[k])[1] - to[1]) <= TY_NEAR);
    }
    T_ASSERT(Ed_CanUndo() && Ed_GroupNamed(Ed_UndoCmd(), &name) && name == S_UNDO_TERRAIN_ROTATE);
}

static void TY_Step(void) {
    edPalette_t const *sizes = &ed.pal[PAL_SIZE_CIRCLE + ed.brush.shape];
    if (!ed.doc.open || !TY_Done()) return;
    switch (te.stage) {
    case 0:
        TY_Setup(), TY_Keep();
        T_ASSERT(Edp_CmdRun("sym.mirror_x"));
        te.stage++;
        break;
    case 1: { /* armed: the pointer over the left half tints it */
        struct nk_vec2 p = { 0, 0 };
        T_ASSERT(Ed_SymArmed());
        T_ASSERT(Ed_Project(-300, 100, 0, &p));
        TE_Move(p.x, p.y), te.stage++;
        break;
    }
    case 2: /* a click there picks the left half */
        T_ASSERT(te.fills > 0);
        TE_Down(te.mx, te.my), te.release = true, te.stage++;
        break;
    case 3:
        T_ASSERT(!Ed_SymArmed()); /* one symmetry per choice */
        TY_CheckMirror();
        TE_Key(SDLK_z, KMOD_LCTRL), te.stage++;
        break;
    case 4: /* one Undo: the map as it was */
        TY_CheckKept();
        TY_Run("ed_symmetry rotate_4 -300 -300"), te.stage++;
        break;
    case 5:
        TY_CheckRotate();
        TY_Run("ed_undo"), te.stage++;
        break;
    case 6:
        TY_CheckKept();
        T_ASSERT(sizes->count > 2);
        ed.brush.size = 0;
        TE_Key(SDLK_LEFTBRACKET, 0), te.stage++;
        break;
    case 7: /* [ stops at the smallest size, ] steps up */
        T_EQ(ed.brush.size, 0u);
        TE_Key(SDLK_RIGHTBRACKET, 0), te.stage++;
        break;
    case 8:
        T_EQ(ed.brush.size, 1u);
        ed.brush.size = sizes->count - 1;
        TE_Key(SDLK_RIGHTBRACKET, 0), te.stage++;
        break;
    case 9: /* ] stops at the largest, [ steps down */
        T_EQ(ed.brush.size, sizes->count - 1);
        TE_Key(SDLK_LEFTBRACKET, 0), te.stage++;
        break;
    case 10:
        T_EQ(ed.brush.size, sizes->count - 2);
        TY_Run("ed_undo 2"), te.stage++; /* the test's two placements: the map closes as it opened */
        break;
    case 11:
        T_EQ(ed.doc.done, 0u);
        TE_Close(), te.stage++;
        break;
    }
}

TEST(editor_symmetry, mirror_and_rotate_the_map_as_one_edit_and_step_the_brush_size) {
    static struct { cstring_t expansion, map; char tag; } const editions[] = {
        { "0", TE_PATHING, 'R' },
        { "1", TE_PATHING_TFT, 'X' },
    };
    FOR_LOOP(e, sizeof(editions) / sizeof(*editions)) {
        memset(&ty, 0, sizeof(ty));
        ty.tag = editions[e].tag;
        TE_Begin(TY_Step);
        Cvar_Set("fs_expansion", editions[e].expansion);
        Cvar_Set("ty_done", "0");
        TE_Run(editions[e].map);
        T_EQ(te.stage, 12u);
        free(ty.verts);
        ty.verts = NULL;
    }
    Cvar_Set("fs_expansion", "0");
}
