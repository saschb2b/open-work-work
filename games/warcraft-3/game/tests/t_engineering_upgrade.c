#ifdef BZ_TESTS
#include "shared/test.h"
#include "../g_local.h"
#include "../skills/s_skills.h"
#include "../units/hero_ability_delete.h"
#include "../hud/hud_local.h"
#include "common/ui_command_grid.h"
#include "t_utils.h"
#include "t_aura_clock.h"

void ui_selectskill(gameClient_t *client);

/* Issue #2805: Engineering Upgrade (ANeg) DataC..DataF custom ability swaps,
 * including unit-ability ANeg, Spell Book (Aspb) / disabled Spell Book containers,
 * chaining, stacking, cooldown preservation, unit-ability swaps, and .w3a loading.
 * Retail 1.29.2 measurements recorded in docs/games/warcraft-3/goblin-tinker.md. */

#define ENG_T_ANEG MAKEFOURCC('A','N','e','g') // rawcode; stock Engineering Upgrade
#define ENG_T_ASPB MAKEFOURCC('A','s','p','b') // rawcode; stock Spell Book
#define ENG_T_AHHB MAKEFOURCC('A','H','h','b') // rawcode; Holy Light (placeholder slot 0)
#define ENG_T_AHDS MAKEFOURCC('A','H','d','s') // rawcode; Divine Shield (placeholder slot 1)
#define ENG_T_AHAD MAKEFOURCC('A','H','a','d') // rawcode; Devotion Aura (placeholder slot 2)
#define ENG_T_AHRE MAKEFOURCC('A','H','r','e') // rawcode; Resurrection (slot 3)
#define ENG_T_AHTB MAKEFOURCC('A','H','t','b') // rawcode; Storm Bolt
#define ENG_T_AOSH MAKEFOURCC('A','O','s','h') // rawcode; Shockwave
#define ENG_T_AHAB MAKEFOURCC('A','H','a','b') // rawcode; Brilliance Aura
#define ENG_T_AHTC MAKEFOURCC('A','H','t','c') // rawcode; Thunder Clap
#define ENG_T_ANCS MAKEFOURCC('A','N','c','s') // rawcode; Cluster Rockets
#define ENG_T_ANC1 MAKEFOURCC('A','N','c','1') // rawcode; Cluster Rockets (Upgrade 1)
#define ENG_T_ANC2 MAKEFOURCC('A','N','c','2') // rawcode; Cluster Rockets (Upgrade 2)
#define ENG_T_ANC3 MAKEFOURCC('A','N','c','3') // rawcode; Cluster Rockets (Upgrade 3)
#define ENG_T_ANDE MAKEFOURCC('A','N','d','e') // rawcode; Demolish
#define ENG_T_AND1 MAKEFOURCC('A','N','d','1') // rawcode; Demolish (Upgrade 1)
#define ENG_T_ADEF MAKEFOURCC('A','d','e','f') // rawcode; Defend (unit ability)
#define ENG_T_AINF MAKEFOURCC('A','i','n','f') // rawcode; Inner Fire (unit ability)
#define ENG_T_A000 MAKEFOURCC('A','0','0','0') // rawcode; custom unit-ability ANeg (AHhb->A008, AHds->AOsh, AHad->AHab)
#define ENG_T_A001 MAKEFOURCC('A','0','0','1') // rawcode; custom unit-ability ANeg (A008->ANcs, +10% ms, +5 dmg)
#define ENG_T_A004 MAKEFOURCC('A','0','0','4') // rawcode; custom unit-ability ANeg (AHhb->AHtc)
#define ENG_T_A005 MAKEFOURCC('A','0','0','5') // rawcode; custom unit-ability ANeg (Adef->Ainf)
#define ENG_T_A006 MAKEFOURCC('A','0','0','6') // rawcode; custom Spell Book containing A000
#define ENG_T_A007 MAKEFOURCC('A','0','0','7') // rawcode; custom 2-level Spell Book (L1 A000, L2 A004)
#define ENG_T_A008 MAKEFOURCC('A','0','0','8') // rawcode; custom Storm Bolt replacement
#define ENG_T_A009 MAKEFOURCC('A','0','0','9') // rawcode; custom ANeg with malformed DataC..F pairs

