/*
 * test_editor_units.c - the Unit palette and placing units, buildings, heroes, items and start locations
 * (games/warcraft-3/editor/ed_unit.c, games/warcraft-3/common/w3_units.c, docs/editor/units-and-items.md), with
 * test_editor.h's hand, on the pathing maps Maps\Editor\Pathing.w3m and .w3x (tools/wc3fixturegen.py pathing,
 * pathing-tft; war3mapUnits.doo subversion 9 and 11 with six placements, creation numbers 200-205; war3map.w3i players
 * 0, 2 and 4, saved by editors 6052 and 6072, so the neutrals are 12 and 24 on). The fixture tables
 * (resources-src/EditorData) differ per edition and from retail:
 *   - UnitData.slk, UnitUI.slk, UnitBalance.slk: hXft a unit, hXbl a building on XOdd.tga's 2 by 6 cells, HXhe a hero,
 *     hXsp special, hXca campaign, oXgr an orc, nXcr a creep (hostilePal 1), nXcp a critter (0, no Art), nXhd hidden
 *     and nXne not in the editor; TFT's nXng (naga) and hXtf, version 1;
 *   - ItemData.slk: iXpm Permanent level 2, iXch Charged level 0, iXod of a class no menu lists; TFT's iXtf;
 *   - MiscData.txt BuildingAngle 270, TFT 180; StartLocPathingTexture XLoc.blp (read as XLoc.tga, 2 by 2); names and
 *     icons in each edition's profile files, hXbl's EditorSuffix a World Editor string, HXhe's Name quoted;
 *   - WESTRING_PLAYER_00 to 05, TFT only 00 and 04, so its player 2 shows the key.
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_unit.h"

#define TU_EPSILON 0.001f // world units and radians; how far a stored float may lie from the expected one
#define TU_DRAWS 32       // placements of each object and owner the rules test draws, anywhere on the map
#define TU_UNITS 6        // placements the pathing maps' war3mapUnits.doo holds
#define TU_NEXT 206       // the creation number after theirs, 200 to 205

/* An edition's fixture: its map, the strings' letter, BuildingAngle, the first neutral and its player 2's name. */
typedef struct {
    cstring_t expansion, map, saved, undone;
    char letter;
    float facing;           /* degrees */
    uint32_t neutral, subver;
    cstring_t player2;      /* the owner menu's entry for war3map.w3i's player 2 */
} tuEdition_t;

static tuEdition_t const tu_editions[] = {
    { "0", TE_PATHING, "Maps\\Doc\\Units.w3m", "Maps\\Doc\\Undone.w3m", 'R', 270, 12, 9, "Spieler 3-R" },
    { "1", TE_PATHING_TFT, "Maps\\Doc\\Units.w3x", "Maps\\Doc\\Undone.w3x", 'X', 180, 24, 11, "WESTRING_PLAYER_02" },
};

static tuEdition_t const *tu_e; /* the edition a step runs in */

/* A fixture string with the edition's letter for each '?'. */
static cstring_t TU_S(cstring_t text) {
    static char buf[4][ED_MAX_STRING];
    static uint32_t n;
    char *s = buf[n++ & 3];
    snprintf(s, sizeof(buf[0]), "%s", text);
    for (char *q = s; (q = strchr(q, '?')) != NULL;) *q = tu_e->letter;
    return s;
}

/* The palette's objects of the open map by name, '|' between them. */
static cstring_t TU_Listed(void) {
    static char out[512];
    out[0] = '\0';
    FOR_EACH_ARRAY(uint32_t, i, edu.listed)
        snprintf(out + strlen(out), sizeof(out) - strlen(out), "%s%s", out[0] ? "|" : "", edu.objects[*i].b.text);
    return out;
}

/* The owner menu's entries, each "name=player". */
static cstring_t TU_Owners(void) {
    static char out[512];
    out[0] = '\0';
    FOR_LOOP(i, edu.num_owners)
        snprintf(out + strlen(out), sizeof(out) - strlen(out), "%s%s=%u", i ? "|" : "", edu.owners[i].text,
                 edu.owners[i].value);
    return out;
}

static edUnitObj_t const *TU_Obj(cstring_t id) {
    FOR_EACH_ARRAY(edUnitObj_t, o, edu.objects) if (o->b.value == FS_SLKKey(id)) return o;
    return NULL;
}

