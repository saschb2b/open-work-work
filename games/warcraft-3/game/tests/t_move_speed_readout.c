#ifdef BZ_TESTS
/* The readouts of a unit's movement speed. The selected unit's armor tooltip says how fast it moves in a word: retail
 * 1.29.2's UI\MiscData.txt [InfoPanel] has the bounds (SpeedVerySlow=175, SpeedSlow=220, SpeedAverage=280,
 * SpeedFast=350) and GlobalStrings.fdf the words (MOVESPEEDVERYSLOW "Very Slow" .. MOVESPEEDVERYFAST "Very Fast").
 * The word was taken from unitinfo.MoveSpeed, the unmodified base, so a Slowed Footman still read "Average" while it
 * walked at 150. It now comes from the speed the unit moves at (unit_effective_speed: buffs, auras, items, limits).
 *
 * JASS GetUnitMoveSpeed stays the base that SetUnitMoveSpeed writes and the bonuses apply to: the retail scripts that
 * read it (Skibi's Castle TD lowers a unit's speed per hit with SetUnitMoveSpeed(u, GetUnitMoveSpeed(u) - 6)) only
 * keep a unit's speed when the getter returns what the setter stored, so a script's save, slow and restore leaves the
 * unit at the speed it had, also while a bonus is on it. */
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "../hud/hud_local.h"

bool run_test_jass(cstring_t src);
edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

#define ID_HFOO MAKEFOURCC('h','f','o','o')

/* Slow at its retail DataA 0.6; Endurance Aura's level 1 (AOae DataA 0.1) as a unit ability, under a non-stock alias
 * so the bonus comes from the row and not from a code the consumer knows. */
static char const readout_abilities[] =
    "ID;PWXL;N;EBB;Y3;X5\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"Area1\"\nC;Y1;X4;K\"DataA1\"\nC;Y1;X5;K\"levels\"\n"
    "C;Y2;X1;K\"Aslo\"\nC;Y2;X2;K\"Aslo\"\nC;Y2;X4;K0.6\nC;Y2;X5;K1\n"
    "C;Y3;X1;K\"AOr9\"\nC;Y3;X2;K\"AOae\"\nC;Y3;X3;K900\nC;Y3;X4;K0.1\nC;Y3;X5;K1\nE\n";

/* The [InfoPanel] bounds of retail's UI\MiscData.txt; a test may load other values over them. */
#define READOUT_MISC(fast) "[InfoPanel]\nSpeedVerySlow=175\nSpeedSlow=220\nSpeedAverage=280\nSpeedFast=" fast "\n"

/* One test's world: the ability rows, the stock speed limits, the Misc bounds, and the HUD frames the panel fills (the
 * fixture archive has no HUD FDF, so they are spawned as t_info_panel_attacks.c does). */
typedef struct {
    slkTestData_t *rows, *old;
    stbIniCache_t misc;
    SimpleInfoPanel_t simple;
    frameDef_t *attack2[5];
} readoutFix_t;

static void readout_misc(cstring_t text) {
    Stb_IniCacheFree(&game.config.misc);
    game.config.misc = (stbIniCache_t){0};
    T_ASSERT(Stb_IniCacheLoadBuffer(&game.config.misc, text));
}

