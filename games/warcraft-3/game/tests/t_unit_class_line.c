#ifdef BZ_TESTS
/* #3305: the line under a unit's name in the info panel. 1.29.2 writes the level of a unit of the race `creeps`, whoever
 * owns it, and one class of any unit: Giant ahead of Undead, Undead ahead of Mechanical, Mechanical ahead of Tauren. A
 * building names no class, only a creep's its level. Ours had the class of undead units and the Orc Transport Ship
 * alone, and no level. Measured with tools/parity/probes/input-class-line.j (docs/games/warcraft-3/unit-class-line.md). */
#include "t_utils.h"
#include "../hud/hud_local.h"

#define UCL_GIANT (1u << 9) // UNIT_TYPE_GIANT, a bit of script_unit_types
#define UCL_UNDEAD (1u << 14) // UNIT_TYPE_UNDEAD
#define UCL_MECHANICAL (1u << 15) // UNIT_TYPE_MECHANICAL
#define UCL_TAUREN (1u << 20) // UNIT_TYPE_TAUREN

typedef struct {
    char *race, *type;
    int32_t level;
    uint32_t given, taken; /* by a script's UnitAddType and UnitRemoveType */
    cstring_t line;
} uclCase_t;

static void ucl_write(pfWriteType_t type, void const *data) { (void)type, (void)data; }
static void ucl_unicast(edict_t *ent) { (void)ent; }

TEST(wc3_unit_class_line, names_a_creeps_level_and_one_class) {
    static uclCase_t const cases[] = {
        { "human", "_", 2, 0, 0, "" },                    /* Footman */
        { "undead", "Mechanical", 2, 0, 0, "Gear" },      /* Meat Wagon */
        { "undead", "undead", 5, 0, 0, "Bone" },          /* Destroyer */
        { "undead", "Peon,undead", 1, 0, 0, "Bone" },     /* Acolyte */
        { "orc", "Tauren", 5, 0, 0, "Horn" },             /* Tauren */
        { "creeps", "Mechanical", 1, 0, 0, "Rank 1 Gear" }, /* Goblin Zeppelin */
        { "creeps", "_", 3, 0, 0, "Rank 3" },             /* Ogre Warrior */
        { "creeps", "Sapper", 4, 0, 0, "Rank 4" },        /* Goblin Sapper */
        { "creeps", "undead", 8, 0, 0, "Rank 8 Bone" },   /* Skeletal Orc Champion */
        { "creeps", "Ward", 0, 0, 0, "Rank 0" },          /* Monster Lure */
        { "naga", "_", 4, 0, 0, "" },                     /* Naga Myrmidon */
        { "demon", "_", 8, 0, 0, "" },                    /* Infernal */
        { "critters", "_", 0, 0, 0, "" },                 /* Sheep */
        { "other", "Mechanical", 4, 0, 0, "Gear" },       /* Pocket Factory */
        { "human", "_", 2, UCL_MECHANICAL, 0, "Gear" },
        { "human", "_", 2, UCL_GIANT, 0, "Huge" },
        { "human", "_", 2, UCL_MECHANICAL | UCL_UNDEAD, 0, "Bone" },
        { "human", "_", 2, UCL_MECHANICAL | UCL_TAUREN, 0, "Gear" },
        { "human", "_", 2, UCL_MECHANICAL | UCL_UNDEAD | UCL_GIANT | UCL_TAUREN, 0, "Huge" },
        { "creeps", "_", 3, UCL_GIANT | UCL_TAUREN, 0, "Rank 3 Huge" },
        { "undead", "undead", 1, 0, UCL_UNDEAD, "" },
    };
    static char fdf[] = "StringList {\n INFOPANEL_LEVEL \"Rank %u\",\n INFOPANEL_LEVEL_CLASS \"Rank %u %s\",\n}\n";
    SimpleInfoPanel_t const simple = hud.simple;
    frameDef_t **frames = (frameDef_t **)&hud.simple;
    __typeof__(gi.Write) write = gi.Write;
    __typeof__(gi.unicast) send = gi.unicast;
    UnitBalance_t balance = { 0 };
    UnitData_t data = { 0 };
    edict_t *unit;

    reset_entities();
    setup_test_world();
    T_ASSERT(UI_ParseFDF_Buffer("UnitClassLine.fdf", fdf));
    T_ASSERT(G_TestPushAbilityConfig(
        "[Categories]\nGiantClass=Huge\nUndeadClass=Bone\nMechanicalClass=Gear\nTaurenClass=Horn\n"));
    gi.Write = ucl_write, gi.unicast = ucl_unicast;
    FOR_LOOP(i, sizeof(simple) / sizeof(*frames)) frames[i] = UI_Spawn(FT_FRAME, NULL);
    hud.simple.SimpleClassValue = UI_Spawn(FT_TEXT, hud.simple.SimpleInfoPanelUnitDetail);
    unit = alloc_test_unit(FS_SLKKey("hfoo"), 0, 0);
    unit->data.UnitBalance = &balance, unit->data.UnitData = &data;
    FOR_LOOP(i, sizeof(cases) / sizeof(*cases)) {
        uclCase_t const *c = cases + i;
        balance.type = c->type, balance.level = c->level, data.race = c->race;
        unit->script_unit_types = c->given, unit->script_unit_types_removed = c->taken;
        UI_WriteSingleInfo(unit, NULL);
        T_STREQ(hud.simple.SimpleClassValue->Text, c->line);
        T_EQ(hud.simple.SimpleClassValue->hidden, !*c->line);
    }
    /* A building names no class: a Ziggurat has no line, and a creep's Forgotten One made Mechanical its level alone. An
     * uprooted Ancient is no building and names the class a script gave it. */
    balance.type = "undead,Mechanical", balance.level = 15, data.race = "undead";
    unit->script_unit_types = unit->script_unit_types_removed = 0;
    unit->s.flags |= EF_BUILDING;
    UI_WriteSingleInfo(unit, NULL);
    T_STREQ(hud.simple.SimpleClassValue->Text, "");
    T_ASSERT(hud.simple.SimpleClassValue->hidden);
    data.race = "creeps";
    UI_WriteSingleInfo(unit, NULL);
    T_STREQ(hud.simple.SimpleClassValue->Text, "Rank 15");
    T_ASSERT(!hud.simple.SimpleClassValue->hidden);
    unit->s.flags &= ~EF_BUILDING;
    data.race = "nightelf", balance.type = "Ancient", unit->script_unit_types = UCL_MECHANICAL;
    UI_WriteSingleInfo(unit, NULL);
    T_STREQ(hud.simple.SimpleClassValue->Text, "Gear");

    hud.simple = simple;
    G_TestPopAbilityConfig();
    gi.Write = write, gi.unicast = send;
    reset_entities();
}
#endif