/* Choose the object of id and the owner menu's entry owner, as clicks in the palette do. */
static bool TU_Choose(cstring_t id, uint32_t owner) {
    edUnitObj_t const *o = TU_Obj(id);
    edu.object = o ? (int32_t)(o - edu.objects) : -1, edu.owner = owner;
    return o != NULL;
}

static unitsFile_t const *TU_File(void) { return ed.doc.place[LAYER_UNITS]; }
static dooUnit_t const *TU_Rec(uint32_t i) { return &TU_File()->units[i]; }
static uint32_t TU_Count(void) { return ARRAY_COUNT(TU_File()->units); }
static bool TU_Near(float a, float b) { return fabsf(a - b) <= TU_EPSILON; }

/* Where a placed record stands, as the palette builds it: its kind, the map, its owner. */
static w3UnitSite_t TU_Site(dooUnit_t const *u) {
    w3UnitSite_t s = { .w3e = ed.doc.w3e, .subver = TU_File()->subver, .player = u->player };
    T_ASSERT(W3_UnitSiteOf(&edu.tables, u->id, &s));
    s.hostile = u->player == W3_NeutralSlot(ed.doc.w3i);
    return s;
}

/* war3map.w3i's player of a number. */
static w3iPlayer_t const *TU_Player(w3iFile_t const *w3i, uint32_t number) {
    FOR_EACH_ARRAY(w3iPlayer_t, p, w3i->playerList) if (p->number == number) return p;
    return NULL;
}

static bool TU_Same(dooUnit_t const *a, dooUnit_t const *b) {
    return a->id == b->id && a->player == b->player && !memcmp(a->pos, b->pos, sizeof(a->pos)) &&
           a->angle == b->angle && a->life == b->life && a->gold == b->gold && a->acquire == b->acquire &&
           a->level == b->level && a->editorId == b->editorId && a->dropTable == b->dropTable;
}

/* The list holds the units shown in the editor (not nXhd, hidden, nor nXne), the items and the start location by
 * name, The Frozen Throne's version 1 rows only in its map, and the map's custom unit of hXft under the name its
 * war3map.w3u gives it; names are the edition's profile strings, hXbl's suffix resolved, HXhe's quotes gone. The owners are war3map.w3i's players then Neutral Hostile and Passive, numbered as the
 * map's editor version says; a player string the data lacks shows its key. Races, groups and kinds follow the tables. */