static void readout_begin(readoutFix_t *fix) {
    frameDef_t **frames = (frameDef_t **)&hud.simple;
    reset_entities(); setup_test_world();
    fix->rows = parse_slk_string(readout_abilities);
    fix->old = G_SetSLKRows("AbilityData", fix->rows);
    game.constants.minUnitSpeed = 150.0f, game.constants.maxUnitSpeed = 400.0f;
    fix->misc = game.config.misc;
    game.config.misc = (stbIniCache_t){0};
    T_ASSERT(Stb_IniCacheLoadBuffer(&game.config.misc, READOUT_MISC("350")));
    game.clients[0].ps.number = 0, game.clients[0].connected = true;
    g_edicts[0].client = &game.clients[0];
    fix->simple = hud.simple;
    fix->attack2[0] = hud.attack2_icon, fix->attack2[1] = hud.attack2_icon_backdrop;
    fix->attack2[2] = hud.attack2_icon_level, fix->attack2[3] = hud.attack2_icon_label;
    fix->attack2[4] = hud.attack2_icon_value;
    FOR_LOOP(i, sizeof(hud.simple) / sizeof(frameDef_t *)) frames[i] = UI_Spawn(FT_FRAME, NULL);
    hud.simple.InfoPanelIconBackdrop = UI_Spawn(FT_TEXTURE, hud.simple.SimpleInfoPanelIconDamage);
    hud.simple.InfoPanelIconValue = UI_Spawn(FT_TEXT, hud.simple.SimpleInfoPanelIconDamage);
    hud.simple.InfoPanelIconLevel = UI_Spawn(FT_TEXT, hud.simple.SimpleInfoPanelIconDamage);
    hud.simple.InfoPanelIconBackdrop_2 = UI_Spawn(FT_TEXTURE, hud.simple.SimpleInfoPanelIconArmor);
    hud.simple.InfoPanelIconValue_2 = UI_Spawn(FT_TEXT, hud.simple.SimpleInfoPanelIconArmor);
    hud.simple.InfoPanelIconLevel_2 = UI_Spawn(FT_TEXT, hud.simple.SimpleInfoPanelIconArmor);
    hud.attack2_icon = UI_Spawn(FT_FRAME, NULL);
    hud.attack2_icon_backdrop = UI_Spawn(FT_TEXTURE, hud.attack2_icon);
    hud.attack2_icon_value = UI_Spawn(FT_TEXT, hud.attack2_icon);
    hud.attack2_icon_level = UI_Spawn(FT_TEXT, hud.attack2_icon);
    hud.attack2_icon_label = UI_Spawn(FT_TEXT, hud.attack2_icon);
}

static void readout_end(readoutFix_t *fix) {
    reset_entities();
    hud.simple = fix->simple;
    hud.attack2_icon = fix->attack2[0], hud.attack2_icon_backdrop = fix->attack2[1];
    hud.attack2_icon_level = fix->attack2[2], hud.attack2_icon_label = fix->attack2[3];
    hud.attack2_icon_value = fix->attack2[4];
    g_edicts[0].client = NULL;
    Stb_IniCacheFree(&game.config.misc);
    game.config.misc = fix->misc;
    G_SetSLKRows("AbilityData", fix->old);
    free_slk_rows(fix->rows);
    setup_test_world();
}

/* A Footman of player 0 through the spawn path, which copies the fixture's hfoo spd 270 into unitinfo.MoveSpeed. */
static edict_t *readout_footman(float x) { return unit_create(0, ID_HFOO, &(vec2_t){ x, 0 }, 0.0f); }

/* A unit of player 0 carrying Endurance Aura through its UnitAbilities row, as t_unit_speed_clamp.c gives one. */
static edict_t *readout_aura(float x) {
    static UnitAbilities_t const endurance = { .abilList = "AOr9" };
    edict_t *unit = alloc_test_unit(ID_HFOO, x, 0);
    unit->s.player = 0;
    unit->svflags |= SVF_MONSTER;
    unit->health.value = unit->health.max_value = 500;
    unit->data.UnitAbilities = &endurance;
    return unit;
}

/* The speed the unit walks at: unit_movedistance is its step per frame. */
static float readout_speed(edict_t *unit) { return unit_movedistance(unit) * (float)FRAMETIME / 10.0f; }

static void readout_ignore_write(pfWriteType_t type, void const *value) { (void)type, (void)value; }
static void readout_ignore_unicast(edict_t *ent) { (void)ent; }

/* Player 0 selects the unit; the panel goes through UI_SendInfoPanel. True when the armor tooltip says `word`. */
static bool readout_says(edict_t *unit, cstring_t word) {
    __typeof__(gi.Write) old_write = gi.Write;
    __typeof__(gi.unicast) old_unicast = gi.unicast;
    char line[64];
    cstring_t body;

    gi.Write = readout_ignore_write, gi.unicast = readout_ignore_unicast;
    UI_SendInfoPanel(&g_edicts[0], &unit, 1);
    gi.Write = old_write, gi.unicast = old_unicast;
    body = hud.simple.InfoPanelIconBackdrop_2->Ubertip;
    snprintf(line, sizeof(line), "Move Speed: %s", word);
    return body && strstr(body, line);
}

/* Slow takes the Footman from 270 ("Average": 220 to 280) to 150 (270 * 0.4 = 108, held at MinUnitSpeed), which is
 * below SpeedVerySlow; the panel said "Average" under it. */