static char const eng_test_slk[] =
    "ID;PWXL;N;EBB;Y27;X26\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"hero\"\nC;Y1;X4;K\"item\"\n"
    "C;Y1;X5;K\"levels\"\nC;Y1;X6;K\"reqLevel\"\nC;Y1;X7;K\"levelSkip\"\n"
    "C;Y1;X8;K\"DataA1\"\nC;Y1;X9;K\"DataB1\"\nC;Y1;X10;K\"DataC1\"\nC;Y1;X11;K\"DataD1\"\n"
    "C;Y1;X12;K\"DataE1\"\nC;Y1;X13;K\"DataF1\"\n"
    "C;Y1;X14;K\"DataA2\"\nC;Y1;X15;K\"DataB2\"\nC;Y1;X16;K\"DataC2\"\nC;Y1;X17;K\"DataD2\"\n"
    "C;Y1;X18;K\"DataE2\"\nC;Y1;X19;K\"DataF2\"\n"
    "C;Y1;X20;K\"DataC3\"\nC;Y1;X21;K\"DataD3\"\nC;Y1;X22;K\"DataE3\"\nC;Y1;X23;K\"DataF3\"\n"
    "C;Y1;X24;K\"BuffID1\"\nC;Y1;X25;K\"Rng1\"\nC;Y1;X26;K\"targs1\"\n"
    /* Stock ANeg with full DataC..F chains */
    "C;Y2;X1;K\"ANeg\"\nC;Y2;X2;K\"ANeg\"\nC;Y2;X3;K\"1\"\nC;Y2;X4;K\"0\"\nC;Y2;X5;K\"3\"\nC;Y2;X6;K\"1\"\nC;Y2;X7;K\"2\"\n"
    "C;Y2;X8;K\"0.1\"\nC;Y2;X9;K\"2\"\nC;Y2;X10;K\"ANsy,ANs1\"\nC;Y2;X11;K\"ANcs,ANc1\"\nC;Y2;X12;K\"ANrg,ANg1\"\nC;Y2;X13;K\"ANde,ANd1\"\n"
    "C;Y2;X14;K\"0.2\"\nC;Y2;X15;K\"4\"\nC;Y2;X16;K\"ANs1,ANs2\"\nC;Y2;X17;K\"ANc1,ANc2\"\nC;Y2;X18;K\"ANg1,ANg2\"\nC;Y2;X19;K\"ANd1,ANd2\"\n"
    "C;Y2;X20;K\"ANs2,ANs3\"\nC;Y2;X21;K\"ANc2,ANc3\"\nC;Y2;X22;K\"ANg2,ANg3\"\nC;Y2;X23;K\"ANd2,ANd3\"\n"
    /* Placeholder Paladin Hero abilities */
    "C;Y3;X1;K\"AHhb\"\nC;Y3;X2;K\"AHhb\"\nC;Y3;X3;K\"1\"\nC;Y3;X5;K\"3\"\nC;Y3;X6;K\"1\"\nC;Y3;X7;K\"2\"\n"
    "C;Y4;X1;K\"AHds\"\nC;Y4;X2;K\"AHds\"\nC;Y4;X3;K\"1\"\nC;Y4;X5;K\"3\"\nC;Y4;X6;K\"1\"\nC;Y4;X7;K\"2\"\n"
    "C;Y5;X1;K\"AHad\"\nC;Y5;X2;K\"AHad\"\nC;Y5;X3;K\"1\"\nC;Y5;X5;K\"3\"\nC;Y5;X6;K\"1\"\nC;Y5;X7;K\"2\"\nC;Y5;X8;K\"1.5\"\nC;Y5;X24;K\"BHad\"\n"
    "C;Y6;X1;K\"AHre\"\nC;Y6;X2;K\"AHre\"\nC;Y6;X3;K\"1\"\nC;Y6;X5;K\"1\"\nC;Y6;X6;K\"6\"\nC;Y6;X7;K\"2\"\n"
    /* Target Hero abilities */
    "C;Y7;X1;K\"AHtb\"\nC;Y7;X2;K\"AHtb\"\nC;Y7;X3;K\"1\"\nC;Y7;X5;K\"3\"\nC;Y7;X6;K\"1\"\nC;Y7;X7;K\"2\"\nC;Y7;X8;K\"100\"\nC;Y7;X25;K\"600\"\nC;Y7;X26;K\"ground,enemy,organic,neutral\"\n"
    "C;Y8;X1;K\"A008\"\nC;Y8;X2;K\"AHtb\"\nC;Y8;X3;K\"1\"\nC;Y8;X5;K\"4\"\nC;Y8;X6;K\"1\"\nC;Y8;X7;K\"2\"\nC;Y8;X8;K\"150\"\nC;Y8;X25;K\"600\"\nC;Y8;X26;K\"ground,enemy,organic,neutral\"\n"
    "C;Y9;X1;K\"AOsh\"\nC;Y9;X2;K\"AOsh\"\nC;Y9;X3;K\"1\"\nC;Y9;X5;K\"3\"\nC;Y9;X6;K\"1\"\nC;Y9;X7;K\"2\"\n"
    "C;Y10;X1;K\"AHab\"\nC;Y10;X2;K\"AHab\"\nC;Y10;X3;K\"1\"\nC;Y10;X5;K\"3\"\nC;Y10;X6;K\"1\"\nC;Y10;X7;K\"2\"\nC;Y10;X8;K\"0.75\"\nC;Y10;X24;K\"BHab\"\n"
    "C;Y11;X1;K\"AHtc\"\nC;Y11;X2;K\"AHtc\"\nC;Y11;X3;K\"1\"\nC;Y11;X5;K\"3\"\nC;Y11;X6;K\"1\"\nC;Y11;X7;K\"2\"\n"
    /* Stock Tinker Cluster Rockets & Demolish variants */
    "C;Y12;X1;K\"ANcs\"\nC;Y12;X2;K\"ANcs\"\nC;Y12;X3;K\"1\"\nC;Y12;X5;K\"3\"\nC;Y12;X6;K\"1\"\nC;Y12;X7;K\"2\"\n"
    "C;Y13;X1;K\"ANc1\"\nC;Y13;X2;K\"ANcs\"\nC;Y13;X3;K\"1\"\nC;Y13;X5;K\"3\"\nC;Y13;X6;K\"1\"\nC;Y13;X7;K\"2\"\n"
    "C;Y14;X1;K\"ANc2\"\nC;Y14;X2;K\"ANcs\"\nC;Y14;X3;K\"1\"\nC;Y14;X5;K\"3\"\nC;Y14;X6;K\"1\"\nC;Y14;X7;K\"2\"\n"
    "C;Y15;X1;K\"ANc3\"\nC;Y15;X2;K\"ANcs\"\nC;Y15;X3;K\"1\"\nC;Y15;X5;K\"3\"\nC;Y15;X6;K\"1\"\nC;Y15;X7;K\"2\"\n"
    "C;Y16;X1;K\"ANde\"\nC;Y16;X2;K\"ANde\"\nC;Y16;X3;K\"0\"\nC;Y16;X5;K\"1\"\nC;Y16;X9;K\"2.0\"\n"
    "C;Y17;X1;K\"ANd1\"\nC;Y17;X2;K\"ANde\"\nC;Y17;X3;K\"0\"\nC;Y17;X5;K\"1\"\nC;Y17;X9;K\"2.5\"\n"
    /* Unit abilities for unit-ability swap */
    "C;Y18;X1;K\"Adef\"\nC;Y18;X2;K\"Adef\"\nC;Y18;X3;K\"0\"\nC;Y18;X5;K\"1\"\n"
    "C;Y19;X1;K\"Ainf\"\nC;Y19;X2;K\"Ainf\"\nC;Y19;X3;K\"0\"\nC;Y19;X5;K\"1\"\n"
    /* Custom ANeg abilities & Spell Books */
    "C;Y20;X1;K\"A000\"\nC;Y20;X2;K\"ANeg\"\nC;Y20;X3;K\"0\"\nC;Y20;X5;K\"1\"\n"
    "C;Y20;X8;K\"0.15\"\nC;Y20;X9;K\"7\"\nC;Y20;X10;K\"AHhb,A008\"\nC;Y20;X11;K\"AHds,AOsh\"\nC;Y20;X12;K\"AHad,AHab\"\nC;Y20;X13;K\"-\"\n"
    "C;Y21;X1;K\"A001\"\nC;Y21;X2;K\"ANeg\"\nC;Y21;X3;K\"0\"\nC;Y21;X5;K\"1\"\n"
    "C;Y21;X8;K\"0.10\"\nC;Y21;X9;K\"5\"\nC;Y21;X10;K\"A008,ANcs\"\n"
    "C;Y22;X1;K\"A004\"\nC;Y22;X2;K\"ANeg\"\nC;Y22;X3;K\"0\"\nC;Y22;X5;K\"1\"\n"
    "C;Y22;X8;K\"0\"\nC;Y22;X9;K\"0\"\nC;Y22;X10;K\"AHhb,AHtc\"\n"
    "C;Y23;X1;K\"A005\"\nC;Y23;X2;K\"ANeg\"\nC;Y23;X3;K\"0\"\nC;Y23;X5;K\"1\"\n"
    "C;Y23;X8;K\"0\"\nC;Y23;X9;K\"0\"\nC;Y23;X10;K\"Adef,Ainf\"\n"
    "C;Y24;X1;K\"A006\"\nC;Y24;X2;K\"Aspb\"\nC;Y24;X3;K\"0\"\nC;Y24;X4;K\"0\"\nC;Y24;X5;K\"1\"\nC;Y24;X8;K\"A000\"\nC;Y24;X10;K\"0\"\nC;Y24;X11;K\"5\"\n"
    "C;Y25;X1;K\"A007\"\nC;Y25;X2;K\"Aspb\"\nC;Y25;X3;K\"0\"\nC;Y25;X4;K\"0\"\nC;Y25;X5;K\"2\"\nC;Y25;X8;K\"A000\"\nC;Y25;X10;K\"0\"\nC;Y25;X11;K\"5\"\n"
    "C;Y25;X14;K\"A004\"\nC;Y25;X16;K\"0\"\nC;Y25;X17;K\"5\"\n"
    "C;Y26;X1;K\"A009\"\nC;Y26;X2;K\"ANeg\"\nC;Y26;X3;K\"0\"\nC;Y26;X5;K\"1\"\n"
    "C;Y26;X10;K\"\"\nC;Y26;X11;K\"-\"\nC;Y26;X12;K\"bad\"\nC;Y26;X13;K\"AHhb,AHhb\"\n"
    "C;Y27;X1;K\"Aspb\"\nC;Y27;X2;K\"Aspb\"\nC;Y27;X3;K\"0\"\nC;Y27;X4;K\"1\"\nC;Y27;X5;K\"1\"\n"
    "E\n";

