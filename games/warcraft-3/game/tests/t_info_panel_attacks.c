#ifdef BZ_TESTS
/* The selected unit's info panel shows one damage block per attack the unit can use now, from the same weapsOn mask
 * combat reads, so a researched renw (Enable Weapons) adds a block; and the armor block follows a researched rart.
 * 1.29.2 rows: the Flying Machine (hgyr, weapsOn 1, attack 1 air 1d2+13, attack 2 ground 1d2+6) gains its bombs with
 * Flying Machine Bombs (Rhgb, renw 3); the Chimaera (echm, weapsOn 2: only the magic breath 1d17+66, the siege attack 1
 * 1d11+44 is off) gains it with Corrosive Breath (Recb, renw 3); the Burrow (otrb, defType large) turns Fortified with
 * Reinforced Defenses (Rorb, rart 1). Rnw2 is a non-stock renw 2 on the non-stock hgy2 (weapsOn 3), so the
 * first block shows attack 2 alone, and no test passes on a stock mask or a stock slot.
 *
 * The fixture archive has no HUD FDF: the test spawns the SimpleInfoPanel frames the panel fills, with the damage and
 * armor blocks' children under their roots, and records the texts the game writes to the client. */
#include "test.h"
#include "../g_local.h"
#include "../hud/hud_local.h"

void setup_test_world(void);
void reset_entities(void);
slkTestData_t *parse_slk_string(char const *slk_text);
void free_slk_rows(slkTestData_t *rows);

#define ID_HGYR MAKEFOURCC('h','g','y','r')
#define ID_HGY2 MAKEFOURCC('h','g','y','2')
#define ID_ECHM MAKEFOURCC('e','c','h','m')
#define ID_OTRB MAKEFOURCC('o','t','r','b')
#define ID_RHGB MAKEFOURCC('R','h','g','b')
#define ID_RECB MAKEFOURCC('R','e','c','b')
#define ID_RORB MAKEFOURCC('R','o','r','b')
#define ID_RNW2 MAKEFOURCC('R','n','w','2')

static char const panel_upgrades[] =
    "ID;PWXL;N;EBB;Y5;X6\n"
    "C;Y1;X1;K\"upgradeid\"\nC;Y1;X2;K\"maxlevel\"\nC;Y1;X3;K\"used\"\n"
    "C;Y1;X4;K\"effect1\"\nC;Y1;X5;K\"base1\"\nC;Y1;X6;K\"mod1\"\n"
    "C;Y2;X1;K\"Rhgb\"\nC;Y2;X2;K1\nC;Y2;X3;K1\nC;Y2;X4;K\"renw\"\nC;Y2;X5;K3\nC;Y2;X6;K\"-\"\n"
    "C;Y3;X1;K\"Recb\"\nC;Y3;X2;K1\nC;Y3;X3;K1\nC;Y3;X4;K\"renw\"\nC;Y3;X5;K3\nC;Y3;X6;K\"-\"\n"
    "C;Y4;X1;K\"Rorb\"\nC;Y4;X2;K1\nC;Y4;X3;K1\nC;Y4;X4;K\"rart\"\nC;Y4;X5;K1\nC;Y4;X6;K\"-\"\n"
    "C;Y5;X1;K\"Rnw2\"\nC;Y5;X2;K1\nC;Y5;X3;K1\nC;Y5;X4;K\"renw\"\nC;Y5;X5;K2\nC;Y5;X6;K\"-\"\nE\n";

