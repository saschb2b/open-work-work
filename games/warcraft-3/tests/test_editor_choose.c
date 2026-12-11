/*
 * test_editor_choose.c - a script chooses a palette's object by its id and places it with a facing
 * (docs/editor/choose-by-id.md): ed_choose id [owner] (games/warcraft-3/editor/ed_choose.c) leaves the Unit or Doodad
 * palette as a click on that entry would, and ed_place x y facing (ed_control.c) gives the placement its facing in the
 * same edit. Driven by command files through com_cmdfile as test_editor_place.c's, on the pathing maps with
 * test_editor_units.c's and test_editor_doodads.c's fixture tables: hXft a unit, HXhe a hero, hXca a campaign unit,
 * nXcr a creep, hXbl a building on XOdd.tga's 2 by 6 cells, iXch and iXpm items of two classes, h001 the maps' custom
 * unit of hXft, hXtf The Frozen Throne's; XNon (category K) and XFix (Q, fixedRot 90, TFT 180) doodads, XRoc one of
 * another tileset. The maps' players are 0, 2 and 4, their neutrals 12 and 24 on.
 */
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_control.h"
#include "games/warcraft-3/editor/ed_unit.h"

#define TC_SCRIPT 1024 // bytes; one stage's script, its lines and the te_done line after them
#define TC_UNITS 5     // units the stages place: hXft, HXhe, nXcr, h001 and hXbl
#define TC_DOODADS 2   // doodads the stages place: XNon and XFix
#define TC_STAGES 17   // the stage the last script leaves

/* An edition's pathing map, the letter its fixture strings end in, its first neutral and where Save As puts it. */
static struct {
    cstring_t expansion, map, saved;
    char letter;
    uint32_t neutral;
} const tc_editions[] = {
    { "0", TE_PATHING, "Maps\\Scripted\\Choose.w3m", 'R', 12 },
    { "1", TE_PATHING_TFT, "Maps\\Scripted\\Choose.w3x", 'X', 24 },
};

/* What the scripts place, in order: the id, its owner, the point and the facing in degrees as the script writes it
 * (TC_ANY: none given, World Editor's random one). No point is on a grid; the building goes on its own. */
#define TC_ANY 1000.0f // degrees; no facing in the script
static struct {
    cstring_t id;
    uint32_t player;
    float at[2], facing;
} const tc_units[TC_UNITS] = {
    { "hXft", 0, { 100.5f, -37.25f }, 270 },
    { "HXhe", 4, { -50, 50 }, -90.5f },
    { "nXcr", 0 /* the edition's Neutral Hostile */, { 100, -100 }, TC_ANY },
    { "h001", 0, { 64.25f, -200 }, 90 },
    { "hXbl", 0, { -250, -300 }, 0 },
}, tc_doodads[TC_DOODADS] = {
    { "XNon", 0, { -100.25f, 50.5f }, 123.5f },
    { "XFix", 0, { -200, 150 }, 45 },
};

static struct {
    uint32_t edition, units, doodads; /* the map's counts before placing */
    dooUnit_t placed[TC_UNITS];
    dooDoodad_t dropped[TC_DOODADS];
    PATHSTR cmdfile;
} tc;

/* A fixture string with the edition's letter for each '?'. */
static cstring_t TC_S(cstring_t text) {
    static char buf[4][ED_MAX_STRING];
    static uint32_t n;
    char *s = buf[n++ & 3];
    snprintf(s, sizeof(buf[0]), "%s", text);
    for (char *q = s; (q = strchr(q, '?')) != NULL;) *q = tc_editions[tc.edition].letter;
    return s;
}

/* A command file into place as Com_RunCommandFile asks: written under another name and renamed. */
static void TC_CommandFile(cstring_t text) {
    PATHSTR tmp;
    T_ASSERT(snprintf(tmp, sizeof(tmp), "%s.tmp", tc.cmdfile) < (int)sizeof(tmp));
    FILE *f = fopen(tmp, "wb");
    T_NOT_NULL(f);
    if (!f) return;
    T_EQ(fwrite(text, 1, strlen(text), f), strlen(text));
    fclose(f);
    T_EQ(rename(tmp, tc.cmdfile), 0);
}