TEST(editor, unit_palette_follows_the_edition_and_map) {
    static struct {
        cstring_t expansion, map, listed, owners;
    } const cases[] = {
        { "0", TE_PATHING,
          "Fußvolk-R|Grunzer-R|Hase-R|Held-R|Kaserne-R (Ost-R)|Kobold-R|Kuriosum-R|Ring-R|Ritter-R|Schaf-R|"
          "Startposition-R|Trank-R|Wache-R",
          "Spieler 1-R=0|Spieler 3-R=2|Spieler 5-R=4|Spieler NF-R=12|Spieler NP-R=15" },
        { "1", TE_PATHING,
          "Fußvolk-X|Grunzer-X|Hase-X|Held-X|Kaserne-X (Ost-X)|Kobold-X|Kuriosum-X|Ring-X|Ritter-X|Schaf-X|"
          "Startposition-X|Trank-X|Wache-R",
          "Spieler 1-X=0|WESTRING_PLAYER_02=2|Spieler 5-X=4|Spieler NF-X=12|Spieler NP-X=15" },
        { "1", TE_PATHING_TFT,
          "Frost-X|Fußvolk-X|Grunzer-X|Hase-X|Held-X|Kaserne-X (Ost-X)|Kobold-X|Kuriosum-X|Naga-X|Ring-X|Ritter-X|"
          "Rune-X|Schaf-X|Startposition-X|Trank-X|Wache-X",
          "Spieler 1-X=0|WESTRING_PLAYER_02=2|Spieler 5-X=4|Spieler NF-X=24|Spieler NP-X=27" },
    };
    static struct {
        cstring_t id;
        w3UnitKind_t kind;
        edRace_t race;
        edGroup_t group;
        bool campaign;
    } const objects[] = {
        { "hXft", W3_UK_UNIT, RACE_HUMAN, GROUP_UNITS, false },
        { "hXbl", W3_UK_BUILDING, RACE_HUMAN, GROUP_BUILDINGS, false },
        { "HXhe", W3_UK_HERO, RACE_HUMAN, GROUP_HEROES, false },
        { "hXsp", W3_UK_UNIT, RACE_HUMAN, GROUP_SPECIAL, false },
        { "hXca", W3_UK_UNIT, RACE_HUMAN, GROUP_UNITS, true },
        { "oXgr", W3_UK_UNIT, RACE_ORC, GROUP_UNITS, false },
        { "nXcr", W3_UK_UNIT, RACE_HOSTILE, GROUP_UNITS, false },
        { "nXcp", W3_UK_UNIT, RACE_PASSIVE, GROUP_UNITS, false },
        { "iXpm", W3_UK_ITEM, RACE_ITEMS, GROUP_UNITS, false },
        { "sloc", W3_UK_START, ED_RACES, GROUP_SPECIAL, false },
    };
    TE_Begin(NULL);
    editorExport_t const ex = GetEditorAPI(&te_import);
    FOR_LOOP(c, sizeof(cases) / sizeof(*cases)) {
        char const letter = cases[c].expansion[0] == '1' ? 'X' : 'R';
        char icon[64];
        Cvar_Set("fs_expansion", cases[c].expansion);
        T_ASSERT(ex.Init(cases[c].map));
        T_STREQ(TU_Listed(), cases[c].listed);
        T_STREQ(TU_Owners(), cases[c].owners);
        T_EQ(edu.object, -1);
        T_ASSERT(TU_Near(edu.tables.facing, (float)DEG2RAD(letter == 'X' ? 180 : 270)));
        T_ASSERT(edu.tables.start && edu.tables.start->width == 2 && edu.tables.start->height == 2);
        FOR_LOOP(i, sizeof(objects) / sizeof(*objects)) {
            edUnitObj_t const *o = TU_Obj(objects[i].id);
            T_ASSERT(o && o->kind == objects[i].kind && o->race == objects[i].race && o->group == objects[i].group);
            T_ASSERT(o && o->campaign == objects[i].campaign);
        }
        snprintf(icon, sizeof(icon), "BTNTesthXft-%c.blp", letter);
        T_ASSERT(strstr(TU_Obj("hXft")->b.icon, icon) != NULL);
        T_STREQ(TU_Obj("nXcp")->b.icon, ""); /* no Art: no icon, logged */
        snprintf(icon, sizeof(icon), "TestStart-%c.blp", letter);
        T_ASSERT(strstr(TU_Obj("sloc")->b.icon, icon) != NULL);
        T_EQ(TU_Obj("iXpm")->level, 2u);
        T_EQ(TU_Obj("iXod")->cls, 0u); /* a class the menu lacks: any class only, logged */
        T_EQ(edu.levels, letter == 'X' ? 4u : 3u);
        ex.Shutdown();
    }
    Cvar_Set("fs_expansion", "0");
}

/* A placement takes World Editor's defaults: the building hXbl BuildingAngle and its texture's corner on the grid, a
 * creep of Neutral Hostile acquire range Camp, an item Neutral Passive's with no life, gold or level, a hero a random
 * facing; each is one edit with the next creation number that changes no pathing. A start location is one per
 * player: the first places it and moves the player's war3map.w3i start to it, the second moves both. Undone, all is
 * as it was and the map saves byte for byte as the original; redone, the saved map holds them. */