static char const eng_test_cfg[] =
    "[AHhb]\nArt=BTNHolyBolt.blp\nResearchart=BTNHolyBolt.blp\nButtonpos=0,2\nResearchbuttonpos=0,0\n"
    "Tip=Placeholder Q\nResearchtip=Learn Placeholder Q\nHotkey=T\nResearchhotkey=T\nOrder=holybolt\n"
    "[AHds]\nArt=BTNDivineIntervention.blp\nResearchart=BTNDivineIntervention.blp\nButtonpos=1,2\nResearchbuttonpos=1,0\n"
    "Tip=Placeholder W\nResearchtip=Learn Placeholder W\nHotkey=D\nResearchhotkey=D\nOrder=divineshield\n"
    "[AHad]\nArt=PASBTNDevotion.blp\nResearchart=BTNDevotion.blp\nButtonpos=2,2\nResearchbuttonpos=2,0\n"
    "Tip=Devotion Aura\nResearchtip=Learn Devotion Aura\n"
    "[AHre]\nArt=BTNResurrection.blp\nResearchart=BTNResurrection.blp\nButtonpos=3,2\nResearchbuttonpos=3,0\n"
    "Tip=Resurrection\nResearchtip=Learn Resurrection\nHotkey=R\nResearchhotkey=R\n"
    "[A008]\nArt=BTNStormBolt.blp\nResearchart=BTNStormBolt.blp\nButtonpos=0,2\nResearchbuttonpos=0,0\n"
    "Tip=Custom Bolt L1,Custom Bolt L2\nResearchtip=Learn Custom Bolt - [Level %d]\nHotkey=Q\nResearchhotkey=Q\nOrder=thunderbolt\n"
    "[AOsh]\nArt=BTNShockWave.blp\nResearchart=BTNShockWave.blp\nButtonpos=1,2\nResearchbuttonpos=1,0\n"
    "Tip=Shockwave\nResearchtip=Learn Shockwave\nHotkey=W\nResearchhotkey=W\nOrder=shockwave\n"
    "[AHab]\nArt=PASBTNBrilliance.blp\nResearchart=BTNBrilliance.blp\nButtonpos=2,2\nResearchbuttonpos=2,0\n"
    "Tip=Brilliance Aura\nResearchtip=Learn Brilliance Aura\n"
    "[AHtc]\nArt=BTNThunderClap.blp\nResearchart=BTNThunderClap.blp\nButtonpos=0,2\nResearchbuttonpos=0,0\n"
    "Tip=Thunder Clap\nResearchtip=Learn Thunder Clap\nHotkey=C\nResearchhotkey=C\nOrder=thunderclap\n"
    "[ANcs]\nArt=BTNClusterRockets.blp\nResearchart=BTNClusterRockets.blp\nButtonpos=1,2\nResearchbuttonpos=1,0\n"
    "Tip=Cluster Rockets\nResearchtip=Learn Cluster Rockets\nOrder=clusterrockets\n"
    "[ANc1]\nArt=BTNClusterRockets.blp\nResearchart=BTNClusterRockets.blp\nButtonpos=1,2\nResearchbuttonpos=1,0\n"
    "Tip=Cluster Rockets U1\nResearchtip=Learn Cluster Rockets U1\nOrder=clusterrockets\n"
    "[ANde]\nArt=PASBTNDemolish.blp\nButtonpos=1,1\nTip=Demolish\n"
    "[ANd1]\nArt=PASBTNDemolish.blp\nButtonpos=1,1\nTip=Demolish - Upgrade Level 1\n"
    "[Adef]\nArt=BTNDefend.blp\nButtonpos=0,2\nTip=Defend\nOrder=defend\n"
    "[Ainf]\nArt=BTNInnerFire.blp\nButtonpos=0,2\nTip=Inner Fire\nOrder=innerfire\n"
    "[A000]\nArt=PASBTNEngineeringUpgrade.blp\nButtonpos=2,2\nTip=Custom Engineering\n"
    "[A006]\nArt=BTNSpellBookBLS.blp\nButtonpos=3,1\nTip=Hidden Book\n";