static char const panel_weapons[] =
    "ID;PWXL;N;EBB;Y5;X21\n"
    "C;Y1;X1;K\"unitWeapID\"\nC;Y1;X2;K\"weapsOn\"\nC;Y1;X3;K\"acquire\"\n"
    "C;Y1;X4;K\"targs1\"\nC;Y1;X5;K\"atkType1\"\nC;Y1;X6;K\"weapTp1\"\nC;Y1;X7;K\"rangeN1\"\nC;Y1;X8;K\"cool1\"\n"
    "C;Y1;X9;K\"dice1\"\nC;Y1;X10;K\"sides1\"\nC;Y1;X11;K\"dmgplus1\"\nC;Y1;X12;K\"showUI1\"\n"
    "C;Y1;X13;K\"targs2\"\nC;Y1;X14;K\"atkType2\"\nC;Y1;X15;K\"weapTp2\"\nC;Y1;X16;K\"rangeN2\"\nC;Y1;X17;K\"cool2\"\n"
    "C;Y1;X18;K\"dice2\"\nC;Y1;X19;K\"sides2\"\nC;Y1;X20;K\"dmgplus2\"\nC;Y1;X21;K\"showUI2\"\n"
    "C;Y2;X1;K\"hgyr\"\nC;Y2;X2;K1\nC;Y2;X3;K500\n"
    "C;Y2;X4;K\"air\"\nC;Y2;X5;K\"pierce\"\nC;Y2;X6;K\"instant\"\nC;Y2;X7;K500\nC;Y2;X8;K2\n"
    "C;Y2;X9;K1\nC;Y2;X10;K2\nC;Y2;X11;K13\nC;Y2;X12;K1\n"
    "C;Y2;X13;K\"ground,structure,debris,item,ward\"\nC;Y2;X14;K\"siege\"\nC;Y2;X15;K\"missile\"\nC;Y2;X16;K100\n"
    "C;Y2;X17;K2.5\nC;Y2;X18;K1\nC;Y2;X19;K2\nC;Y2;X20;K6\nC;Y2;X21;K1\n"
    "C;Y3;X1;K\"hgy2\"\nC;Y3;X2;K3\nC;Y3;X3;K500\n"
    "C;Y3;X4;K\"air\"\nC;Y3;X5;K\"pierce\"\nC;Y3;X6;K\"instant\"\nC;Y3;X7;K500\nC;Y3;X8;K2\n"
    "C;Y3;X9;K2\nC;Y3;X10;K3\nC;Y3;X11;K20\nC;Y3;X12;K1\n"
    "C;Y3;X13;K\"ground,structure,debris,item,ward\"\nC;Y3;X14;K\"normal\"\nC;Y3;X15;K\"missile\"\nC;Y3;X16;K150\n"
    "C;Y3;X17;K2.5\nC;Y3;X18;K3\nC;Y3;X19;K4\nC;Y3;X20;K30\nC;Y3;X21;K1\n"
    "C;Y4;X1;K\"echm\"\nC;Y4;X2;K2\nC;Y4;X3;K900\n"
    "C;Y4;X4;K\"structure,debris\"\nC;Y4;X5;K\"siege\"\nC;Y4;X6;K\"missile\"\nC;Y4;X7;K850\nC;Y4;X8;K2.5\n"
    "C;Y4;X9;K1\nC;Y4;X10;K11\nC;Y4;X11;K44\nC;Y4;X12;K1\n"
    "C;Y4;X13;K\"ground,item,ward,structure,debris\"\nC;Y4;X14;K\"magic\"\nC;Y4;X15;K\"msplash\"\nC;Y4;X16;K450\n"
    "C;Y4;X17;K2.5\nC;Y4;X18;K1\nC;Y4;X19;K17\nC;Y4;X20;K66\nC;Y4;X21;K1\n"
    "C;Y5;X1;K\"otrb\"\nC;Y5;X2;K0\nE\n";