TEST(editor, a_unit_placement_takes_world_editors_defaults) {
    TE_Begin(NULL);
    editorExport_t const ex = GetEditorAPI(&te_import);
    FOR_LOOP(e, sizeof(tu_editions) / sizeof(*tu_editions)) {
        tuEdition_t const *te_e = &tu_editions[e];
        dooUnit_t placed[5];
        Cvar_Set("fs_expansion", te_e->expansion);
        T_ASSERT(ex.Init(te_e->map));
        T_EQ(TU_Count(), (uint32_t)TU_UNITS);
        T_EQ(TU_File()->subver, te_e->subver);
        T_ASSERT(ed.doc.w3i != NULL);
        uint32_t const hostile = edu.num_owners - 2, cells = TE_Rebuilt((uint32_t[]){ 0, 0, 31, 31 });

        T_ASSERT(TU_Choose("hXbl", 0) && Ed_UnitPlaceAt(-250, -300));
        edCmd_t const *cmd = Ed_UndoCmd();
        T_ASSERT(cmd && cmd->kind == CMD_PLACE && cmd->layer == LAYER_UNITS && !cmd->path.count && !cmd->shade.count);
        dooUnit_t const *u = TU_Rec(TU_UNITS);
        T_ASSERT(u->id == FS_SLKKey("hXbl") && u->player == 0 && u->editorId == TU_NEXT);
        T_ASSERT(u->pos[0] == -224 && u->pos[1] == -288 && TU_Near(u->pos[2], 0)); /* 2 by 6 cells, corner on 64 */
        T_ASSERT(TU_Near(u->angle, (float)DEG2RAD(te_e->facing)));
        T_ASSERT(u->life == -1 && u->mana == -1 && u->gold == W3_UNIT_GOLD && u->acquire == W3_ACQUIRE_NORMAL);
        T_ASSERT(u->level == 1 && u->flags == W3_PLACE_FLAGS && u->random == 0 && u->randLevel == 1);
        T_ASSERT(u->dropTable == (te_e->subver >= 11 ? (uint32_t)-1 : 0) && u->color == (uint32_t)-1);
        T_EQ(TE_Rebuilt((uint32_t[]){ 0, 0, 31, 31 }), cells); /* units stamp nothing */
        placed[0] = *u;

        T_ASSERT(TU_Choose("nXcr", hostile) && Ed_UnitPlaceAt(100, -100));
        u = TU_Rec(TU_UNITS + 1);
        T_ASSERT(u->player == te_e->neutral && u->acquire == W3_ACQUIRE_CAMP && u->editorId == TU_NEXT + 1);
        T_ASSERT(u->pos[0] == 100 && u->pos[1] == -100 && u->angle >= 0 && u->angle < 2 * (float)M_PI);
        placed[1] = *u;
        T_ASSERT(TU_Choose("iXpm", 0) && Ed_UnitPlaceAt(-400, 300));
        u = TU_Rec(TU_UNITS + 2);
        T_ASSERT(u->player == te_e->neutral + W3_PASSIVE && u->life == 0 && u->mana == 0 && u->gold == 0);
        T_ASSERT(u->acquire == 0 && u->level == 0 && TU_Near(u->angle, (float)DEG2RAD(te_e->facing)));
        placed[2] = *u;
        T_ASSERT(TU_Choose("HXhe", 1) && Ed_UnitPlaceAt(-50, 50));
        u = TU_Rec(TU_UNITS + 3);
        T_ASSERT(u->player == 2 && u->level == 1 && u->gold == W3_UNIT_GOLD && u->acquire == W3_ACQUIRE_NORMAL);
        placed[3] = *u;

        w3iPlayer_t const *p2 = TU_Player(ed.doc.w3i, 2);
        T_ASSERT(p2 && p2->start[0] == 0 && p2->start[1] == 600);
        T_ASSERT(TU_Choose("sloc", 1) && Ed_UnitPlaceAt(-100, 200));
        u = TU_Rec(TU_UNITS + 4);
        T_ASSERT(u->id == (uint32_t)W3_START_LOCATION && u->player == 2 && u->pos[0] == -96 && u->pos[1] == 224);
        T_ASSERT(u->life == -1 && u->gold == 0 && u->acquire == 0 && u->level == 0);
        T_ASSERT(p2->start[0] == -96 && p2->start[1] == 224);
        placed[4] = *u;
        FOR_LOOP(i, 5) {
            w3UnitSite_t const s = TU_Site(&placed[i]);
            T_EQ(W3_UnitCheck(&s, &placed[i]), 0u);
        }
        T_ASSERT(Ed_UnitPlaceAt(300, -300)); /* the player has one: it moves */
        cmd = Ed_UndoCmd();
        T_ASSERT(cmd && cmd->kind == CMD_MOVE && cmd->layer == LAYER_UNITS && cmd->index == TU_UNITS + 4);
        T_EQ(TU_Count(), TU_UNITS + 5u);
        T_ASSERT(TU_Rec(TU_UNITS + 4)->pos[0] == 288 && TU_Rec(TU_UNITS + 4)->pos[1] == -288);
        T_ASSERT(p2->start[0] == 288 && p2->start[1] == -288);
        T_ASSERT(TU_Choose("sloc", hostile) && !Ed_UnitPlaceAt(0, 0)); /* a neutral has no start location */
        T_EQ(ed.doc.count, 6u);

        FOR_LOOP(i, 6) Ed_Undo();
        T_EQ(TU_Count(), (uint32_t)TU_UNITS);
        T_ASSERT(p2->start[0] == 0 && p2->start[1] == 600);
        TE_RemoveSaved(te_e->undone);
        T_ASSERT(Ed_SaveAs(te_e->undone));
        T_ASSERT(TE_SameAs(te_e->undone, te_e->map));
        FOR_LOOP(i, 6) Ed_Redo();
        T_EQ(TU_Count(), TU_UNITS + 5u);
        FOR_LOOP(i, 4) T_ASSERT(TU_Same(TU_Rec(TU_UNITS + i), &placed[i]));
        T_ASSERT(p2->start[0] == 288 && p2->start[1] == -288);

        TE_RemoveSaved(te_e->saved);
        T_ASSERT(Ed_SaveAs(te_e->saved));
        uint32_t size = 0;
        uint8_t *saved = TE_ReadSaved(te_e->saved, &size);
        w3MapDoc_t doc;
        char err[160] = "";
        T_ASSERT(saved && W3Map_Open(&doc, saved, size, err, sizeof(err)));
        if (saved) {
            W3Map_Decode(&doc);
            w3MapFile_t const *file = W3Map_Find(&doc, "war3mapUnits.doo"), *info = W3Map_Find(&doc, "war3map.w3i");
            T_ASSERT(file && file->data && info && info->data);
            if (file && file->data && info && info->data) {
                unitsFile_t const *units = file->data;
                T_EQ(ARRAY_COUNT(units->units), TU_UNITS + 5u);
                FOR_LOOP(i, ARRAY_COUNT(units->units) == TU_UNITS + 5 ? 4 : 0)
                    T_ASSERT(TU_Same(&units->units[TU_UNITS + i], &placed[i]));
                w3iPlayer_t const *p = TU_Player(info->data, 2);
                T_ASSERT(p && p->start[0] == 288 && p->start[1] == -288);
            }
            W3Map_Free(&doc);
        }
        free(saved);

        ex.Shutdown();
    }
    Cvar_Set("fs_expansion", "0");
}