static UnitBalance_t const eng_hero_bal = {
    .id = MAKEFOURCC('H','p','a','l'), .speed = 290, .maxHealth = 650, .maxMana = 300,
    .strength = 22, .agility = 13, .intelligence = 17, .primaryAttribute = "STR"
};
static UnitWeapons_t const eng_hero_weap = {
    .id = MAKEFOURCC('H','p','a','l'), .attacksEnabled = 1,
    .attack1 = { .damageBase = 20, .damageDice = 1, .damageSides = 1 }
};
static UnitAbilities_t const eng_pal_abils = {
    .id = MAKEFOURCC('H','p','a','l'), .heroAbilList = "AHhb,AHds,AHad,AHre"
};
static UnitAbilities_t const eng_tinker_abils = {
    .id = MAKEFOURCC('N','t','i','n'), .heroAbilList = "ANcs,ANeg"
};

static edict_t *eng_spawn_hero(uint32_t class_id, UnitAbilities_t const *abils, uint32_t hero_level) {
    edict_t *h = alloc_test_unit(class_id, 0.0f, 0.0f);
    h->svflags |= SVF_MONSTER;
    h->s.player = 0;
    h->targtype = TARG_GROUND;
    h->spawn_time = G_Time();
    h->data.UnitBalance = &eng_hero_bal;
    h->data.UnitWeapons = &eng_hero_weap;
    h->data.UnitAbilities = abils;
    h->health.max_value = h->health.value = 650.0f;
    h->mana.max_value = h->mana.value = 300.0f;
    G_HeroInitializeProgression(h);
    h->unit_state->hero.level = hero_level;
    h->unit_state->hero.skillpoints = hero_level;
    G_RecomputeHeroStats(h);
    return h;
}

static gameCommandButton_t const *eng_find_btn(gameCommandButton_t const *btns, uint8_t count, cstring_t cmd) {
    FOR_LOOP(i, count) if (!strcmp(btns[i].command, cmd)) return btns + i;
    return NULL;
}

typedef struct {
    char onclick[64];
    char tooltip[256];
    uint8_t hotkey;
} engMenuBtn_t;

static engMenuBtn_t eng_menu_btns[16];
static uint32_t eng_menu_btn_count;

static void eng_capture_write(pfWriteType_t type, void const *value) {
    uiFrame_t const *frame = value;
    if (type != PF_UIFRAME || !frame || frame->flags.type != FT_COMMANDBUTTON || eng_menu_btn_count >= 16)
        return;
    engMenuBtn_t *dst = &eng_menu_btns[eng_menu_btn_count++];
    *dst = MAKE(engMenuBtn_t, .hotkey = frame->hotkey);
    if (frame->onclick) strlcpy(dst->onclick, frame->onclick, sizeof(dst->onclick));
    if (frame->tooltip) strlcpy(dst->tooltip, frame->tooltip, sizeof(dst->tooltip));
}