/* The next stage's script: its lines, then te_done set to the stage it finishes. */
static void TC_Script(cstring_t fmt, ...) {
    char text[TC_SCRIPT];
    va_list args;
    va_start(args, fmt);
    int const n = vsnprintf(text, sizeof(text), fmt, args);
    va_end(args);
    T_ASSERT(n > 0 && n < (int)sizeof(text) - 32);
    snprintf(text + n, sizeof(text) - (size_t)n, "\nset te_done %u\n", ++te.stage);
    TC_CommandFile(text);
}

static uint32_t TC_Units(void) { return ARRAY_COUNT(Ed_List(LAYER_UNITS)->recs); }
static uint32_t TC_Doodads(void) { return ARRAY_COUNT(Ed_List(LAYER_DOODADS)->recs); }
static uint32_t TC_Hostile(void) { return tc_editions[tc.edition].neutral; }
static uint32_t TC_Chosen(void) { return edu.object >= 0 ? edu.objects[edu.object].b.value : 0; }
static uint32_t TC_Dropping(void) { return edd.object >= 0 ? edd.objects[edd.object].row->id : 0; }
static edUnitObj_t const *TC_Obj(cstring_t id) {
    FOR_EACH_ARRAY(edUnitObj_t, o, edu.objects) if (o->b.value == FS_SLKKey(id)) return o;
    return NULL;
}

/* The script's line that places unit i of tc_units: ed_place with its point, and its facing where it has one. */
static cstring_t TC_Place(float const at[2], float facing) {
    static char line[96];
    if (facing == TC_ANY) snprintf(line, sizeof(line), "ed_place %g %g", at[0], at[1]);
    else snprintf(line, sizeof(line), "ed_place %g %g %g", at[0], at[1], facing);
    return line;
}

/* The last placed unit is tc_units' i: one more than before, of its id and owner, at exactly its point unless a
 * pathing texture put it on a grid, facing exactly the script's degrees as the files keep them; one edit. */
static void TC_Placed(uint32_t i) {
    T_EQ(TC_Units(), tc.units + i + 1);
    if (TC_Units() != tc.units + i + 1) return;
    dooUnit_t const *u = &((dooUnit_t const *)Ed_List(LAYER_UNITS)->recs)[tc.units + i];
    w3UnitSite_t site = { .w3e = ed.doc.w3e };
    float on[2] = { tc_units[i].at[0], tc_units[i].at[1] };
    T_EQ(u->id, FS_SLKKey(tc_units[i].id));
    T_EQ(u->player, i == 2 ? TC_Hostile() : tc_units[i].player);
    T_ASSERT(W3_UnitSiteOf(&edu.tables, i == 3 ? FS_SLKKey("hXft") : u->id, &site));
    if (site.foot) W3_PutOnGrid(ed.doc.w3e, site.foot, u->angle, on);
    T_ASSERT(u->pos[0] == on[0] && u->pos[1] == on[1] && u->pos[2] == W3_GroundZ(ed.doc.w3e, NULL, u->pos));
    if (tc_units[i].facing == TC_ANY) T_ASSERT(u->angle >= 0 && u->angle < 2 * (float)M_PI);
    else T_ASSERT(u->angle == W3_Radians(tc_units[i].facing));
    T_EQ(ed.doc.count, i + 1);
    tc.placed[i] = *u;
}

/* The same for doodad i of tc_doodads, after the units. */
static void TC_Dropped(uint32_t i) {
    T_EQ(TC_Doodads(), tc.doodads + i + 1);
    if (TC_Doodads() != tc.doodads + i + 1) return;
    dooDoodad_t const *d = &((dooDoodad_t const *)Ed_List(LAYER_DOODADS)->recs)[tc.doodads + i];
    T_EQ(d->id, FS_SLKKey(tc_doodads[i].id));
    T_ASSERT(d->angle == W3_Radians(tc_doodads[i].facing));
    T_EQ(ed.doc.count, TC_UNITS + i + 1);
    tc.dropped[i] = *d;
}