/* Every listed object placed anywhere by every owner keeps every rule maptool -units checks the retail maps by, a
 * unit's facings spread over the circle; a placement changed as the maps' makers changed theirs breaks its rule. */
TEST(editor, new_unit_placements_keep_every_rule) {
    TE_Begin(NULL);
    editorExport_t const ex = GetEditorAPI(&te_import);
    FOR_LOOP(e, sizeof(tu_editions) / sizeof(*tu_editions)) {
        Cvar_Set("fs_expansion", tu_editions[e].expansion);
        T_ASSERT(ex.Init(tu_editions[e].map));
        FOR_EACH_ARRAY(uint32_t, i, edu.listed) FOR_LOOP(owner, edu.num_owners) {
            uint32_t seed = 4242 + *i, at = 99 + owner;
            float turn[2] = { 7, -1 };
            if (edu.objects[*i].kind == W3_UK_START && owner + 2 >= edu.num_owners) continue;
            edu.object = (int32_t)*i, edu.owner = owner;
            FOR_LOOP(k, TU_DRAWS) {
                float const pos[2] = { -480.0f + (float)(W3_Rand(&at) % 960), -480.0f + (float)(W3_Rand(&at) % 960) };
                w3UnitSite_t s = { .w3e = ed.doc.w3e, .subver = TU_File()->subver };
                edUnitObj_t const *o = &edu.objects[*i]; /* a custom unit goes as its base does, under its own id */
                T_ASSERT(W3_UnitSiteOf(&edu.tables, o->base ? o->base : o->b.value, &s));
                s.id = o->b.value;
                s.player = edu.objects[*i].kind == W3_UK_ITEM ? W3_NeutralSlot(ed.doc.w3i) + W3_PASSIVE
                                                              : edu.owners[owner].value;
                s.hostile = s.player == W3_NeutralSlot(ed.doc.w3i);
                dooUnit_t const u = W3_NewUnit(&s, pos, &seed);
                T_EQ(W3_UnitCheck(&s, &u), 0u);
                turn[0] = MIN(turn[0], u.angle), turn[1] = MAX(turn[1], u.angle);
            }
            if (edu.objects[*i].kind == W3_UK_UNIT) T_ASSERT(turn[1] - turn[0] > (float)M_PI);
        }

        static dooDropSet_t const set;
        static dooInventory_t const item;
        w3UnitSite_t s = { .w3e = ed.doc.w3e, .subver = TU_File()->subver };
        T_ASSERT(W3_UnitSiteOf(&edu.tables, FS_SLKKey("hXbl"), &s));
        uint32_t seed = 7;
        dooUnit_t const u = W3_NewUnit(&s, (float[]){ -300, -300 }, &seed);
        dooUnit_t x[W3_UR_COUNT];
        T_EQ(W3_UnitCheck(&s, &u), 0u);
        FOR_LOOP(r, W3_UR_COUNT) x[r] = u;
        x[W3_UR_VARIATION].variation = 1;
        x[W3_UR_FACING].angle += 0.5f;
        x[W3_UR_SCALE].scale[1] = 1.2f;
        x[W3_UR_GRID].pos[0] += 16;
        x[W3_UR_Z].pos[2] += 5;
        x[W3_UR_FLAGS].flags = 3; /* the maps' most common edit of doodads */
        x[W3_UR_LIFE].life = 40;
        x[W3_UR_GOLD].gold = 0;
        x[W3_UR_ACQUIRE].acquire = 500;
        x[W3_UR_LEVEL].level = 3;
        x[W3_UR_DROPS].drops = (dooDropSet_t *)&set, ARRAY_COUNT(x[W3_UR_DROPS].drops) = 1;
        x[W3_UR_INVENTORY].items = (dooInventory_t *)&item, ARRAY_COUNT(x[W3_UR_INVENTORY].items) = 1;
        x[W3_UR_RANDOM].random = 1;
        x[W3_UR_INDEX].color = 0;
        FOR_LOOP(r, W3_UR_COUNT) T_EQ(W3_UnitCheck(&s, &x[r]), 1u << r);
        ex.Shutdown();
    }
    Cvar_Set("fs_expansion", "0");
}