static int eng_img_index(cstring_t name) { return name && *name ? 1 : 0; }

static void eng_capture_learn_menu(edict_t *hero) {
    void (*old_write)(pfWriteType_t, void const *) = gi.Write;
    int (*old_img)(cstring_t) = game_test_media.ImageIndex;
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
    memset(eng_menu_btns, 0, sizeof(eng_menu_btns));
    eng_menu_btn_count = 0;
    gi.Write = eng_capture_write;
    game_test_media.ImageIndex = eng_img_index;
    UI_SetCurrentClient(client);
    ui_selectskill(client);
    G_DeselectEntity(client, hero);
    UI_SetCurrentClient(old_ui);
    gi.Write = old_write;
    game_test_media.ImageIndex = old_img;
    client->connected = old_connected, client->ps.number = old_player;
    clent->inuse = old_inuse, clent->client = old_client;
}

static engMenuBtn_t const *eng_find_menu_btn(cstring_t needle) {
    FOR_LOOP(i, eng_menu_btn_count) if (strstr(eng_menu_btns[i].onclick, needle)) return &eng_menu_btns[i];
    return NULL;
}

TEST(wc3_engineering, custom_aneg_datac_f_swaps_learn_card_aura_stats_and_reverts) {
    slkTestData_t *rows = parse_slk_string(eng_test_slk);
    slkTestData_t *prev = G_SetSLKRows("AbilityData", rows);
    T_ASSERT(G_TestPushAbilityConfig(eng_test_cfg));
    reset_entities(); setup_test_world(); level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    memset(level.alliances, 0, sizeof(level.alliances));

    edict_t *hero = eng_spawn_hero(MAKEFOURCC('H','p','a','l'), &eng_pal_abils, 10);
    uint32_t const base_dmg = hero->unit_state->attack1.damageBase;
    float const base_ms = S_UnitMoveSpeed(hero);

    T_ASSERT(G_ActorAddSkill(hero, ENG_T_A000));
    /* Move speed (+15%) and base attack damage (+7) apply immediately from unit-ability ANeg. */
    T_FEQ(S_TinkerEngineeringMoveBonus(hero), 0.15f, 0.001f);
    T_FEQ(S_TinkerEngineeringDamageBonus(hero), 7.0f, 0.001f);
    T_FEQ(S_UnitMoveSpeed(hero), base_ms * 1.15f, 0.5f);
    T_EQ(hero->unit_state->attack1.damageBase, base_dmg + 7u);

    /* Placeholder AHhb is rejected; swapped A008 (Custom Bolt) is learnable and carries rank. */
    T_ASSERT(!G_HeroLearnSkill(hero, ENG_T_AHHB));
    T_EQ(G_UnitAbilityLevel(hero, ENG_T_AHHB), 0u);
    T_ASSERT(G_HeroLearnSkill(hero, ENG_T_A008));
    T_EQ(G_UnitAbilityLevel(hero, ENG_T_AHHB), 0u);
    T_EQ(G_UnitAbilityLevel(hero, ENG_T_A008), 1u);
    T_EQ(G_UnitSetAbilityLevel(hero, ENG_T_AHHB, 2), 0u);
    T_EQ(G_UnitSetAbilityLevel(hero, ENG_T_A008, 2), 2u);
    T_EQ(G_UnitAbilityLevel(hero, ENG_T_A008), 2u);

    /* Command card shows A008 with its custom tooltip/hotkey, not AHhb. */
    gameCommandButton_t btns[COMMAND_CARD_CELLS];
    uint8_t count = G_GetCommandButtons(hero, btns, COMMAND_CARD_CELLS);
    T_ASSERT(eng_find_btn(btns, count, "AHhb") == NULL);
    gameCommandButton_t const *bolt = eng_find_btn(btns, count, "A008");
    T_NOT_NULL(bolt);
    if (bolt) {
        T_ASSERT(strstr(bolt->tooltip, "Custom Bolt L2") != NULL);
        T_EQ((char)bolt->hotkey, 'Q');
    }

    /* Swapped passive aura (AHad -> AHab) grants BHab rather than BHad. */
    T_ASSERT(!G_HeroLearnSkill(hero, ENG_T_AHAD));
    T_ASSERT(G_HeroLearnSkill(hero, ENG_T_AHAB));
    auras_begin();
    S_UpdateHeroAuraEffects(hero);
    T_ASSERT(S_UnitHasAuraBuff(hero, MAKEFOURCC('B','H','a','b')));
    T_ASSERT(!S_UnitHasAuraBuff(hero, MAKEFOURCC('B','H','a','d')));

    /* Removing A000 reverts A008 -> AHhb preserving learned rank 2 and restores base stats. */
    T_ASSERT(G_DeleteHeroAbility(hero, ENG_T_A000));
    T_EQ(G_UnitAbilityLevel(hero, ENG_T_A008), 0u);
    T_EQ(G_UnitAbilityLevel(hero, ENG_T_AHHB), 2u);
    T_EQ(hero->unit_state->attack1.damageBase, base_dmg);
    T_FEQ(S_TinkerEngineeringMoveBonus(hero), 0.0f, 0.001f);

    G_TestPopAbilityConfig();
    G_SetSLKRows("AbilityData", prev); free_slk_rows(rows);
}

