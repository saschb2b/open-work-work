#ifdef BZ_TESTS
/* Line Tower Wars' anti-wall rule (line tower wars 7, Linetowerwar 25.1): a player may wall a lane off completely,
 * and an invulnerable Player(11) unit with a structures-only splash attack (the "Anti cheating system" or "Referee",
 * a Kobold Taskmaster) walks the lanes on a move order. Where the wall stops it, it stands idle, acquires a tower and
 * smashes through; LTW 7's "anti wall" trigger catches EVENT_PLAYER_UNIT_ATTACKED for each tower player and two
 * seconds later orders the attacker on to the lane's end. */
#include "test.h"
#include "../g_local.h"
#include "jass/jass.h"

bool run_test_jass(cstring_t src);
bool check_jass(cstring_t func);
void setup_test_world(void);
void reset_entities(void);
slkTestData_t *parse_slk_string(char const *slk_text);
void free_slk_rows(slkTestData_t *rows);

/* The fixture has no weapons table: the Footman gets a melee attack on structures, the Farm none. */
static char const wall_weapons[] =
    "ID;PWXL;N;EBB;Y3;X11\n"
    "C;Y1;X1;K\"unitWeapID\"\nC;Y1;X2;K\"weapsOn\"\nC;Y1;X3;K\"targs1\"\nC;Y1;X4;K\"atkType1\"\n"
    "C;Y1;X5;K\"weapTp1\"\nC;Y1;X6;K\"dmgplus1\"\nC;Y1;X7;K\"rangeN1\"\nC;Y1;X8;K\"cool1\"\nC;Y1;X9;K\"acquire\"\n"
    "C;Y1;X10;K\"dmgpt1\"\nC;Y1;X11;K\"dice1\"\n"
    "C;Y2;X1;K\"hhou\"\nC;Y2;X2;K0\nC;Y2;X3;K\"_\"\nC;Y2;X4;K\"normal\"\nC;Y2;X5;K\"_\"\n"
    "C;Y3;X1;K\"hfoo\"\nC;Y3;X2;K1\nC;Y3;X3;K\"ground,structure,debris,item,ward\"\nC;Y3;X4;K\"normal\"\n"
    "C;Y3;X5;K\"normal\"\nC;Y3;X6;K998\nC;Y3;X7;K90\nC;Y3;X8;K1.0\nC;Y3;X9;K500\nC;Y3;X10;K0.3\nC;Y3;X11;K1\nE\n";
static char const wall_data[] =
    "ID;PWXL;N;EBB;Y3;X4\n"
    "C;Y1;X1;K\"unitID\"\nC;Y1;X2;K\"targType\"\nC;Y1;X3;K\"movetp\"\nC;Y1;X4;K\"propWin\"\n"
    "C;Y2;X1;K\"hhou\"\nC;Y2;X2;K\"structure\"\nC;Y2;X3;K\"_\"\n"
    "C;Y3;X1;K\"hfoo\"\nC;Y3;X2;K\"ground\"\nC;Y3;X3;K\"foot\"\nC;Y3;X4;K\"60\"\nE\n";

typedef struct {
    mapInfo_t mapinfo;
    mapInfo_t const *saved;
    slkTestData_t *weapons, *data, *old_weapons, *old_data;
} wallFixture_t;

static float const wall_life = 250.0f; /* the fixture's Farm has no hit points */
static unitModification_t wall_tower_mods[] = {
    { .modID = MAKEFOURCC('u','h','p','m'), .type = mod_real, .data = (void *)&wall_life },
};
static unitData_t wall_units[] = {
    { .originalUnitID = MAKEFOURCC('h','h','o','u'), .newUnitID = MAKEFOURCC('h','0','0','3'), .numbeOfModifications = 1, .modifications = wall_tower_mods },
};

static void wall_begin(wallFixture_t *fix) {
    *fix = (wallFixture_t){ .mapinfo = { .num_userCreatedUnits = 1, .userCreatedUnits = wall_units } };
    reset_entities(); setup_test_world();
    fix->saved = level.mapinfo;
    fix->mapinfo.players[0] = level.mapinfo->players[0];
    fix->weapons = parse_slk_string(wall_weapons);
    fix->data = parse_slk_string(wall_data);
    fix->old_weapons = G_SetSLKRows("UnitWeapons", fix->weapons);
    fix->old_data = G_SetSLKRows("UnitData", fix->data);
    level.mapinfo = &fix->mapinfo;
    G_SetMapUnitOverrides(&fix->mapinfo);
}

static void wall_end(wallFixture_t *fix) {
    G_SetMapUnitOverrides(NULL);
    level.mapinfo = fix->saved;
    G_SetSLKRows("UnitWeapons", fix->old_weapons);
    G_SetSLKRows("UnitData", fix->old_data);
    free_slk_rows(fix->data);
    free_slk_rows(fix->weapons);
    reset_entities(); setup_test_world();
}

static void run_frames(uint32_t count) {
    level.started = level.scriptsStarted = true;
    FOR_LOOP(i, count) {
        level.time += FRAMETIME;
        globals.RunFrame();
    }
}

/* The referee where the wall stopped its move: idle, it acquires the tower on its own, and the swing raises
 * EVENT_PLAYER_UNIT_ATTACKED for the tower's owner with the referee as GetAttacker, though the hit kills the tower
 * (998 damage, as LTW 7's). The fixture's common.j lacked the constant, so no test could register the event. */
TEST(wc3_custom_maps, idle_referee_breaks_a_tower_and_raises_the_attacked_event) {
    wallFixture_t fix;
    bool ok;

    wall_begin(&fix);
    ok = run_test_jass(
        "globals\n"
        "    unit tower = null\n"
        "    unit referee = null\n"
        "    integer attacks = 0\n"
        "endglobals\n"
        "function Attacked takes nothing returns nothing\n"
        "    if GetAttacker() == referee and GetTriggerUnit() == tower then\n"
        "        set attacks = attacks + 1\n"
        "    endif\n"
        "endfunction\n"
        "function Check takes nothing returns nothing\n"
        "    call BJassAssert(attacks == 1, \"the tower's owner sees the one attack\")\n"
        "    call BJassAssert(GetWidgetLife(tower) <= 0.405, \"the tower is broken\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "    local trigger t = CreateTrigger()\n"
        "    set tower = CreateUnit(Player(0), 'h003', 256.0, 192.0, 270.0)\n"
        "    set referee = CreateUnit(Player(1), 'hfoo', 256.0, 64.0, 90.0)\n"
        "    call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ATTACKED, null)\n"
        "    call TriggerAddAction(t, function Attacked)\n"
        "endfunction\n");
    T_ASSERT(ok);
    run_frames(50);
    T_ASSERT(check_jass("Check"));
    wall_end(&fix);
}

#endif
