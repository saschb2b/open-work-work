/*
 * t_hero_skill_submenu.c - Hero Skills learn submenu (ui_selectskill, #2774): colliding Researchbuttonpos cells,
 * Cancel reservation, omitted Researchart/Researchbuttonpos on custom w3a hero skills, unregistered-base research
 * tooltip overrides, and sibling custom hero skills sharing one base ability (e.g. ANcl). Measured in 1.29.2.
 */
#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "../hud/hud_local.h"
#include "../script/jass_ability_presentation.h"
#include "common/ui_command_grid.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void ui_selectskill(gameClient_t *client);

#define HSS(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define HSS_MAX_BUTTONS 16 // command buttons captured from one ui_selectskill write

typedef struct {
    int slot;         /* 0-based cell (y * 4 + x), or -1 if unmapped */
    color32_t color;
    uint32_t tex_index;
    uint8_t hotkey;
    char onclick[64];
    char tooltip[256];
} hssButton_t;

static hssButton_t hss_buttons[HSS_MAX_BUTTONS];
static uint32_t hss_button_count;
static uint32_t hss_probe_calls;

static void hss_capture_write(pfWriteType_t type, void const *value) {
    uiFrame_t const *frame = value;
    int slot;
    if (type != PF_UIFRAME || !frame || frame->flags.type != FT_COMMANDBUTTON || hss_button_count >= HSS_MAX_BUTTONS)
        return;
    slot = UI_CommandSlot(frame);
    hssButton_t *dst = &hss_buttons[hss_button_count++];
    *dst = MAKE(hssButton_t, .slot = slot > 0 ? slot - 1 : -1, .color = frame->color, .tex_index = frame->tex.index,
                .hotkey = frame->hotkey);
    if (frame->onclick) strlcpy(dst->onclick, frame->onclick, sizeof(dst->onclick));
    if (frame->tooltip) strlcpy(dst->tooltip, frame->tooltip, sizeof(dst->tooltip));
}

static int hss_image_index(cstring_t name) { return name && *name ? 1 : 0; }

static bool hss_probe_asset(cstring_t path, gameAssetMode_t mode, gameAssetIO_t *io) {
    (void)path, (void)io;
    if (mode == GAME_ASSET_PROBE) hss_probe_calls++;
    return false;
}

static char const hss_slk[] =
    "ID;PWXL;N;EBB;Y11;X6\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"hero\"\nC;Y1;X4;K\"levels\"\nC;Y1;X5;K\"reqLevel\"\nC;Y1;X6;K\"levelSkip\"\n"
    "C;Y2;X1;K\"AEsf\"\nC;Y2;X2;K\"AEsf\"\nC;Y2;X3;K\"1\"\nC;Y2;X4;K\"1\"\nC;Y2;X5;K\"6\"\nC;Y2;X6;K\"0\"\n"
    "C;Y3;X1;K\"AEtq\"\nC;Y3;X2;K\"AEtq\"\nC;Y3;X3;K\"1\"\nC;Y3;X4;K\"1\"\nC;Y3;X5;K\"6\"\nC;Y3;X6;K\"0\"\n"
    "C;Y4;X1;K\"AOvd\"\nC;Y4;X2;K\"AOvd\"\nC;Y4;X3;K\"1\"\nC;Y4;X4;K\"1\"\nC;Y4;X5;K\"6\"\nC;Y4;X6;K\"0\"\n"
    "C;Y5;X1;K\"ANst\"\nC;Y5;X2;K\"ANst\"\nC;Y5;X3;K\"1\"\nC;Y5;X4;K\"1\"\nC;Y5;X5;K\"6\"\nC;Y5;X6;K\"0\"\n"
    "C;Y6;X1;K\"AHhb\"\nC;Y6;X2;K\"AHhb\"\nC;Y6;X3;K\"1\"\nC;Y6;X4;K\"3\"\nC;Y6;X5;K\"1\"\nC;Y6;X6;K\"2\"\n"
    "C;Y7;X1;K\"Ablo\"\nC;Y7;X2;K\"Ablo\"\nC;Y7;X3;K\"0\"\nC;Y7;X4;K\"1\"\nC;Y7;X5;K\"0\"\nC;Y7;X6;K\"0\"\n"
    "C;Y8;X1;K\"AIhb\"\nC;Y8;X2;K\"AIha\"\nC;Y8;X3;K\"0\"\nC;Y8;X4;K\"1\"\nC;Y8;X5;K\"0\"\nC;Y8;X6;K\"0\"\n"
    "C;Y9;X1;K\"ACac\"\nC;Y9;X2;K\"AOac\"\nC;Y9;X3;K\"0\"\nC;Y9;X4;K\"1\"\nC;Y9;X5;K\"0\"\nC;Y9;X6;K\"0\"\n"
    "C;Y10;X1;K\"ANcl\"\nC;Y10;X2;K\"ANcl\"\nC;Y10;X3;K\"1\"\nC;Y10;X4;K\"3\"\nC;Y10;X5;K\"1\"\nC;Y10;X6;K\"0\"\n"
    "C;Y11;X1;K\"Aamk\"\nC;Y11;X2;K\"Aamk\"\nC;Y11;X3;K\"1\"\nC;Y11;X4;K\"4\"\nC;Y11;X5;K\"1\"\nC;Y11;X6;K\"0\"\nE\n";