/* The saved map's war3mapUnits.doo and war3map.doo, read by the game's readers, hold each placement's facing and
 * position bit for bit: 270 degrees as the float of 1.5 pi, -90.5 as 269.5's. */
static void TC_CheckSaved(void) {
    uint32_t size = 0;
    uint8_t *saved = TE_ReadSaved(tc_editions[tc.edition].saved, &size);
    w3MapDoc_t doc;
    char err[160] = "";
    T_ASSERT(saved && W3Map_Open(&doc, saved, size, err, sizeof(err)));
    if (!saved) return;
    W3Map_Decode(&doc);
    w3MapFile_t const *uf = W3Map_Find(&doc, "war3mapUnits.doo"), *df = W3Map_Find(&doc, "war3map.doo");
    unitsFile_t const *units = uf ? uf->data : NULL;
    dooFile_t const *doo = df ? df->data : NULL;
    T_ASSERT(units && ARRAY_COUNT(units->units) == tc.units + TC_UNITS);
    FOR_LOOP(i, units && ARRAY_COUNT(units->units) == tc.units + TC_UNITS ? TC_UNITS : 0) {
        dooUnit_t const *u = &units->units[tc.units + i];
        T_ASSERT(u->id == tc.placed[i].id && !memcmp(u->pos, tc.placed[i].pos, sizeof(u->pos)));
        T_ASSERT(!memcmp(&u->angle, &tc.placed[i].angle, sizeof(u->angle)));
        if (tc_units[i].facing != TC_ANY) T_ASSERT(u->angle == W3_Radians(tc_units[i].facing));
    }
    if (units && ARRAY_COUNT(units->units) == tc.units + TC_UNITS) {
        T_ASSERT(units->units[tc.units].angle == (float)(1.5 * M_PI));
        T_ASSERT(units->units[tc.units + 1].angle == (float)DEG2RAD(269.5));
        T_ASSERT(units->units[tc.units + 4].angle == 0);
    }
    T_ASSERT(doo && ARRAY_COUNT(doo->doodads) == tc.doodads + TC_DOODADS);
    FOR_LOOP(i, doo && ARRAY_COUNT(doo->doodads) == tc.doodads + TC_DOODADS ? TC_DOODADS : 0) {
        dooDoodad_t const *d = &doo->doodads[tc.doodads + i];
        T_ASSERT(d->id == tc.dropped[i].id && !memcmp(d->pos, tc.dropped[i].pos, sizeof(d->pos)));
        T_ASSERT(d->angle == (float)DEG2RAD(tc_doodads[i].facing));
    }
    W3Map_Free(&doc);
    free(saved);
}

