#ifdef BZ_TESTS
/*
 * t_sharpandshiny.c — the sharpandshiny chat cheat (issue #623), as 1.29.2 measured it
 * (docs/games/warcraft-3/chat-cheats.md): each typing raises every upgrade that has an effect1 in UpgradeData one
 * level, every race's alike, up to its maxlevel; an upgrade whose effect1 is "_" (Defend, the Masonry-less ones)
 * stays where it is.
 */
#include "test.h"
#include "../g_local.h"

slkTestData_t *parse_slk_string(char const *slk_text);
void free_slk_rows(slkTestData_t *rows);
void reset_entities(void);
void setup_test_world(void);

#define SAS_MELEE MAKEFOURCC('R','h','m','e') // Iron Forged Swords: effect1 ratd, maxlevel 3 (UpgradeData.slk)
#define SAS_BANNER MAKEFOURCC('R','h','a','n') // Animal War Training: effect1 rhpx, maxlevel 1
#define SAS_DEFEND MAKEFOURCC('R','h','d','e') // Defend: effect1 "_", maxlevel 1
#define SAS_ORC MAKEFOURCC('R','o','m','e') // the Orc's Melee Weapons: another race, raised too

/* UpgradeData.slk rows shaped as 1.29.2 authors them; Rhme's maxlevel is 2 here so the cap is the table's. */
static const char sas_upgrades[] =
    "ID;PWXL;N;E\nB;Y5;X3\n"
    "C;Y1;X1;K\"upgradeid\"\nC;Y1;X2;K\"maxlevel\"\nC;Y1;X3;K\"effect1\"\n"
    "C;Y2;X1;K\"Rhme\"\nC;Y2;X2;K2\nC;Y2;X3;K\"ratd\"\n"
    "C;Y3;X1;K\"Rhan\"\nC;Y3;X2;K1\nC;Y3;X3;K\"rhpx\"\n"
    "C;Y4;X1;K\"Rhde\"\nC;Y4;X2;K1\nC;Y4;X3;K\"_\"\n"
    "C;Y5;X1;K\"Rome\"\nC;Y5;X2;K3\nC;Y5;X3;K\"ratd\"\nE\n";

static void sas_say(cstring_t text) { G_ClientCommand(G_GetPlayerEntityByNumber(0), 2, (cstring_t[]){ "say", text }); }

static int32_t sas_level(uint32_t id) { return G_GetPlayerTechResearchedLevel(&game.clients[0], id); }

/* Three typings: Rhme stops at the table's 2, Rhan at 1, Rome reaches 3, Defend stays 0. */
TEST(wc3_sharpandshiny, raises_each_upgrade_with_an_effect_one_level_to_its_maximum) {
    slkTestData_t *rows = parse_slk_string(sas_upgrades), *old;
    gameClient_t *client = &game.clients[0];
    reset_entities(); setup_test_world();
    memset(client->tech, 0, sizeof(client->tech));
    old = G_SetSLKRows("UpgradeData", rows);
    T_ASSERT(G_IsSinglePlayer());
    sas_say("sharpandshiny");
    T_EQ(sas_level(SAS_MELEE), 1);
    T_EQ(sas_level(SAS_BANNER), 1);
    T_EQ(sas_level(SAS_DEFEND), 0);
    T_EQ(sas_level(SAS_ORC), 1);
    sas_say("SharpAndShiny");
    sas_say("sharpandshiny");
    T_EQ(sas_level(SAS_MELEE), 2);
    T_EQ(sas_level(SAS_BANNER), 1);
    T_EQ(sas_level(SAS_DEFEND), 0);
    T_EQ(sas_level(SAS_ORC), 3);
    memset(client->tech, 0, sizeof(client->tech));
    G_SetSLKRows("UpgradeData", old);
    free_slk_rows(rows);
    reset_entities(); setup_test_world();
}

#endif