TEST(wc3_engineering, disabled_spellbook_aneg_swaps_skills_and_reverts_on_remove) {
    slkTestData_t *rows = parse_slk_string(eng_test_slk);
    slkTestData_t *prev = G_SetSLKRows("AbilityData", rows);
    T_ASSERT(G_TestPushAbilityConfig(eng_test_cfg));
    reset_entities(); setup_test_world(); level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;

    edict_t *hero = eng_spawn_hero(MAKEFOURCC('H','p','a','l'), &eng_pal_abils, 10);
    gameClient_t *p0 = G_GetPlayerClientByNumber(0);
    T_NOT_NULL(p0);
    /* CHLW pattern: disable Spell Book BEFORE adding it to the Hero. */
    G_SetPlayerAbilityAvailable(p0, ENG_T_A006, false);
    T_ASSERT(G_ActorAddSkill(hero, ENG_T_A006));
    T_EQ(G_UnitAbilityLevel(hero, ENG_T_A006), 1u);
    T_EQ(G_UnitAbilityLevel(hero, ENG_T_A000), 1u);
    T_FEQ(S_TinkerEngineeringMoveBonus(hero), 0.15f, 0.001f);
    T_FEQ(S_TinkerEngineeringDamageBonus(hero), 7.0f, 0.001f);

    /* Disabled Spell Book still swaps hero skills and hides both A006 and A000 from the card. */
    T_ASSERT(G_HeroLearnSkill(hero, ENG_T_A008));
    T_EQ(G_UnitAbilityLevel(hero, ENG_T_A008), 1u);
    T_EQ(G_UnitAbilityLevel(hero, ENG_T_AHHB), 0u);
    gameCommandButton_t btns[COMMAND_CARD_CELLS];
    uint8_t count = G_GetCommandButtons(hero, btns, COMMAND_CARD_CELLS);
    T_ASSERT(eng_find_btn(btns, count, "A006") == NULL);
    T_ASSERT(eng_find_btn(btns, count, "A000") == NULL);
    T_NOT_NULL(eng_find_btn(btns, count, "A008"));

    /* Removing the disabled Spell Book reverts the swap and preserves rank 1. */
    T_ASSERT(G_DeleteHeroAbility(hero, ENG_T_A006));
    T_EQ(G_UnitAbilityLevel(hero, ENG_T_A000), 0u);
    T_EQ(G_UnitAbilityLevel(hero, ENG_T_A008), 0u);
    T_EQ(G_UnitAbilityLevel(hero, ENG_T_AHHB), 1u);
    T_FEQ(S_TinkerEngineeringMoveBonus(hero), 0.0f, 0.001f);

    /* Multi-level Spell Book A007 (L1 A000 -> A008, L2 A004 -> AHtc). */
    T_ASSERT(G_ActorAddSkill(hero, ENG_T_A007));
    T_EQ(G_UnitAbilityLevel(hero, ENG_T_A008), 1u);
    T_EQ(G_UnitSetAbilityLevel(hero, ENG_T_A007, 2), 2u);
    T_EQ(G_UnitAbilityLevel(hero, ENG_T_A008), 0u);
    T_EQ(G_UnitAbilityLevel(hero, ENG_T_AHTC), 1u);

    G_SetPlayerAbilityAvailable(p0, ENG_T_A006, true);
    G_TestPopAbilityConfig();
    G_SetSLKRows("AbilityData", prev); free_slk_rows(rows);
}

TEST(wc3_engineering, stock_aneg_datac_f_steps_jumps_lowers_and_reverts) {
    slkTestData_t *rows = parse_slk_string(eng_test_slk);
    slkTestData_t *prev = G_SetSLKRows("AbilityData", rows);
    T_ASSERT(G_TestPushAbilityConfig(eng_test_cfg));
    reset_entities(); setup_test_world(); level.time = 1000;

    edict_t *tinker = eng_spawn_hero(MAKEFOURCC('N','t','i','n'), &eng_tinker_abils, 10);
    T_ASSERT(G_HeroLearnSkill(tinker, ENG_T_ANCS));
    T_EQ(G_UnitAbilityLevel(tinker, ENG_T_ANCS), 1u);

    /* Learning ANeg rank 1 swaps ANcs -> ANc1; subsequent learning targets ANc1, not ANcs. */
    T_ASSERT(G_HeroLearnSkill(tinker, ENG_T_ANEG));
    T_EQ(G_UnitAbilityLevel(tinker, ENG_T_ANCS), 0u);
    T_EQ(G_UnitAbilityLevel(tinker, ENG_T_ANC1), 1u);
    T_ASSERT(!G_HeroLearnSkill(tinker, ENG_T_ANCS));
    T_ASSERT(G_HeroLearnSkill(tinker, ENG_T_ANC1));
    T_EQ(G_UnitAbilityLevel(tinker, ENG_T_ANC1), 2u);

    /* Jumping ANeg 1 -> 3 applies L1..L3 cumulatively; lowering 3 -> 1 reverts to ANc1; removing reverts to ANcs. */
    T_EQ(G_UnitSetAbilityLevel(tinker, ENG_T_ANEG, 3), 3u);
    T_EQ(G_UnitAbilityLevel(tinker, ENG_T_ANC3), 2u);
    T_EQ(G_UnitAbilityLevel(tinker, ENG_T_ANC1), 0u);
    T_EQ(G_UnitSetAbilityLevel(tinker, ENG_T_ANEG, 1), 1u);
    T_EQ(G_UnitAbilityLevel(tinker, ENG_T_ANC1), 2u);
    T_EQ(G_UnitAbilityLevel(tinker, ENG_T_ANC3), 0u);
    T_ASSERT(G_DeleteHeroAbility(tinker, ENG_T_ANEG));
    T_EQ(G_UnitAbilityLevel(tinker, ENG_T_ANCS), 2u);
    T_EQ(G_UnitAbilityLevel(tinker, ENG_T_ANC1), 0u);

    G_TestPopAbilityConfig();
    G_SetSLKRows("AbilityData", prev); free_slk_rows(rows);
}