/* The stages up to the items: what ed_choose refuses, then units chosen by id for an owner and placed with a facing. */
static void TC_StepUnits(cstring_t state) {
    float x, y;
    switch (te.stage) {
    case 0:
        if (!ed.doc.open) break;
        tc.units = TC_Units(), tc.doodads = TC_Doodads();
        /* no id, three letters, an id no table has, an owner the map lacks and one that is no number, a start
         * location for a neutral, a doodad with an owner, a doodad of another tileset, a unit hidden in the editor,
         * a facing that is no number: each an error line, nothing chosen and nothing placed. */
        TC_Script("ed_choose\ned_choose hXf\ned_choose zzzz\ned_choose hXft 7\ned_choose hXft x\ned_choose sloc %u\n"
                  "ed_choose XNon 0\ned_choose XRoc\ned_choose nXhd\ned_place 0 0 x\ned_state", TC_Hostile());
        break;
    case 1:
        T_ASSERT(edd.palette == PALETTE_TERRAIN && edu.object < 0 && edd.object < 0 && !edu.owner);
        T_ASSERT(strstr(state, " palette=terrain ") && strstr(state, " object=none ") && ed.doc.count == 0);
        ed.brush.tool = BRUSH_RAISE; /* a brush in hand: choosing puts it down, as a click in the palette does */
        TC_Script("ed_choose hXtf\ned_state"); /* The Frozen Throne's: no Reign of Chaos map's palette lists it */
        break;
    case 2:
        if (!tc.edition) T_ASSERT(edd.palette == PALETTE_TERRAIN && edu.object < 0 && ed.brush.tool == BRUSH_RAISE);
        else T_ASSERT(strstr(state, " palette=units brush=none ") && strstr(state, " object=hXtf owner=0 "));
        TC_Script("ed_choose hXft\ned_state\n%s", TC_Place(tc_units[0].at, tc_units[0].facing));
        break;
    case 3:
        TC_Placed(0);
        T_ASSERT(edd.palette == PALETTE_UNITS && ed.brush.tool < 0 && TC_Chosen() == FS_SLKKey("hXft"));
        T_ASSERT(TE_Icon(TC_S("BTNTesthXft-?.blp"), &x, &y)); /* the palette shows its list: a click's */
        TC_Script("ed_choose HXhe 4\n%s", TC_Place(tc_units[1].at, tc_units[1].facing));
        break;
    case 4:
        TC_Placed(1);
        T_EQ(edu.owner, 2u); /* the owner menu's third entry: players 0, 2, 4 */
        TC_Script("ed_choose hXca\ned_state"); /* a campaign unit: the melee menu goes to Campaign, the owner stays */
        break;
    case 5:
        T_ASSERT(strstr(state, " object=hXca owner=4 ") && edu.melee == 1 && edu.race == RACE_HUMAN);
        T_ASSERT(TE_Icon(TC_S("BTNTesthXca-?.blp"), &x, &y) && !TE_Icon(TC_S("BTNTesthXft-?.blp"), &x, &y));
        TC_Script("ed_choose nXcr %u\n%s", TC_Hostile(), TC_Place(tc_units[2].at, tc_units[2].facing));
        break;
    case 6:
        TC_Placed(2);
        T_ASSERT(edu.race == RACE_HOSTILE && edu.melee == 0 && edu.owner == 3);
        TC_Script("ed_choose h001 0\ned_state\n%s", TC_Place(tc_units[3].at, tc_units[3].facing)); /* the custom unit */
        break;
    case 7:
        TC_Placed(3);
        T_ASSERT(strstr(state, " object=h001 owner=0 ") && edu.race == RACE_HUMAN);
        T_ASSERT(TE_Icon(TC_S("BTNWache-?.blp"), &x, &y));
        TC_Script("ed_choose hXbl\n%s", TC_Place(tc_units[4].at, tc_units[4].facing));
        break;
    case 8:
        TC_Placed(4); /* a building turned to 0 degrees stands on the grid of its texture as turned */
        TC_Script("ed_choose iXch\ned_state");
        break;
    }
}

/* The items, the start location and the doodads: the level and class menus change only when they hide the item, a
 * start location takes a player and no facing, a doodad's category follows it and its fixedRot gives way. */