static char const panel_balance[] =
    "ID;PWXL;N;EBB;Y5;X7\n"
    "C;Y1;X1;K\"unitBalanceID\"\nC;Y1;X2;K\"realHP\"\nC;Y1;X3;K\"spd\"\nC;Y1;X4;K\"isbldg\"\n"
    "C;Y1;X5;K\"defType\"\nC;Y1;X6;K\"realdef\"\nC;Y1;X7;K\"upgrades\"\n"
    "C;Y2;X1;K\"hgyr\"\nC;Y2;X2;K200\nC;Y2;X3;K400\nC;Y2;X4;K0\nC;Y2;X5;K\"medium\"\nC;Y2;X6;K1\n"
    "C;Y2;X7;K\"Rhar,Rhra,Rhgb,Rhfc,Rguv\"\n"
    "C;Y3;X1;K\"hgy2\"\nC;Y3;X2;K200\nC;Y3;X3;K400\nC;Y3;X4;K0\nC;Y3;X5;K\"medium\"\nC;Y3;X6;K1\nC;Y3;X7;K\"Rnw2\"\n"
    "C;Y4;X1;K\"echm\"\nC;Y4;X2;K1000\nC;Y4;X3;K250\nC;Y4;X4;K0\nC;Y4;X5;K\"large\"\nC;Y4;X6;K2\n"
    "C;Y4;X7;K\"Resw,Rerh,Recb,Reuv\"\n"
    "C;Y5;X1;K\"otrb\"\nC;Y5;X2;K1000\nC;Y5;X3;K0\nC;Y5;X4;K1\nC;Y5;X5;K\"large\"\nC;Y5;X6;K5\n"
    "C;Y5;X7;K\"Rosp,Rorb,Rgfo\"\nE\n";

static char const panel_data[] =
    "ID;PWXL;N;EBB;Y5;X3\n"
    "C;Y1;X1;K\"unitID\"\nC;Y1;X2;K\"targType\"\nC;Y1;X3;K\"movetp\"\n"
    "C;Y2;X1;K\"hgyr\"\nC;Y2;X2;K\"air\"\nC;Y2;X3;K\"fly\"\n"
    "C;Y3;X1;K\"hgy2\"\nC;Y3;X2;K\"air\"\nC;Y3;X3;K\"fly\"\n"
    "C;Y4;X1;K\"echm\"\nC;Y4;X2;K\"air\"\nC;Y4;X3;K\"fly\"\n"
    "C;Y5;X1;K\"otrb\"\nC;Y5;X2;K\"structure\"\nC;Y5;X3;K\"_\"\nE\n";

static char const panel_ui[] =
    "ID;PWXL;N;EBB;Y5;X4\n"
    "C;Y1;X1;K\"unitUIID\"\nC;Y1;X2;K\"file\"\nC;Y1;X3;K\"modelScale\"\nC;Y1;X4;K\"scale\"\n"
    "C;Y2;X1;K\"hgyr\"\nC;Y2;X2;K\"Units\\Creeps\\Medivh\\Medivh.mdx\"\nC;Y2;X3;K1\nC;Y2;X4;K1\n"
    "C;Y3;X1;K\"hgy2\"\nC;Y3;X2;K\"Units\\Creeps\\Medivh\\Medivh.mdx\"\nC;Y3;X3;K1\nC;Y3;X4;K1\n"
    "C;Y4;X1;K\"echm\"\nC;Y4;X2;K\"Units\\Creeps\\Medivh\\Medivh.mdx\"\nC;Y4;X3;K1\nC;Y4;X4;K1\n"
    "C;Y5;X1;K\"otrb\"\nC;Y5;X2;K\"Units\\Creeps\\Medivh\\Medivh.mdx\"\nC;Y5;X3;K1\nC;Y5;X4;K1\nE\n";

/* The five tables a test replaces with what was there before, and the HUD bindings it replaces with spawned frames. */
typedef struct {
    slkTestData_t *rows[5], *old[5];
    SimpleInfoPanel_t simple;
    frameDef_t *attack2[5];
} panelFixture_t;

static cstring_t const panel_tables[5] = { "UpgradeData", "UnitWeapons", "UnitBalance", "UnitData", "UnitUI" };
static char const *const panel_texts[5] = { panel_upgrades, panel_weapons, panel_balance, panel_data, panel_ui };

/* Texts of the frames the panel writes, in write order. */
static char panel_written[64][160];
static uint32_t panel_written_count;

static void panel_capture_write(pfWriteType_t type, void const *value) {
    uiFrame_t const *frame = value;
    if (type != PF_UIFRAME || !frame || !frame->text || panel_written_count >= 64) return;
    strlcpy(panel_written[panel_written_count++], frame->text, sizeof(panel_written[0]));
}
static void panel_ignore_unicast(edict_t *ent) { (void)ent; }

static bool panel_was_written(cstring_t text) {
    FOR_LOOP(i, panel_written_count) if (!strcmp(panel_written[i], text)) return true;
    return false;
}