TEST(wc3_engineering, chaining_order_stacking_unit_swap_cooldown_and_saveload) {
    cstring_t path = Test_TempPath("wc3-engineering-swap.bin");
    slkTestData_t *rows = parse_slk_string(eng_test_slk);
    slkTestData_t *prev = G_SetSLKRows("AbilityData", rows);
    T_ASSERT(G_TestPushAbilityConfig(eng_test_cfg));
    reset_entities(); setup_test_world(); level.time = 1000;

    /* Forward chain: A000 (AHhb->A008) then A001 (A008->ANcs) -> ANcs; bonuses stack. */
    edict_t *h1 = eng_spawn_hero(MAKEFOURCC('H','p','a','l'), &eng_pal_abils, 10);
    T_ASSERT(G_HeroLearnSkill(h1, ENG_T_AHHB));
    T_ASSERT(G_ActorAddSkill(h1, ENG_T_A000));
    T_EQ(G_UnitAbilityLevel(h1, ENG_T_A008), 1u);
    S_SpellStartCooldownDuration(h1, ENG_T_A008, 9.0f);
    T_ASSERT(!S_SpellCooldownReady(h1, ENG_T_A008));

    T_ASSERT(G_ActorAddSkill(h1, ENG_T_A001));
    T_EQ(G_UnitAbilityLevel(h1, ENG_T_ANCS), 1u);
    T_EQ(G_UnitAbilityLevel(h1, ENG_T_A008), 0u);
    T_FEQ(S_TinkerEngineeringMoveBonus(h1), 0.25f, 0.001f);
    T_FEQ(S_TinkerEngineeringDamageBonus(h1), 12.0f, 0.001f);
    /* Cooldown transfers across swap and unswap. */
    T_ASSERT(!S_SpellCooldownReady(h1, ENG_T_ANCS));
    T_ASSERT(G_DeleteHeroAbility(h1, ENG_T_A001));
    T_EQ(G_UnitAbilityLevel(h1, ENG_T_A008), 1u);
    T_ASSERT(!S_SpellCooldownReady(h1, ENG_T_A008));

    /* Reverse order: A001 first, then A000 -> resolves to A008 (not ANcs, matching 1.29.2). */
    edict_t *h2 = eng_spawn_hero(MAKEFOURCC('H','p','a','l'), &eng_pal_abils, 10);
    T_ASSERT(G_HeroLearnSkill(h2, ENG_T_AHHB));
    T_ASSERT(G_ActorAddSkill(h2, ENG_T_A001));
    T_ASSERT(G_ActorAddSkill(h2, ENG_T_A000));
    T_EQ(G_UnitAbilityLevel(h2, ENG_T_A008), 1u);
    T_EQ(G_UnitAbilityLevel(h2, ENG_T_ANCS), 0u);

    /* Unit ability swap (Adef -> Ainf) and malformed pair safety (A009). */
    T_ASSERT(G_ActorAddSkill(h2, ENG_T_ADEF));
    T_ASSERT(G_ActorAddSkill(h2, ENG_T_A005));
    T_EQ(G_UnitAbilityLevel(h2, ENG_T_ADEF), 0u);
    T_EQ(G_UnitAbilityLevel(h2, ENG_T_AINF), 1u);
    T_ASSERT(G_ActorAddSkill(h2, ENG_T_A009));
    T_EQ(G_UnitAbilityLevel(h2, ENG_T_A008), 1u);
    T_ASSERT(G_DeleteHeroAbility(h2, ENG_T_A005));
    T_EQ(G_UnitAbilityLevel(h2, ENG_T_ADEF), 1u);
    T_EQ(G_UnitAbilityLevel(h2, ENG_T_AINF), 0u);

    /* Save/load preserves active ANeg swap and rank. */
    T_ASSERT(WriteGame(path));
    T_ASSERT(ReadGame(path));
    edict_t *reloaded = &g_edicts[h1->s.number];
    T_EQ(G_UnitAbilityLevel(reloaded, ENG_T_A008), 1u);
    T_EQ(G_UnitAbilityLevel(reloaded, ENG_T_AHHB), 0u);
    T_FEQ(S_TinkerEngineeringMoveBonus(reloaded), 0.15f, 0.001f);

    remove(path);
    G_TestPopAbilityConfig();
    G_SetSLKRows("AbilityData", prev); free_slk_rows(rows);
}