static cstring_t const hss_ini =
    "[CmdCancel]\nArt=Cancel.blp\nButtonpos=3,2\n"
    "[AEsf]\nArt=Starfall.blp\nResearchart=Starfall.blp\nResearchbuttonpos=3,0\nResearchtip=Learn Starfall\n"
    "[AEtq]\nArt=Tranquility.blp\nResearchart=Tranquility.blp\nResearchbuttonpos=3,0\nResearchtip=Learn Tranquility\n"
    "[AOvd]\nArt=Voodoo.blp\nResearchart=Voodoo.blp\nResearchbuttonpos=3,0\nResearchtip=Learn Voodoo\n"
    "[ANst]\nArt=Stampede.blp\nResearchart=Stampede.blp\nResearchbuttonpos=3,0\nResearchtip=Learn Stampede\n"
    "[AHhb]\nArt=HolyLight.blp\nResearchart=HolyLight.blp\nResearchbuttonpos=0,0\nResearchtip=Learn Holy Light\n"
    "[Ablo]\nArt=Bloodlust.blp\nName=Bloodlust\n"
    "[AIhb]\nArt=ItemHeal.blp\nName=Item Area Healing\n"
    "[ACac]\nArt=CommandAura.blp\nName=Command Aura\n"
    "[ANcl]\nArt=DeathPact.blp\nName=Channel\n"
    "[Aamk]\nArt=StatUp.blp\nResearchart=StatUp.blp\nResearchbuttonpos=3,1\nResearchtip=Learn Attribute Bonus\n";

static void hss_capture_menu(edict_t *hero) {
    void (*old_write)(pfWriteType_t, void const *) = gi.Write;
    bool (*old_access)(cstring_t, gameAssetMode_t, gameAssetIO_t *) = gi.AccessAsset;
    int (*old_image_index)(cstring_t) = game_test_media.ImageIndex;
    gameClient_t *old_ui = ui_current_client, *client = &game.clients[0];
    bool const old_connected = client->connected;
    uint32_t const old_player = client->ps.number;
    edict_t *clent = &g_edicts[0];
    bool const old_inuse = clent->inuse;
    gameClient_t *old_client = clent->client;

    client->connected = true, client->ps.number = 0;
    clent->inuse = true, clent->client = client;
    hero->s.player = 0;
    G_SelectEntity(client, hero);
    memset(hss_buttons, 0, sizeof(hss_buttons));
    hss_button_count = 0, hss_probe_calls = 0;
    gi.Write = hss_capture_write;
    gi.AccessAsset = hss_probe_asset;
    game_test_media.ImageIndex = hss_image_index;
    UI_SetCurrentClient(client);
    ui_selectskill(client);

    G_DeselectEntity(client, hero);
    UI_SetCurrentClient(old_ui);
    gi.Write = old_write;
    gi.AccessAsset = old_access;
    game_test_media.ImageIndex = old_image_index;
    client->connected = old_connected, client->ps.number = old_player;
    clent->inuse = old_inuse, clent->client = old_client;
}