/* By mouse: the Layer menu brings the Unit palette with the map's first player and the human melee units under their
 * headings; a click on the building's icon chooses it, an outline shows where it goes, a click places it; the Edit
 * menu takes it back, Escape puts it down, redone it is selected, dragged and deleted as any placement. Neutral
 * Hostile hides the start location; its race lists the creep, placed Camp; the items show the level and class menus,
 * which filter them; a player's start location placed by mouse takes the player's war3map.w3i start along. */
static void TU_StepOthers(void);
static void TU_StepPlace(void) {
    struct nk_vec2 p;
    float x, y;
    edList_t const *list = ed.doc.open ? Ed_List(LAYER_UNITS) : NULL;
    uint32_t const count = list ? ARRAY_COUNT(list->recs) : 0;
    if (te.stage >= 14) {
        TU_StepOthers();
        return;
    }
    switch (te.stage) {
    case 0: if (list && TE_Click(TU_S("Ebene-?"))) te.stage++; break;
    case 1: if (TE_Click(TU_S("Einheiten-?"))) te.stage++; break;
    case 2:
        if (!TE_Find(TU_S("Einheiten-Palette-?")) || !TE_Icon(TU_S("BTNTesthXbl-?.blp"), &x, &y)) break;
        T_EQ(edd.palette, PALETTE_UNITS);
        T_ASSERT(TE_Find(TU_S("Spieler 1-?")) && TE_Find(TU_S("Mensch-?")) && TE_Find(TU_S("Nahkampf-?")));
        T_ASSERT(TE_Find(TU_S("Einheiten-?")) && TE_Find(TU_S("Gebäude-?")) && TE_Find(TU_S("Helden-?")));
        T_ASSERT(TE_Find(TU_S("Spezial-?")) && TE_Icon(TU_S("TestStart-?.blp"), &p.x, &p.y) > 0);
        T_EQ(TE_Icon(TU_S("BTNTesthXca-?.blp"), &p.x, &p.y), 0); /* campaign */
        T_EQ(TE_Icon(TU_S("BTNTestoXgr-?.blp"), &p.x, &p.y), 0); /* orc */
        TE_Down(x, y), te.release = true, te.stage++;
        break;
    case 3:
        if (edu.object < 0 || !Ed_Project(-250, -300, 0, &p)) break;
        T_EQ(edu.objects[edu.object].b.value, FS_SLKKey("hXbl"));
        TE_Move(p.x, p.y), te.stage++;
        break;
    case 4: /* the outline where XOdd's 2 by 6 cells put the building: on the barrel XBar, whose pathing texture
             * refuses it (ed_ghost.c), so the click holds Shift, which places it all the same */
        if (!Ed_Project(-224, -288, 0, &p)) break;
        FOR_LOOP(i, te.num_outlines) {
            struct nk_rect const *r = &te.outlines[i];
            if (fabsf(r->x + r->w / 2 - p.x) > TE_SLOP || fabsf(r->y + r->h / 2 - p.y) > TE_SLOP) continue;
            SDL_SetModState(KMOD_LSHIFT);
            TE_Down(te.mx, te.my), te.release = true, te.stage++;
            break;
        }
        break;
    case 5:
        if (count != TU_UNITS + 1) break;
        SDL_SetModState(KMOD_NONE);
        T_ASSERT(TU_Rec(TU_UNITS)->id == FS_SLKKey("hXbl") && TU_Rec(TU_UNITS)->player == 0);
        T_ASSERT(TU_Rec(TU_UNITS)->pos[0] == -224 && TU_Rec(TU_UNITS)->pos[1] == -288);
        T_EQ(ed.doc.count, 1u);
        T_ASSERT(edu.object >= 0); /* still chosen: the next click places another */
        if (TE_Click(TU_S("Bearbeiten-?"))) te.stage++;
        break;
    case 6:
        T_ASSERT(TE_Shown(LAYER_UNITS, TU_UNITS)); /* as its model, or its marker where none loads */
        if (TE_Click(TU_S("Rückgängig-?: Einheiten hinzufügen-?"))) te.stage++;
        break;
    case 7: if (count == TU_UNITS) TE_Key(SDLK_ESCAPE, 0), te.stage++; break;
    case 8:
        T_EQ(edu.object, -1);
        TE_Key(SDLK_y, KMOD_LCTRL), te.stage++;
        break;
    case 9:
        if (count != TU_UNITS + 1 || !Ed_Project(TU_Rec(TU_UNITS)->pos[0], TU_Rec(TU_UNITS)->pos[1], 0, &p)) break;
        TE_Down(p.x, p.y), te.stage++;
        break;
    case 10:
        T_EQ(ed.drag, DRAG_MOVE);
        T_ASSERT(ed.sel.layer == LAYER_UNITS && ed.sel.index == TU_UNITS);
        TE_Move(te.mx + 40, te.my + 20), te.stage++;
        break;
    case 11: TE_Up(), te.stage++; break;
    case 12:
        T_EQ(ed.doc.count, 2u); /* the placement and the move */
        T_ASSERT(TU_Rec(TU_UNITS)->pos[0] != -224);
        TE_Key(SDLK_DELETE, 0), te.stage++;
        break;
    case 13:
        if (count != TU_UNITS) break;
        T_EQ(ed.doc.count, 3u);
        if (TE_Click(TU_S("Spieler 1-?"))) te.stage++;
        break;
    }
}