TEST(wc3_move_speed_readout, slowed_footman_reads_very_slow) {
    readoutFix_t fix;
    edict_t *foot;

    readout_begin(&fix);
    foot = readout_footman(0);
    T_FEQ(readout_speed(foot), 270.0f, 0.01f);
    T_ASSERT(readout_says(foot, "Average"));
    T_ASSERT(unit_addstatus(foot, "Bslo", 1));
    T_FEQ(readout_speed(foot), 150.0f, 0.01f);
    T_ASSERT(readout_says(foot, "Very Slow"));
    T_ASSERT(!readout_says(foot, "Average"));
    readout_end(&fix);
}

/* Endurance Aura's 10% takes the Footman to 297, "Fast" (280 to 350); with a SpeedFast of 290 loaded over the stock
 * 350 the same Footman reads "Very Fast", so the bound is the data's. */
TEST(wc3_move_speed_readout, endurance_aura_reads_fast_by_the_data_bounds) {
    readoutFix_t fix;
    edict_t *foot;

    readout_begin(&fix);
    foot = readout_footman(0);
    T_ASSERT(readout_says(foot, "Average"));
    T_NOT_NULL(readout_aura(300));
    T_FEQ(S_EnduranceMoveBonus(foot), 0.1f, 0.001f);
    T_FEQ(readout_speed(foot), 297.0f, 0.01f);
    T_ASSERT(readout_says(foot, "Fast"));
    readout_misc(READOUT_MISC("290"));
    T_ASSERT(readout_says(foot, "Very Fast"));
    readout_end(&fix);
}

/* GetUnitMoveSpeed is the base with and without a bonus, and GetUnitDefaultMoveSpeed the type's spd. A script that
 * saves the speed, lowers it to 60% (162, inside 1.29.2's 150..400 a set speed is held to, t_set_unit_move_speed.c)
 * and restores it leaves the Footman under Endurance Aura moving at the 297 it had: a getter returning the 297 would
 * have stored it as the base, and the aura would then take the unit to 326.7. */
TEST(wc3_move_speed_readout, script_save_slow_restore_keeps_the_speed) {
    readoutFix_t fix;
    edict_t *foot, *plain;
    char src[2048];

    readout_begin(&fix);
    foot = readout_footman(0);
    plain = readout_footman(-1200);
    readout_aura(300);
    T_FEQ(readout_speed(foot), 297.0f, 0.01f);
    T_FEQ(readout_speed(plain), 270.0f, 0.01f);
    /* The script finds each Footman where the spawn put it (spawn clamps to the map and unsticks). */
    snprintf(src, sizeof(src),
        "globals\n"
        "  unit u = null\n"
        "  unit p = null\n"
        "endglobals\n"
        "function near takes real a, real b returns boolean\n"
        "  return a - b < 0.0001 and b - a < 0.0001\n"
        "endfunction\n"
        "function at takes real x, real y returns unit\n"
        "  local group g = CreateGroup()\n"
        "  call GroupEnumUnitsInRange(g, x, y, 16.0, null)\n"
        "  return FirstOfGroup(g)\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local real s\n"
        "  set u = at(%.1f, %.1f)\n"
        "  set p = at(%.1f, %.1f)\n"
        "  call BJassAssert(near(GetUnitMoveSpeed(p), 270.0), \"no bonus: the getter is the base\")\n"
        "  call BJassAssert(near(GetUnitMoveSpeed(u), 270.0), \"under the aura: the getter is still the base\")\n"
        "  call BJassAssert(near(GetUnitDefaultMoveSpeed(u), 270.0), \"the default is the type's spd\")\n"
        "  set s = GetUnitMoveSpeed(u)\n"
        "  call SetUnitMoveSpeed(u, s * 0.6)\n"
        "  call BJassAssert(near(GetUnitMoveSpeed(u), 162.0), \"the getter returns the set base\")\n"
        "  call SetUnitMoveSpeed(u, s)\n"
        "endfunction\n", foot->s.origin2.x, foot->s.origin2.y, plain->s.origin2.x, plain->s.origin2.y);
    T_ASSERT(run_test_jass(src));
    T_FEQ(foot->unitinfo.MoveSpeed, 270.0f, 0.001f);
    T_FEQ(readout_speed(foot), 297.0f, 0.01f);
    readout_end(&fix);
}
#endif