static hssButton_t const *hss_find_click(cstring_t needle) {
    FOR_LOOP(i, hss_button_count)
        if (strstr(hss_buttons[i].onclick, needle)) return &hss_buttons[i];
    return NULL;
}

TEST(wc3_hero_skill_submenu, colliding_research_positions_spread_forward_then_back_around_cancel) {
    unitModification_t m0[] = {
        { HSS('a','r','l','v'), mod_int, 0, 0, &(int32_t){ 1 } },
        { HSS('a','l','e','v'), mod_int, 0, 0, &(int32_t){ 3 } },
    };
    unitModification_t m1[] = {
        { HSS('a','r','l','v'), mod_int, 0, 0, &(int32_t){ 1 } },
        { HSS('a','l','e','v'), mod_int, 0, 0, &(int32_t){ 3 } },
    };
    unitModification_t m2[] = {
        { HSS('a','r','l','v'), mod_int, 0, 0, &(int32_t){ 1 } },
        { HSS('a','l','e','v'), mod_int, 0, 0, &(int32_t){ 3 } },
    };
    unitModification_t m3[] = { { HSS('a','r','p','x'), mod_int, 0, 0, &(int32_t){ 1 } } };
    unitModification_t m4[] = { { HSS('a','r','p','x'), mod_int, 0, 0, &(int32_t){ 1 } } };
    unitModification_t m5[] = { { HSS('a','r','p','x'), mod_int, 0, 0, &(int32_t){ 2 } } };
    unitModification_t m6[] = { { HSS('a','r','p','x'), mod_int, 0, 0, &(int32_t){ 3 } } };
    unitModification_t m7[] = {
        { HSS('a','r','p','x'), mod_int, 0, 0, &(int32_t){ 3 } },
        { HSS('a','r','p','y'), mod_int, 0, 0, &(int32_t){ 2 } },
    };
    unitModification_t m8[] = {
        { HSS('a','r','p','x'), mod_int, 0, 0, &(int32_t){ 3 } },
        { HSS('a','r','p','y'), mod_int, 0, 0, &(int32_t){ 2 } },
    };
    unitData_t custom[] = {
        { HSS('A','E','s','f'), HSS('A','0','0','0'), 2, m0 },
        { HSS('A','E','t','q'), HSS('A','0','0','1'), 2, m1 },
        { HSS('A','O','v','d'), HSS('A','0','0','2'), 2, m2 },
        { HSS('A','H','h','b'), HSS('A','0','0','3'), 1, m3 },
        { HSS('A','H','h','b'), HSS('A','0','0','4'), 1, m4 },
        { HSS('A','H','h','b'), HSS('A','0','0','5'), 1, m5 },
        { HSS('A','H','h','b'), HSS('A','0','0','6'), 1, m6 },
        { HSS('A','H','h','b'), HSS('A','0','0','C'), 2, m7 },
        { HSS('A','H','h','b'), HSS('A','0','0','D'), 2, m8 },
    };
    mapInfo_t info = { .num_userCreatedAbilities = sizeof(custom) / sizeof(*custom), .userCreatedAbilities = custom };
    UnitAbilities_t four_at_30 = { .heroAbilList = "A000,A001,A002,ANst" };
    UnitAbilities_t clash_before = { .heroAbilList = "A003,A004,A005,A006" };
    UnitAbilities_t on_cancel = { .heroAbilList = "A00C,A00D" };
    slkTestData_t *rows = parse_slk_string(hss_slk), *old;
    edict_t *hero;

    reset_entities(); setup_test_world();
    old = G_SetSLKRows("AbilityData", rows);
    T_ASSERT(G_TestPushAbilityConfig(hss_ini));
    G_SetMapAbilityOverrides(&info);

    hero = alloc_test_unit(HSS('H','p','a','l'), 0, 0);
    hero->unit_state->hero.level = 1;
    hero->unit_state->hero.skillpoints = 1;

    /* 1.29.2 H000 (Footman Frenzy H00F): four skills at 3,0 spread to 3,0; 0,1; 1,1; 2,1. */
    hero->data.UnitAbilities = &four_at_30;
    hss_capture_menu(hero);
    T_EQ(hss_button_count, 5u);
    T_EQ(hss_buttons[0].slot, 3);
    T_EQ(hss_buttons[1].slot, 4);
    T_EQ(hss_buttons[2].slot, 5);
    T_EQ(hss_buttons[3].slot, 6);
    T_EQ(hss_buttons[4].slot, 11);
    T_STREQ(hss_buttons[0].onclick, "research A000");
    T_STREQ(hss_buttons[1].onclick, "research A001");
    T_STREQ(hss_buttons[2].onclick, "research A002");
    T_STREQ(hss_buttons[3].onclick, ""); /* ANst is level-locked at level 1 */
    T_ASSERT(strstr(hss_buttons[3].tooltip, "Requires: Level 6") != NULL);

    /* 1.29.2 H001: one-pass clash at 1,0 pushes authored 2,0 and 3,0 forward to 3,0 and 0,1. */
    hero->data.UnitAbilities = &clash_before;
    hss_capture_menu(hero);
    T_EQ(hss_button_count, 5u);
    T_EQ(hss_buttons[0].slot, 1);
    T_EQ(hss_buttons[1].slot, 2);
    T_EQ(hss_buttons[2].slot, 3);
    T_EQ(hss_buttons[3].slot, 4);
    T_EQ(hss_buttons[4].slot, 11);

    /* 1.29.2 H003: Cancel holds 3,2 first; two skills authored at 3,2 step back to 2,2 and 1,2. */
    hero->data.UnitAbilities = &on_cancel;
    hss_capture_menu(hero);
    T_EQ(hss_button_count, 3u);
    T_EQ(hss_buttons[0].slot, 10);
    T_EQ(hss_buttons[1].slot, 9);
    T_EQ(hss_buttons[2].slot, 11);

    G_SetMapAbilityOverrides(NULL);
    G_TestPopAbilityConfig();
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

TEST(wc3_hero_skill_submenu, omitted_research_art_stays_learnable_and_defaults_position_to_origin) {
    unitModification_t m_ablo_noart[] = {
        { HSS('a','h','e','r'), mod_int, 0, 0, &(int32_t){ 1 } },
        { HSS('a','l','e','v'), mod_int, 0, 0, &(int32_t){ 3 } },
        { HSS('a','a','r','t'), mod_string, 0, 0, "StormBolt.blp" },
    };
    unitModification_t m_ablo_custom[] = {
        { HSS('a','h','e','r'), mod_int, 0, 0, &(int32_t){ 1 } },
        { HSS('a','l','e','v'), mod_int, 0, 0, &(int32_t){ 3 } },
        { HSS('a','r','p','x'), mod_int, 0, 0, &(int32_t){ 0 } },
        { HSS('a','r','p','y'), mod_int, 0, 0, &(int32_t){ 0 } },
        { HSS('a','r','a','r'), mod_string, 0, 0, "ShockWave.blp" },
        { HSS('a','r','e','t'), mod_string, 0, 0, "Learn Custom Bloodlust" },
        { HSS('a','r','u','t'), mod_string, 0, 0, "Custom Bloodlust Desc" },
        { HSS('a','r','h','k'), mod_string, 0, 0, "X" },
    };
    unitModification_t m_aihb[] = {
        { HSS('a','h','e','r'), mod_int, 0, 0, &(int32_t){ 1 } },
        { HSS('a','l','e','v'), mod_int, 0, 0, &(int32_t){ 3 } },
    };
    unitModification_t m_acac[] = {
        { HSS('a','h','e','r'), mod_int, 0, 0, &(int32_t){ 1 } },
        { HSS('a','l','e','v'), mod_int, 0, 0, &(int32_t){ 3 } },
        { HSS('a','r','l','v'), mod_int, 0, 0, &(int32_t){ 6 } },
        { HSS('a','r','e','t'), mod_string, 0, 0, "Learn Command Aura" },
    };
    unitData_t custom[] = {
        { HSS('A','b','l','o'), HSS('A','0','0','8'), 3, m_ablo_noart },
        { HSS('A','b','l','o'), HSS('A','0','0','9'), 8, m_ablo_custom },
        { HSS('A','I','h','b'), HSS('A','0','0','A'), 2, m_aihb },
        { HSS('A','C','a','c'), HSS('A','0','0','B'), 4, m_acac },
    };
    mapInfo_t info = { .num_userCreatedAbilities = sizeof(custom) / sizeof(*custom), .userCreatedAbilities = custom };
    UnitAbilities_t tree = { .heroAbilList = "A008,A009,A00A,A00B" };
    slkTestData_t *rows = parse_slk_string(hss_slk), *old;
    gameCommandButton_t built;
    edict_t *hero;

    reset_entities(); setup_test_world();
    old = G_SetSLKRows("AbilityData", rows);
    T_ASSERT(G_TestPushAbilityConfig(hss_ini));
    G_SetMapAbilityOverrides(&info);
    G_SetAbilityTextOverride(HSS('A','0','0','B'), 1, ABILITY_RESEARCH_TIP, "Script Command Aura");

    hero = alloc_test_unit(HSS('H','p','a','l'), 0, 0);
    hero->data.UnitAbilities = &tree;
    hero->unit_state->hero.level = 1;
    hero->unit_state->hero.skillpoints = 1;

    /* Missing Researchart does not fall back to Art (StormBolt.blp), yet the learn button still builds. */
    T_ASSERT(G_BuildCommandButton(hero, "A008", true, 1, &built));
    T_STREQ(built.art, "");

    /* 1.29.2 H002: A008 (omitted pos -> 0,0) pushes explicit A009 (0,0) to 1,0; A00A and A00B follow at 2,0 and 3,0. */
    hss_capture_menu(hero);
    T_EQ(hss_button_count, 5u);
    T_EQ(hss_buttons[0].slot, 0);
    T_STREQ(hss_buttons[0].onclick, "research A008");
    T_EQ(hss_buttons[0].tex_index, 0u);
    T_EQ(hss_buttons[0].color.r, 0);
    T_EQ(hss_buttons[0].color.g, 255);
    T_EQ(hss_buttons[0].color.b, 0);

    T_EQ(hss_buttons[1].slot, 1);
    T_STREQ(hss_buttons[1].onclick, "research A009");
    T_EQ(hss_buttons[1].tex_index, 1u);
    T_EQ(hss_buttons[1].hotkey, 'X');
    T_ASSERT(strstr(hss_buttons[1].tooltip, "Learn Custom Bloodlust") != NULL);
    T_ASSERT(strstr(hss_buttons[1].tooltip, "Custom Bloodlust Desc") != NULL);

    T_EQ(hss_buttons[2].slot, 2);
    T_STREQ(hss_buttons[2].onclick, "research A00A");
    T_EQ(hss_buttons[2].color.g, 255);

    /* Level-locked A00B (unregistered ACac base, no Researchart) dims green without probing DIS art and takes JASS tip. */
    T_EQ(hss_buttons[3].slot, 3);
    T_STREQ(hss_buttons[3].onclick, "");
    T_EQ(hss_buttons[3].color.r, 0);
    T_ASSERT(hss_buttons[3].color.g > 0 && hss_buttons[3].color.g < 255);
    T_EQ(hss_buttons[3].color.b, 0);
    T_EQ(hss_probe_calls, 0u);
    T_ASSERT(strstr(hss_buttons[3].tooltip, "Script Command Aura") != NULL);

    G_ClearAbilityPresentationOverrides();
    G_SetMapAbilityOverrides(NULL);
    G_TestPopAbilityConfig();
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

TEST(wc3_hero_skill_submenu, sibling_custom_skills_with_shared_base_learn_independently) {
    unitModification_t m_g[] = {
        { HSS('a','l','e','v'), mod_int, 0, 0, &(int32_t){ 3 } },
        { HSS('a','r','l','v'), mod_int, 0, 0, &(int32_t){ 1 } },
        { HSS('a','l','s','k'), mod_int, 0, 0, &(int32_t){ 2 } },
        { HSS('a','r','p','x'), mod_int, 0, 0, &(int32_t){ 0 } },
        { HSS('a','r','p','y'), mod_int, 0, 0, &(int32_t){ 0 } },
        { HSS('a','r','a','r'), mod_string, 0, 0, "FireBolt.blp" },
    };
    unitModification_t m_h[] = {
        { HSS('a','l','e','v'), mod_int, 0, 0, &(int32_t){ 3 } },
        { HSS('a','r','l','v'), mod_int, 0, 0, &(int32_t){ 1 } },
        { HSS('a','l','s','k'), mod_int, 0, 0, &(int32_t){ 2 } },
        { HSS('a','r','p','x'), mod_int, 0, 0, &(int32_t){ 1 } },
        { HSS('a','r','p','y'), mod_int, 0, 0, &(int32_t){ 0 } },
        { HSS('a','r','a','r'), mod_string, 0, 0, "FrostBolt.blp" },
    };
    unitData_t custom[] = {
        { HSS('A','N','c','l'), HSS('A','0','0','G'), 6, m_g },
        { HSS('A','N','c','l'), HSS('A','0','0','H'), 6, m_h },
    };
    mapInfo_t info = { .num_userCreatedAbilities = 2, .userCreatedAbilities = custom };
    UnitAbilities_t tree = { .heroAbilList = "A00G,A00H,Aamk" };
    slkTestData_t *rows = parse_slk_string(hss_slk), *old;
    uint32_t next = 0, req = 0;
    edict_t *hero;

    reset_entities(); setup_test_world();
    old = G_SetSLKRows("AbilityData", rows);
    T_ASSERT(G_TestPushAbilityConfig(hss_ini));
    G_SetMapAbilityOverrides(&info);

    hero = alloc_test_unit(HSS('H','p','a','l'), 0, 0);
    hero->data.UnitAbilities = &tree;
    hero->unit_state->hero.level = 5;
    hero->unit_state->hero.skillpoints = 5;

    T_ASSERT(G_HeroLearnSkill(hero, HSS('A','0','0','G')));
    T_ASSERT(G_HeroLearnSkill(hero, HSS('A','0','0','G')));
    T_ASSERT(G_HeroLearnSkill(hero, HSS('A','0','0','G')));
    T_EQ((int)G_HeroSkillState(hero, HSS('A','0','0','G'), &next, &req), HERO_SKILL_MAXED);
    T_EQ((int)G_HeroSkillState(hero, HSS('A','0','0','H'), &next, &req), HERO_SKILL_AVAILABLE);
    T_EQ(next, 1u);
    T_EQ(G_UnitAbilityLevel(hero, HSS('A','0','0','H')), 0u);
    T_ASSERT(!G_HeroLearnSkill(hero, HSS('A','N','c','l')));
    T_EQ(hero->unit_state->hero.skillpoints, 2u);

    /* 1.29.2 H004: maxed A00G is omitted, while sibling A00H (1,0) and Aamk (3,1) remain learnable. */
    hss_capture_menu(hero);
    T_EQ(hss_button_count, 3u);
    hssButton_t const *btn_h = hss_find_click("research A00H"), *btn_a = hss_find_click("research Aamk");
    T_NOT_NULL(btn_h);
    if (btn_h) T_EQ(btn_h->slot, 1);
    T_NOT_NULL(btn_a);
    if (btn_a) T_EQ(btn_a->slot, 7);

    T_ASSERT(G_HeroLearnSkill(hero, HSS('A','0','0','H')));
    T_EQ(G_UnitAbilityLevel(hero, HSS('A','0','0','H')), 1u);
    T_EQ(hero->unit_state->hero.skillpoints, 1u);

    G_SetMapAbilityOverrides(NULL);
    G_TestPopAbilityConfig();
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

#endif