/* The second half of TU_StepPlace, once the player menu is open: Neutral Hostile's creep, the item menus, a start. */
static void TU_StepOthers(void) {
    struct nk_vec2 p;
    float x, y;
    edList_t const *list = Ed_List(LAYER_UNITS);
    uint32_t const count = ARRAY_COUNT(list->recs);
    switch (te.stage) {
    case 14: if (TE_Click(TU_S("Spieler NF-?"))) te.stage++; break;
    case 15:
        if (edu.owner + 2 != edu.num_owners) break;
        T_EQ(TE_Icon(TU_S("TestStart-?.blp"), &p.x, &p.y), 0); /* a neutral has none */
        if (TE_Click(TU_S("Mensch-?"))) te.stage++;
        break;
    case 16: if (TE_Click(TU_S("Neutral feindlich-?"))) te.stage++; break;
    case 17:
        if (!TE_Icon(TU_S("BTNTestnXcr-?.blp"), &x, &y)) break;
        T_EQ(TE_Icon(TU_S("BTNTesthXbl-?.blp"), &p.x, &p.y), 0);
        TE_Down(x, y), te.release = true, te.stage++;
        break;
    case 18:
        if (edu.object < 0 || !Ed_Project(100, -100, 0, &p)) break;
        TE_Down(p.x, p.y), te.release = true, te.stage++;
        break;
    case 19:
        if (count != TU_UNITS + 1) break;
        T_ASSERT(TU_Rec(TU_UNITS)->id == FS_SLKKey("nXcr") && TU_Rec(TU_UNITS)->player == tu_e->neutral);
        T_ASSERT(TU_Rec(TU_UNITS)->acquire == W3_ACQUIRE_CAMP);
        if (TE_Click(TU_S("Neutral feindlich-?"))) te.stage++;
        break;
    case 20: if (TE_Click(TU_S("Gegenstände-?"))) te.stage++; break;
    case 21:
        if (!TE_Find(TU_S("Beliebige Stufe-?")) || !TE_Icon(TU_S("BTNTestiXpm-?.blp"), &x, &y)) break;
        T_ASSERT(TE_Icon(TU_S("BTNTestiXch-?.blp"), &x, &y) > 0 && !TE_Find(TU_S("Nahkampf-?")));
        if (TE_Click(TU_S("Beliebige Klasse-?"))) te.stage++;
        break;
    case 22: if (TE_Click(TU_S("Aufladbar-?"))) te.stage++; break;
    case 23:
        if (edu.cls != 2) break;
        T_ASSERT(TE_Icon(TU_S("BTNTestiXch-?.blp"), &x, &y) > 0);
        T_EQ(TE_Icon(TU_S("BTNTestiXpm-?.blp"), &x, &y), 0);
        if (TE_Click(TU_S("Spieler NF-?"))) te.stage++;
        break;
    case 24: if (TE_Click(tu_e->player2)) te.stage++; break;
    case 25: if (edu.owner == 1 && TE_Click(TU_S("Gegenstände-?"))) te.stage++; break;
    case 26: if (TE_Click(TU_S("Mensch-?"))) te.stage++; break;
    case 27:
        if (!TE_Icon(TU_S("TestStart-?.blp"), &x, &y)) break;
        TE_Down(x, y), te.release = true, te.stage++;
        break;
    case 28:
        if (edu.object < 0 || !Ed_Project(-100, 200, 0, &p)) break;
        T_EQ(edu.objects[edu.object].kind, W3_UK_START);
        TE_Down(p.x, p.y), te.release = true, te.stage++;
        break;
    case 29: {
        if (count != TU_UNITS + 2) break;
        dooUnit_t const *u = TU_Rec(TU_UNITS + 1);
        w3iPlayer_t const *p2 = TU_Player(ed.doc.w3i, 2);
        T_ASSERT(u->id == (uint32_t)W3_START_LOCATION && u->player == 2 && u->pos[0] == -96 && u->pos[1] == 224);
        T_ASSERT(p2 && p2->start[0] == -96 && p2->start[1] == 224);
        TE_Key(SDLK_q, KMOD_LCTRL), te.stage++;
        break;
    }
    case 30: if (TE_Click(TU_S("Nein-?"))) te.stage++; break; /* the edits are still there: quit without saving */
    }
}

TEST(editor, places_units_by_mouse_from_the_palette) {
    FOR_LOOP(e, sizeof(tu_editions) / sizeof(*tu_editions)) {
        tu_e = &tu_editions[e];
        TE_Begin(TU_StepPlace);
        Cvar_Set("fs_expansion", tu_e->expansion);
        TE_Run(tu_e->map);
        T_EQ(te.stage, 31u);
    }
    Cvar_Set("fs_expansion", "0");
}