/* Every SimpleInfoPanel binding gets a frame; the two damage blocks and the armor block get theirs as children of
 * their roots, which is what UI_WriteFrameWithChildren sends. */
static void panel_begin(panelFixture_t *fix) {
    frameDef_t **frames = (frameDef_t **)&hud.simple;
    reset_entities(); setup_test_world();
    FOR_LOOP(i, 5) {
        fix->rows[i] = parse_slk_string(panel_texts[i]);
        fix->old[i] = G_SetSLKRows(panel_tables[i], fix->rows[i]);
    }
    FOR_LOOP(i, 2) {
        game.clients[i].ps.number = i;
        game.clients[i].connected = true;
        memset(game.clients[i].tech, 0, sizeof(game.clients[i].tech));
    }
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

static void panel_end(panelFixture_t *fix) {
    reset_entities();
    hud.simple = fix->simple;
    hud.attack2_icon = fix->attack2[0], hud.attack2_icon_backdrop = fix->attack2[1];
    hud.attack2_icon_level = fix->attack2[2], hud.attack2_icon_label = fix->attack2[3];
    hud.attack2_icon_value = fix->attack2[4];
    g_edicts[0].client = NULL;
    FOR_LOOP(i, 2) memset(game.clients[i].tech, 0, sizeof(game.clients[i].tech));
    FOR_LOOP(i, 5) {
        G_SetSLKRows(panel_tables[i], fix->old[i]);
        free_slk_rows(fix->rows[i]);
    }
    setup_test_world();
}

/* Player 0 selects the unit: the panel goes through UI_SendInfoPanel and the texts it writes are recorded. The block
 * values are cleared first, so a block the panel does not write keeps no text from an earlier send. */
static void panel_send(edict_t *unit) {
    __typeof__(gi.Write) old_write = gi.Write;
    __typeof__(gi.unicast) old_unicast = gi.unicast;
    UI_SetText(hud.simple.InfoPanelIconValue, "%s", "");
    UI_SetText(hud.attack2_icon_value, "%s", "");
    panel_written_count = 0;
    gi.Write = panel_capture_write, gi.unicast = panel_ignore_unicast;
    UI_SendInfoPanel(&g_edicts[0], &unit, 1);
    gi.Write = old_write, gi.unicast = old_unicast;
}

static edict_t *panel_unit(uint32_t id, float x) { return unit_create(0, id, &(vec2_t){ x, 0 }, 270.0f); }

/* Flying Machine Bombs: one block, the air attack's 14 - 15, before it; after it a second block with the bombs'
 * 7 - 8 from attack 2, as combat can now use them. */
TEST(wc3_info_panel_attacks, flying_machine_bombs_add_the_second_damage_block) {
    panelFixture_t fix;
    edict_t *gyro;

    panel_begin(&fix);
    gyro = panel_unit(ID_HGYR, 0);
    T_ASSERT(gyro != NULL);
    if (gyro) {
        panel_send(gyro);
        T_STREQ(hud.simple.InfoPanelIconValue->Text, "14 - 15");
        T_ASSERT(panel_was_written("14 - 15"));
        T_ASSERT(!panel_was_written("7 - 8"));
        T_STREQ(hud.attack2_icon_value->Text, "");

        G_SetPlayerTechResearched(&game.clients[0], ID_RHGB, 1);
        T_ASSERT(S_UnitAttackSlotEnabled(gyro, 1));
        panel_send(gyro);
        T_STREQ(hud.simple.InfoPanelIconValue->Text, "14 - 15");
        T_STREQ(hud.attack2_icon_value->Text, "7 - 8");
        T_ASSERT(panel_was_written("14 - 15"));
        T_ASSERT(panel_was_written("7 - 8"));
    }
    panel_end(&fix);
}

/* Corrosive Breath: the Chimaera's siege attack 1 is off until it, so its one block is the breath's 67 - 83 from
 * attack 2, in the first place; researched, the siege 45 - 55 comes first and the breath second. */
TEST(wc3_info_panel_attacks, corrosive_breath_adds_the_siege_block_before_the_breath) {
    panelFixture_t fix;
    edict_t *chimaera;

    panel_begin(&fix);
    chimaera = panel_unit(ID_ECHM, 0);
    T_ASSERT(chimaera != NULL);
    if (chimaera) {
        panel_send(chimaera);
        T_STREQ(hud.simple.InfoPanelIconValue->Text, "67 - 83");
        T_STREQ(hud.attack2_icon_value->Text, "");
        T_ASSERT(!panel_was_written("45 - 55"));

        G_SetPlayerTechResearched(&game.clients[0], ID_RECB, 1);
        panel_send(chimaera);
        T_STREQ(hud.simple.InfoPanelIconValue->Text, "45 - 55");
        T_STREQ(hud.attack2_icon_value->Text, "67 - 83");
    }
    panel_end(&fix);
}

/* A non-stock renw 2 on a unit with both attacks on leaves attack 2 alone: one block, attack 2's 33 - 42. */
TEST(wc3_info_panel_attacks, research_turning_attack_1_off_leaves_one_block_of_attack_2) {
    panelFixture_t fix;
    edict_t *unit;

    panel_begin(&fix);
    unit = panel_unit(ID_HGY2, 0);
    T_ASSERT(unit != NULL);
    if (unit) {
        panel_send(unit);
        T_STREQ(hud.simple.InfoPanelIconValue->Text, "22 - 26");
        T_STREQ(hud.attack2_icon_value->Text, "33 - 42");

        G_SetPlayerTechResearched(&game.clients[0], ID_RNW2, 1);
        panel_send(unit);
        T_STREQ(hud.simple.InfoPanelIconValue->Text, "33 - 42");
        T_STREQ(hud.attack2_icon_value->Text, "");
        T_ASSERT(!panel_was_written("22 - 26"));
    }
    panel_end(&fix);
}

/* A custom Hero whose Strength, Agility and Intelligence are all 0 is a Hero by its uppercase id. 1.29.2 shows it the
 * whole Hero panel: proper name, level bar and attributes of 0 (tools/parity/probes/info-panel-slot.j, issue #2870).
 * It got the panel of an ordinary unit. The current Strength is set apart from 0, so its text is found. */
TEST(wc3_info_panel_attacks, a_hero_without_attributes_keeps_the_hero_panel) {
    panelFixture_t fix;
    edict_t *hero;

    panel_begin(&fix);
    hud.simple.InfoPanelIconHeroStrengthValue = UI_Spawn(FT_TEXT, hud.simple.SimpleInfoPanelIconHero);
    hero = panel_unit(ID_HGYR, 0);
    T_ASSERT(hero != NULL);
    if (hero) {
        T_EQ(hero->data.UnitBalance->strength + hero->data.UnitBalance->agility +
             hero->data.UnitBalance->intelligence, 0);
        hero->unit_state->hero.str = 8822;
        panel_send(hero);
        T_ASSERT(!panel_was_written("8822"));
        hero->class_id = MAKEFOURCC('H','g','y','r');
        T_ASSERT(G_UnitIsHero(hero));
        panel_send(hero);
        T_ASSERT(panel_was_written("8822"));
    }
    panel_end(&fix);
}

/* Reinforced Defenses: the selected Burrow's armor block reads Heavy before it and Fortified after it, in the icon's
 * type and in its tooltip. */
TEST(wc3_info_panel_attacks, reinforced_defenses_shows_the_burrow_fortified) {
    panelFixture_t fix;
    edict_t *burrow;

    panel_begin(&fix);
    burrow = panel_unit(ID_OTRB, 0);
    T_ASSERT(burrow != NULL);
    if (burrow) {
        panel_send(burrow);
        T_NOT_NULL(hud.simple.InfoPanelIconBackdrop_2->Ubertip);
        if (hud.simple.InfoPanelIconBackdrop_2->Ubertip)
            T_ASSERT(strstr(hud.simple.InfoPanelIconBackdrop_2->Ubertip, "Heavy") != NULL);

        G_SetPlayerTechResearched(&game.clients[0], ID_RORB, 1);
        panel_send(burrow);
        T_NOT_NULL(hud.simple.InfoPanelIconBackdrop_2->Ubertip);
        if (hud.simple.InfoPanelIconBackdrop_2->Ubertip) {
            T_ASSERT(strstr(hud.simple.InfoPanelIconBackdrop_2->Ubertip, "Fortified") != NULL);
            T_ASSERT(strstr(hud.simple.InfoPanelIconBackdrop_2->Ubertip, "Heavy") == NULL);
        }
    }
    panel_end(&fix);
}

/* The places of the icons beside and below the attacks (tools/parity/probes/info-panel-slot.j, info-panel-gold.j,
 * issue #2894): which texts the panel writes and where the icon's wrapper sits, as column and row. */
typedef struct {
    cstring_t name;
    uint32_t id;       // hgyr: one attack, hgy2: two, otrb: none
    bool building;
    uint32_t food, gold;
    cstring_t armor_at, food_at, gold_at; // "left 1" ... "right 2"; NULL: not written
} panelPlace_t;

static cstring_t panel_place(frameDef_t const *wrap) {
    static cstring_t const places[2][2] = { { "left 1", "left 2" }, { "right 1", "right 2" } };
    return places[wrap->SetPoint.x > 0.05f][wrap->SetPoint.y < -0.05f];
}

/* Compares "unit: icon place", so a failure names the row. */
static void panel_check_place(cstring_t unit, cstring_t icon, cstring_t text, frameDef_t const *wrap, cstring_t want) {
    char got[96], expected[96];
    bool const written = !text || panel_was_written(text);
    snprintf(got, sizeof(got), "%s: %s %s", unit, icon, written ? panel_place(wrap) : "not shown");
    snprintf(expected, sizeof(expected), "%s: %s %s", unit, icon, want ? want : "not shown");
    T_STREQ(got, expected);
}

TEST(wc3_info_panel_attacks, food_gold_and_armor_never_share_a_place) {
    static panelPlace_t const rows[] = {
        { "two attacks and food", ID_HGY2, true, 4711, 0, "left 2", "right 2", NULL },
        { "one attack and food", ID_HGYR, true, 4711, 0, "left 2", "right 1", NULL },
        { "a Farm", ID_OTRB, true, 4711, 0, "left 1", "right 1", NULL },
        { "a Farm with gold", ID_OTRB, true, 4711, 5000, "left 2", "right 2", "left 1" },
        { "a Gold Mine", ID_OTRB, true, 0, 5000, "left 2", NULL, "left 1" },
        { "a unit's food is not shown", ID_HGYR, false, 4711, 0, "left 2", NULL, NULL },
        { "a unit with gold", ID_OTRB, false, 0, 5000, "left 2", NULL, "left 1" },
        /* 1.29.2 draws this gold over the damage, top left. */
        { "an attack and gold", ID_HGYR, true, 0, 5000, "left 2", NULL, "right 1" },
        { "an attack, food and gold", ID_HGYR, true, 4711, 5000, "left 2", "right 1", "right 2" },
        { "every place taken", ID_HGY2, true, 4711, 5000, "left 2", "right 2", NULL },
    };
    panelFixture_t fix;

    panel_begin(&fix);
    hud.simple.InfoPanelIconValue_4 = UI_Spawn(FT_TEXT, hud.simple.SimpleInfoPanelIconFood);
    hud.simple.InfoPanelIconValue_5 = UI_Spawn(FT_TEXT, hud.simple.SimpleInfoPanelIconGold);
    FOR_LOOP(i, sizeof(rows) / sizeof(rows[0])) {
        edict_t *unit = panel_unit(rows[i].id, 0);
        UnitBalance_t balance;
        T_ASSERT(unit != NULL);
        if (!unit) continue;
        balance = *unit->data.UnitBalance;
        balance.foodMade = rows[i].food;
        unit->data.UnitBalance = &balance;
        unit->resources = rows[i].gold;
        if (rows[i].building) unit->s.flags |= EF_BUILDING;
        else unit->s.flags &= ~EF_BUILDING;
        panel_send(unit);
        panel_check_place(rows[i].name, "armor", NULL, &hud.armor, rows[i].armor_at);
        panel_check_place(rows[i].name, "food", "4711", &hud.food, rows[i].food_at);
        panel_check_place(rows[i].name, "gold", "5000", &hud.gold, rows[i].gold_at);
        G_FreeEdict(unit);
    }
    panel_end(&fix);
}

/* The next server frame's look at the selection of player 0, with the texts it writes recorded. */
static void panel_next_frame(void) {
    __typeof__(gi.Write) old_write = gi.Write;
    __typeof__(gi.unicast) old_unicast = gi.unicast;
    panel_written_count = 0;
    gi.Write = panel_capture_write, gi.unicast = panel_ignore_unicast;
    G_RefreshInfoPanel(&g_edicts[0]);
    gi.Write = old_write, gi.unicast = old_unicast;
}

/* #3306: a Haunted or Entangled Gold Mine shows its gold, an enemy's too, and the number follows the mine while it is
 * selected (tools/parity/probes/input-mine-gold.j). Ours showed none on such a mine and wrote a plain Gold Mine's once.
 * The gold is its own, not that of the mine it hides (#3214). */
TEST(wc3_info_panel_attacks, a_mines_gold_counts_down_and_shows_on_what_stands_over_it) {
    static UnitAbilities_t const gold_mine = { .abilList = "Agld" };
    panelFixture_t fix;
    mineOverlay_t *ovl;
    edict_t *shown[2];

    panel_begin(&fix);
    hud.simple.InfoPanelIconValue_5 = UI_Spawn(FT_TEXT, hud.simple.SimpleInfoPanelIconGold);
    FOR_LOOP(i, 2) shown[i] = panel_unit(ID_OTRB, 400.0f * i);
    shown[0]->data.UnitAbilities = &gold_mine;
    shown[1]->s.player = 1;
    ovl = G_AddMineOverlay(shown[1]);
    ovl->parent = shown[0], ovl->parent_spawn_time = shown[0]->spawn_time;
    FOR_LOOP(i, 2) {
        shown[i]->resources = 5000;
        G_SelectEntity(&game.clients[0], shown[i]);
        panel_next_frame();
        T_ASSERT(panel_was_written("5000"));
        panel_next_frame();
        T_EQ(panel_written_count, 0u);
        shown[i]->resources = 4990;
        panel_next_frame();
        T_ASSERT(panel_was_written("4990"));
        panel_next_frame();
        T_EQ(panel_written_count, 0u);
        G_DeselectEntity(&game.clients[0], shown[i]);
    }
    panel_end(&fix);
}

/* A Hero's attributes fill the right column: 1.29.2 shows its first attack alone and no food or gold. */
TEST(wc3_info_panel_attacks, a_hero_shows_one_attack_beside_its_attributes) {
    panelFixture_t fix;
    UnitBalance_t balance;
    edict_t *hero;

    panel_begin(&fix);
    hud.simple.InfoPanelIconValue_4 = UI_Spawn(FT_TEXT, hud.simple.SimpleInfoPanelIconFood);
    hud.simple.InfoPanelIconValue_5 = UI_Spawn(FT_TEXT, hud.simple.SimpleInfoPanelIconGold);
    hud.simple.InfoPanelIconHeroStrengthValue = UI_Spawn(FT_TEXT, hud.simple.SimpleInfoPanelIconHero);
    hero = panel_unit(ID_HGY2, 0);
    T_ASSERT(hero != NULL);
    if (hero) {
        balance = *hero->data.UnitBalance;
        balance.strength = 22, balance.agility = 13, balance.intelligence = 17;
        balance.foodMade = 4711;
        hero->class_id = MAKEFOURCC('H','g','y','2');
        hero->data.UnitBalance = &balance;
        hero->unit_state->hero.str = 8822;
        hero->resources = 5000;
        panel_send(hero);
        T_ASSERT(panel_was_written("22 - 26"));
        T_ASSERT(panel_was_written("8822"));
        T_ASSERT(!panel_was_written("33 - 42"));
        T_ASSERT(!panel_was_written("4711"));
        T_ASSERT(!panel_was_written("5000"));
    }
    panel_end(&fix);
}
#endif