TEST(wc3_engineering, learn_submenu_cast_dispatch_and_w3a_overrides) {
    slkTestData_t *rows = parse_slk_string(eng_test_slk);
    slkTestData_t *prev = G_SetSLKRows("AbilityData", rows);
    T_ASSERT(G_TestPushAbilityConfig(eng_test_cfg));
    reset_entities(); setup_test_world(); level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    memset(level.alliances, 0, sizeof(level.alliances));

    /* Build w3a map overrides for a custom unit-ability ANeg (A010) and Spell Book (A011). */
    uint32_t zero_u32 = 0;
    float neg1 = 0.20f, neg2 = 9.0f;
    char neg3[] = "AHhb,A008", spb1[] = "A010";
    unitModification_t eng_mods[] = {
        { .modID = MAKEFOURCC('a','h','e','r'), .type = mod_int, .level = 0, .dataPointer = 0, .data = &zero_u32 },
        { .modID = MAKEFOURCC('N','e','g','1'), .type = mod_unreal, .level = 1, .dataPointer = 1, .data = &neg1 },
        { .modID = MAKEFOURCC('N','e','g','2'), .type = mod_unreal, .level = 1, .dataPointer = 2, .data = &neg2 },
        { .modID = MAKEFOURCC('N','e','g','3'), .type = mod_string, .level = 1, .dataPointer = 3, .data = neg3 },
    };
    unitModification_t book_mods[] = {
        { .modID = MAKEFOURCC('a','i','t','e'), .type = mod_int, .level = 0, .dataPointer = 0, .data = &zero_u32 },
        { .modID = MAKEFOURCC('a','h','e','r'), .type = mod_int, .level = 0, .dataPointer = 0, .data = &zero_u32 },
        { .modID = MAKEFOURCC('s','p','b','1'), .type = mod_string, .level = 1, .dataPointer = 1, .data = spb1 },
    };
    unitData_t custom_abils[2] = {
        { .originalUnitID = ENG_T_ANEG, .newUnitID = MAKEFOURCC('A','0','1','0'),
          .numbeOfModifications = 4, .modifications = eng_mods },
        { .originalUnitID = ENG_T_ASPB, .newUnitID = MAKEFOURCC('A','0','1','1'),
          .numbeOfModifications = 3, .modifications = book_mods },
    };
    mapInfo_t w3a_map = *level.mapinfo;
    w3a_map.num_originalAbilities = 0;
    w3a_map.num_userCreatedAbilities = 2;
    w3a_map.userCreatedAbilities = custom_abils;
    G_SetMapAbilityOverrides(&w3a_map);

    T_ASSERT(!G_AbilityData(MAKEFOURCC('A','0','1','0'))->hero);
    T_ASSERT(!G_AbilityData(MAKEFOURCC('A','0','1','1'))->item);
    T_NOT_NULL(G_AbilityLevel(MAKEFOURCC('A','0','1','0'), 1)->data[2].text);
    T_NOT_NULL(G_AbilityLevel(MAKEFOURCC('A','0','1','1'), 1)->data[0].text);

    edict_t *hero = eng_spawn_hero(MAKEFOURCC('H','p','a','l'), &eng_pal_abils, 10);
    edict_t *enemy = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 200.0f, 0.0f);
    enemy->svflags |= SVF_MONSTER;
    enemy->s.player = 1;
    enemy->targtype = TARG_GROUND;
    enemy->health.max_value = enemy->health.value = 500.0f;

    gameClient_t *p0 = G_GetPlayerClientByNumber(0);
    G_SetPlayerAbilityAvailable(p0, MAKEFOURCC('A','0','1','1'), false);
    T_ASSERT(G_ActorAddSkill(hero, MAKEFOURCC('A','0','1','1')));

    /* Hero Skills learn submenu shows A008 (Custom Bolt, hotkey Q) in place of AHhb. */
    eng_capture_learn_menu(hero);
    T_ASSERT(eng_find_menu_btn("AHhb") == NULL);
    engMenuBtn_t const *learn_bolt = eng_find_menu_btn("A008");
    T_NOT_NULL(learn_bolt);
    if (learn_bolt) {
        T_ASSERT(strstr(learn_bolt->tooltip, "Learn Custom Bolt") != NULL);
        T_EQ((char)learn_bolt->hotkey, 'Q');
    }

    /* Learning A008 lets "thunderbolt" cast while "holybolt" is refused. */
    T_ASSERT(G_HeroLearnSkill(hero, ENG_T_A008));
    T_ASSERT(!G_IssueTargetOrderById(hero, G_OrderId("holybolt"), enemy));
    T_ASSERT(G_IssueTargetOrderById(hero, G_OrderId("thunderbolt"), enemy));

    /* Nrob Demolish passive indicator switches to ANd1 when stock ANeg rank 1 is learned. */
    edict_t *nrob = eng_spawn_hero(MAKEFOURCC('N','r','o','b'), &eng_tinker_abils, 10);
    gameCommandButton_t btns[COMMAND_CARD_CELLS];
    uint8_t count = G_GetCommandButtons(nrob, btns, COMMAND_CARD_CELLS);
    T_NOT_NULL(eng_find_btn(btns, count, "ANde"));
    T_ASSERT(G_HeroLearnSkill(nrob, ENG_T_ANEG));
    count = G_GetCommandButtons(nrob, btns, COMMAND_CARD_CELLS);
    T_ASSERT(eng_find_btn(btns, count, "ANde") == NULL);
    T_NOT_NULL(eng_find_btn(btns, count, "ANd1"));

    G_SetPlayerAbilityAvailable(p0, MAKEFOURCC('A','0','1','1'), true);
    G_SetMapAbilityOverrides(level.mapinfo);
    G_TestPopAbilityConfig();
    G_SetSLKRows("AbilityData", prev); free_slk_rows(rows);
}

#endif /* BZ_TESTS */