static void TC_StepRest(cstring_t state) {
    edUnitObj_t const *ch = TC_Obj("iXch"), *pm = TC_Obj("iXpm");
    switch (te.stage) {
    case 9:
        T_ASSERT(strstr(state, " object=iXch ") && edu.race == RACE_ITEMS && ch && pm && ch->cls != pm->cls);
        edu.cls = ch ? ch->cls : 0; /* the class menu on iXch's class, which hides iXpm */
        TC_Script("ed_choose iXpm");
        break;
    case 10:
        T_ASSERT(TC_Chosen() == FS_SLKKey("iXpm") && edu.cls == 0 && edu.level == 0);
        edu.object = -1, edu.level = pm ? pm->level + 1 : 0; /* the level menu on iXpm's level, which shows it */
        TC_Script("ed_choose iXpm");
        break;
    case 11:
        T_ASSERT(TC_Chosen() == FS_SLKKey("iXpm") && pm && edu.level == pm->level + 1);
        TC_Script("ed_choose sloc 2\ned_place 0 0 90\ned_state"); /* a start location takes no facing: an error */
        break;
    case 12:
        T_ASSERT(strstr(state, " object=sloc owner=2 ") && edu.race == RACE_HUMAN && TC_Units() == tc.units + TC_UNITS);
        T_EQ(ed.doc.count, (uint32_t)TC_UNITS);
        TC_Script("ed_choose XNon\ned_state\n%s", TC_Place(tc_doodads[0].at, tc_doodads[0].facing));
        break;
    case 13:
        TC_Dropped(0);
        T_ASSERT(edd.palette == PALETTE_DOODADS && edu.object < 0 && TC_Dropping() == FS_SLKKey("XNon"));
        T_ASSERT(edd.cat < edd.num_cats && edd.cats[edd.cat].b.value == 'K' && TE_Find(edd.objects[edd.object].name));
        T_ASSERT(tc.dropped[0].pos[0] == tc_doodads[0].at[0] && tc.dropped[0].pos[1] == tc_doodads[0].at[1]);
        /* XFix, of another category and with a fixedRot; then a doodad the map's tileset lacks: XFix stays chosen */
        TC_Script("ed_choose XFix\n%s\ned_choose XRoc\ned_state", TC_Place(tc_doodads[1].at, tc_doodads[1].facing));
        break;
    case 14:
        TC_Dropped(1);
        T_ASSERT(strstr(state, " palette=doodads ") && strstr(state, " object=XFix ") && TC_Units() == tc.units + TC_UNITS);
        T_ASSERT(edd.cat < edd.num_cats && edd.cats[edd.cat].b.value == 'Q');
        TC_Script("ed_key ctrl+z\ned_key ctrl+z\ned_key ctrl+z\ned_key ctrl+z\ned_key ctrl+z\ned_key ctrl+z\ned_key ctrl+z");
        break;
    case 15:
        T_ASSERT(TC_Units() == tc.units && TC_Doodads() == tc.doodads && ed.doc.done == 0);
        T_ASSERT(strstr(state, " changed=0 ") != NULL);
        TE_RemoveSaved(tc_editions[tc.edition].saved);
        TC_Script("ed_key ctrl+y\ned_key ctrl+y\ned_key ctrl+y\ned_key ctrl+y\ned_key ctrl+y\ned_key ctrl+y\ned_key ctrl+y\n"
                  "ed_key ctrl+s\ned_key ctrl+a\ned_type %s\ned_key Return", tc_editions[tc.edition].saved);
        break;
    case 16:
        T_ASSERT(TC_Units() == tc.units + TC_UNITS && TC_Doodads() == tc.doodads + TC_DOODADS);
        T_STREQ(ed.doc.path, tc_editions[tc.edition].saved);
        TC_CheckSaved();
        TC_CommandFile("ed_keydown ctrl+q\n"), te.stage++; /* quits: no te_done comes after */
        break;
    }
}

/* Each edition, by command files alone, a stage a file; a stage's checks see the state its script left. */
static void TC_Step(void) {
    char state[1024] = "";
    if (Cvar_Integer("te_done", 0) != (int)te.stage) return; /* the last stage's script is still running */
    if (ed.doc.open) Ed_StateLine(state, sizeof(state));
    if (te.stage <= 8) TC_StepUnits(state);
    else TC_StepRest(state);
}

TEST(editor, a_script_chooses_palette_objects_by_id_and_places_them_with_a_facing) {
    snprintf(tc.cmdfile, sizeof(tc.cmdfile), "%s", Test_TempPath("editor-choose.cmd"));
    FOR_LOOP(e, sizeof(tc_editions) / sizeof(*tc_editions)) {
        tc.edition = e;
        TE_Begin(TC_Step);
        Cvar_Set("fs_expansion", tc_editions[e].expansion);
        Cvar_Set("te_done", "0");
        Cvar_Set("com_cmdfile", tc.cmdfile);
        TE_Run(tc_editions[e].map);
        T_EQ(te.stage, (uint32_t)TC_STAGES);
        SDL_SetModState(KMOD_NONE); /* the last Ctrl went down and never up: the editor had quit */
    }
    Cvar_Set("com_cmdfile", "");
    Cvar_Set("fs_expansion", "0");
}
