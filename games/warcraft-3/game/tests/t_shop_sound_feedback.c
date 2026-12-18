#ifdef BZ_TESTS
#include "t_utils.h"
#include "../audio/ability_sound.h"
#include "../skills/s_skills.h"
#include "../units/stock.h"

/* Issue #2792: Warcraft III 1.29.2 shop audio feedback measured across Probes 1-5
 * (docs/games/warcraft-3/neutral-shops.md#shop-audio-measured-in-1292):
 *  - Selecting a Neutral Passive shop (Aneu/Ane2/Sellitems/Sellunits) speaks its UnitAckSounds
 *    What line to the selecting player only when an eligible patron is in range, and plays
 *    InterfaceClick otherwise; non-customer Neutral Passive buildings (Gold Mine) speak What
 *    directly; owned shops speak What; foreign shops play InterfaceClick.
 *  - Clicking a shop merchandise / Awaken / Select User command button plays one InterfaceClick
 *    (even across multi-selected shops); scripted purchases play no InterfaceClick.
 *  - Buying an ordinary/charged item plays no ItemGet (PickUpItem.wav is world pickup only);
 *    powerups still play their ability Effectsound (3D at the patron).
 *  - Hiring a mercenary/Tavern Hero and awakening a dead Hero queue the unit's Ready sound
 *    (owner-only); multi-selected unit shops queue Ready once rather than overlapping N voices.
 *  - Pawning an item plays Apit's Effectsound (ReceiveGold) as a 3D world sound at the selling
 *    carrier's position, even when the refund is 0 gold or lumber-only, and never plays ItemDrop. */

#define SSF_MAX_SOUNDS 32

typedef struct {
    char alias[64];
    int index;
    edict_t *ent;
    int channel;
    vec3_t origin;
    bool positioned;
} ssfSoundEvent_t;

static struct {
    char aliases[64][64];
    int next_index;
    ssfSoundEvent_t events[SSF_MAX_SOUNDS];
    uint32_t count;
} ssf_cap;

static void ssf_clear_events(void) { ssf_cap.count = 0; }

static int ssf_sound_index_alias(cstring_t path, cstring_t alias) {
    cstring_t key = alias && *alias ? alias : path;
    if (!key || !*key) return 0;
    for (int i = 1; i < ssf_cap.next_index; i++) {
        if (!strcmp(ssf_cap.aliases[i], key)) return i;
    }
    if (ssf_cap.next_index >= 64) return 0;
    int const idx = ssf_cap.next_index++;
    strlcpy(ssf_cap.aliases[idx], key, sizeof(ssf_cap.aliases[idx]));
    return idx;
}

static int ssf_sound_index(cstring_t path) { return ssf_sound_index_alias(path, NULL); }

static void ssf_emit_sound(vec3_t const *origin, edict_t *ent, int channel, int sound,
                           float volume, float attenuation, float timeofs, soundPolicy_t const *policy) {
    (void)volume; (void)attenuation; (void)timeofs; (void)policy;
    if (ssf_cap.count >= SSF_MAX_SOUNDS) return;
    ssfSoundEvent_t *ev = &ssf_cap.events[ssf_cap.count++];
    memset(ev, 0, sizeof(*ev));
    ev->index = sound;
    ev->ent = ent;
    ev->channel = channel;
    ev->positioned = origin != NULL;
    if (origin) ev->origin = *origin;
    if (sound > 0 && sound < ssf_cap.next_index) strlcpy(ev->alias, ssf_cap.aliases[sound], sizeof(ev->alias));
}

static uint32_t ssf_count_prefix(cstring_t prefix) {
    size_t const len = strlen(prefix);
    uint32_t hits = 0;
    FOR_LOOP(i, ssf_cap.count) if (!strncmp(ssf_cap.events[i].alias, prefix, len)) hits++;
    return hits;
}

static ssfSoundEvent_t const *ssf_find_prefix(cstring_t prefix) {
    size_t const len = strlen(prefix);
    FOR_LOOP(i, ssf_cap.count) if (!strncmp(ssf_cap.events[i].alias, prefix, len)) return &ssf_cap.events[i];
    return NULL;
}

static char const ssf_abilities[] =
    "C;Y1;X1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"DataA1\"\nC;X4;K\"DataB1\"\nC;X5;K\"DataC1\"\nC;X6;K\"DataD1\"\n"
    "C;Y2;X1;K\"Aneu\"\nC;X2;K\"Aneu\"\nC;X3;K450\nC;X4;K1\nC;X5;K1\nC;X6;K1\n"
    "C;Y3;X1;K\"Ane2\"\nC;X2;K\"Aneu\"\nC;X3;K450\nC;X4;K16\nC;X5;K0\nC;X6;K0\n"
    "C;Y4;X1;K\"Aall\"\nC;X2;K\"Aall\"\nC;X3;K450\nC;X4;K1\nC;X5;K1\nC;X6;K1\n"
    "C;Y5;X1;K\"Apit\"\nC;X2;K\"Apit\"\nC;X3;K0\nC;X4;K0\nC;X5;K0\nC;X6;K0\n"
    "C;Y6;X1;K\"A001\"\nC;X2;K\"Apit\"\nC;X3;K0\nC;X4;K0\nC;X5;K0\nC;X6;K0\n"
    "C;Y7;X1;K\"Aawa\"\nC;X2;K\"Aawa\"\nC;X3;K0\nC;X4;K0\nC;X5;K0\nC;X6;K0\n"
    "C;Y8;X1;K\"AInv\"\nC;X2;K\"AInv\"\nC;X3;K6\nC;X4;K0\nC;X5;K1\nC;X6;K1\n"
    "C;Y9;X1;K\"AIgo\"\nC;X2;K\"AIgo\"\nC;X3;K200\nC;X4;K0\nC;X5;K0\nC;X6;K0\nE\n";

static char const ssf_unit_balance[] =
    "C;Y1;X1;K\"unitBalanceID\"\nC;X2;K\"goldcost\"\nC;X3;K\"lumbercost\"\nC;X4;K\"fused\"\n"
    "C;X5;K\"stockMax\"\nC;X6;K\"stockRegen\"\nC;X7;K\"stockStart\"\nC;X8;K\"bldtm\"\nC;X9;K\"HP\"\n"
    "C;X10;K\"STR\"\nC;X11;K\"AGI\"\nC;X12;K\"INT\"\nC;X13;K\"collision\"\n"
    "C;Y2;X1;K\"nftb\"\nC;X2;K245\nC;X3;K30\nC;X4;K3\nC;X5;K2\nC;X6;K60\nC;X7;K0\nC;X8;K5\nC;X9;K450\nC;X13;K32\n"
    "C;Y3;X1;K\"Nalc\"\nC;X2;K425\nC;X3;K135\nC;X4;K5\nC;X5;K1\nC;X6;K60\nC;X7;K0\nC;X8;K55\nC;X9;K650\nC;X10;K25\nC;X11;K10\nC;X12;K18\nC;X13;K32\n"
    "C;Y4;X1;K\"Hamg\"\nC;X2;K425\nC;X3;K100\nC;X4;K5\nC;X5;K0\nC;X6;K0\nC;X7;K0\nC;X8;K55\nC;X9;K450\nC;X10;K14\nC;X11;K17\nC;X12;K19\nC;X13;K32\n"
    "C;Y5;X1;K\"Hpal\"\nC;X2;K425\nC;X3;K100\nC;X4;K5\nC;X5;K0\nC;X6;K0\nC;X7;K0\nC;X8;K55\nC;X9;K650\nC;X10;K22\nC;X11;K13\nC;X12;K17\nC;X13;K32\n"
    "C;Y6;X1;K\"ngme\"\nC;X2;K0\nC;X3;K0\nC;X4;K0\nC;X5;K0\nC;X6;K0\nC;X7;K0\nC;X8;K1\nC;X9;K1000\nC;X13;K50\n"
    "C;Y7;X1;K\"nmer\"\nC;X2;K0\nC;X3;K0\nC;X4;K0\nC;X5;K0\nC;X6;K0\nC;X7;K0\nC;X8;K1\nC;X9;K1000\nC;X13;K50\n"
    "C;Y8;X1;K\"ntav\"\nC;X2;K0\nC;X3;K0\nC;X4;K0\nC;X5;K0\nC;X6;K0\nC;X7;K0\nC;X8;K1\nC;X9;K1000\nC;X13;K50\n"
    "C;Y9;X1;K\"hvlt\"\nC;X2;K0\nC;X3;K0\nC;X4;K0\nC;X5;K0\nC;X6;K0\nC;X7;K0\nC;X8;K1\nC;X9;K500\nC;X13;K50\n"
    "C;Y10;X1;K\"nmrk\"\nC;X2;K0\nC;X3;K0\nC;X4;K0\nC;X5;K0\nC;X6;K0\nC;X7;K0\nC;X8;K1\nC;X9;K1000\nC;X13;K50\n"
    "C;Y11;X1;K\"ngol\"\nC;X2;K0\nC;X3;K0\nC;X4;K0\nC;X5;K0\nC;X6;K0\nC;X7;K0\nC;X8;K1\nC;X9;K1000\nC;X13;K50\nE\n";

static char const ssf_unit_data[] =
    "C;Y1;X1;K\"unitID\"\nC;X2;K\"targType\"\nC;X3;K\"race\"\n"
    "C;Y2;X1;K\"ngme\"\nC;X2;K\"structure\"\nC;X3;K\"other\"\n"
    "C;Y3;X1;K\"nmer\"\nC;X2;K\"structure\"\nC;X3;K\"other\"\n"
    "C;Y4;X1;K\"ntav\"\nC;X2;K\"structure\"\nC;X3;K\"other\"\n"
    "C;Y5;X1;K\"hvlt\"\nC;X2;K\"structure\"\nC;X3;K\"human\"\n"
    "C;Y6;X1;K\"nmrk\"\nC;X2;K\"structure\"\nC;X3;K\"other\"\n"
    "C;Y7;X1;K\"ngol\"\nC;X2;K\"structure\"\nC;X3;K\"other\"\n"
    "C;Y8;X1;K\"nftb\"\nC;X2;K\"ground\"\nC;X3;K\"creeps\"\n"
    "C;Y9;X1;K\"Nalc\"\nC;X2;K\"ground\"\nC;X3;K\"other\"\n"
    "C;Y10;X1;K\"Hamg\"\nC;X2;K\"ground\"\nC;X3;K\"human\"\n"
    "C;Y11;X1;K\"Hpal\"\nC;X2;K\"ground\"\nC;X3;K\"human\"\nE\n";

static char const ssf_unit_ui[] =
    "C;Y1;X1;K\"unitUIID\"\nC;X2;K\"file\"\nC;X3;K\"unitSound\"\n"
    "C;Y2;X1;K\"ngme\"\nC;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\nC;X3;K\"Merchant\"\n"
    "C;Y3;X1;K\"nmer\"\nC;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\nC;X3;K\"Mercenary\"\n"
    "C;Y4;X1;K\"ntav\"\nC;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\nC;X3;K\"Cantina\"\n"
    "C;Y5;X1;K\"hvlt\"\nC;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\nC;X3;K\"ArcaneVault\"\n"
    "C;Y6;X1;K\"nmrk\"\nC;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\nC;X3;K\"Marketplace\"\n"
    "C;Y7;X1;K\"ngol\"\nC;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\nC;X3;K\"GoldMine\"\n"
    "C;Y8;X1;K\"nftb\"\nC;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\nC;X3;K\"ForestTroll\"\n"
    "C;Y9;X1;K\"Nalc\"\nC;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\nC;X3;K\"HeroGoblinAlchemist\"\n"
    "C;Y10;X1;K\"Hamg\"\nC;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\nC;X3;K\"HeroArchMage\"\n"
    "C;Y11;X1;K\"Hpal\"\nC;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\nC;X3;K\"HeroPaladin\"\nE\n";

static char const ssf_items[] =
    "C;Y1;X1;K\"itemID\"\nC;X2;K\"file\"\nC;X3;K\"goldcost\"\nC;X4;K\"lumbercost\"\n"
    "C;X5;K\"stockMax\"\nC;X6;K\"stockRegen\"\nC;X7;K\"stockStart\"\nC;X8;K\"pawnable\"\n"
    "C;X9;K\"powerup\"\nC;X10;K\"usable\"\nC;X11;K\"perishable\"\nC;X12;K\"abilList\"\nC;X13;K\"uses\"\n"
    "C;Y2;X1;K\"cnob\"\nC;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\nC;X3;K175\nC;X4;K0\nC;X5;K3\nC;X6;K60\nC;X7;K0\nC;X8;K1\nC;X9;K0\nC;X10;K0\nC;X11;K0\nC;X12;K\"\"\nC;X13;K0\n"
    "C;Y3;X1;K\"sreg\"\nC;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\nC;X3;K100\nC;X4;K0\nC;X5;K3\nC;X6;K60\nC;X7;K0\nC;X8;K1\nC;X9;K0\nC;X10;K0\nC;X11;K0\nC;X12;K\"\"\nC;X13;K2\n"
    "C;Y4;X1;K\"gold\"\nC;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\nC;X3;K150\nC;X4;K0\nC;X5;K3\nC;X6;K60\nC;X7;K0\nC;X8;K1\nC;X9;K1\nC;X10;K1\nC;X11;K1\nC;X12;K\"AIgo\"\nC;X13;K1\n"
    "C;Y5;X1;K\"ratc\"\nC;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\nC;X3;K0\nC;X4;K0\nC;X5;K2\nC;X6;K60\nC;X7;K0\nC;X8;K1\nC;X9;K0\nC;X10;K0\nC;X11;K0\nC;X12;K\"\"\nC;X13;K0\n"
    "C;Y6;X1;K\"phea\"\nC;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\nC;X3;K150\nC;X4;K0\nC;X5;K1\nC;X6;K60\nC;X7;K440\nC;X8;K1\nC;X9;K0\nC;X10;K0\nC;X11;K0\nC;X12;K\"\"\nC;X13;K1\nE\n";

static char const ssf_unit_ack_sounds[] =
    "C;Y1;X1;K\"SoundName\"\nC;X2;K\"FileNames\"\nC;X3;K\"DirectoryBase\"\nC;X4;K\"Volume\"\nC;X5;K\"Priority\"\nC;X6;K\"Channel\"\n"
    "C;Y2;X1;K\"MerchantWhat\"\nC;X2;K\"GoblinMerchantWhat1.wav\"\nC;X3;K\"Sound\\Buildings\\Other\\Merchant\\\"\nC;X4;K90\nC;X5;K1000\nC;X6;K\"1\"\n"
    "C;Y3;X1;K\"MercenaryWhat\"\nC;X2;K\"MercenaryWhat1.wav\"\nC;X3;K\"Buildings\\Other\\Mercenary\\\"\nC;X4;K90\nC;X5;K1000\nC;X6;K\"1\"\n"
    "C;Y4;X1;K\"CantinaWhat\"\nC;X2;K\"Cantina.wav\"\nC;X3;K\"Buildings\\Other\\Tavern\\\"\nC;X4;K90\nC;X5;K1000\nC;X6;K\"1\"\n"
    "C;Y5;X1;K\"ArcaneVaultWhat\"\nC;X2;K\"ArcaneVaultWhat1.wav\"\nC;X3;K\"Buildings\\Human\\ArcaneVault\\\"\nC;X4;K90\nC;X5;K1000\nC;X6;K\"1\"\n"
    "C;Y6;X1;K\"MarketplaceWhat\"\nC;X2;K\"Marketplace.wav\"\nC;X3;K\"Buildings\\Other\\Marketplace\\\"\nC;X4;K90\nC;X5;K1000\nC;X6;K\"1\"\n"
    "C;Y7;X1;K\"GoldMineWhat\"\nC;X2;K\"GoldMineWhat1.wav\"\nC;X3;K\"Buildings\\Other\\GoldMine\\\"\nC;X4;K90\nC;X5;K1000\nC;X6;K\"1\"\n"
    "C;Y8;X1;K\"ForestTrollReady\"\nC;X2;K\"ForestTrollReady1.wav\"\nC;X3;K\"Units\\Creeps\\ForestTroll\\\"\nC;X4;K127\nC;X5;K1000\nC;X6;K\"4\"\n"
    "C;Y9;X1;K\"HeroGoblinAlchemistReady\"\nC;X2;K\"HeroAlchemistReady1.wav\"\nC;X3;K\"Units\\Creeps\\HEROGoblinALCHEMIST\\\"\nC;X4;K127\nC;X5;K1000\nC;X6;K\"4\"\n"
    "C;Y10;X1;K\"HeroArchMageReady\"\nC;X2;K\"HeroArchMageReady1.wav\"\nC;X3;K\"Units\\Human\\HeroArchMage\\\"\nC;X4;K127\nC;X5;K1000\nC;X6;K\"4\"\nE\n";

static char const ssf_ui_sounds[] =
    "C;Y1;X1;K\"SoundName\"\nC;X2;K\"FileNames\"\nC;X3;K\"DirectoryBase\"\nC;X4;K\"Volume\"\nC;X5;K\"Priority\"\nC;X6;K\"Channel\"\n"
    "C;Y2;X1;K\"InterfaceClick\"\nC;X2;K\"MouseClick1.wav\"\nC;X3;K\"Sound\\Interface\\\"\nC;X4;K127\nC;X5;K1000\nC;X6;K\"8\"\n"
    "C;Y3;X1;K\"InterfaceError\"\nC;X2;K\"Error.wav\"\nC;X3;K\"Sound\\Interface\\\"\nC;X4;K127\nC;X5;K1000\nC;X6;K\"8\"\n"
    "C;Y4;X1;K\"ItemGet\"\nC;X2;K\"PickUpItem.wav\"\nC;X3;K\"Sound\\Interface\\\"\nC;X4;K60\nC;X5;K1000\nC;X6;K\"8\"\n"
    "C;Y5;X1;K\"ItemDrop\"\nC;X2;K\"HeroDropItem1.wav\"\nC;X3;K\"Sound\\Interface\\\"\nC;X4;K60\nC;X5;K1000\nC;X6;K\"8\"\n"
    "C;Y6;X1;K\"NoGoldHuman\"\nC;X2;K\"KnightNoGold1.wav\"\nC;X3;K\"Sound\\Interface\\Warning\\Human\\\"\nC;X4;K105\nC;X5;K10\nC;X6;K\"8\"\n"
    "C;Y7;X1;K\"InventoryFullHuman\"\nC;X2;K\"KnightInventoryFull1.wav\"\nC;X3;K\"Sound\\Interface\\Warning\\Human\\\"\nC;X4;K105\nC;X5;K10\nC;X6;K\"8\"\nE\n";

static char const ssf_ability_sounds[] =
    "C;Y1;X1;K\"SoundName\"\nC;X2;K\"FileNames\"\nC;X3;K\"DirectoryBase\"\nC;X4;K\"Volume\"\nC;X5;K\"Priority\"\nC;X6;K\"Channel\"\n"
    "C;Y2;X1;K\"ReceiveGold\"\nC;X2;K\"ReceiveGold.wav\"\nC;X3;K\"Abilities\\Spells\\Items\\ResourceItems\\\"\nC;X4;K127\nC;X5;K10\nC;X6;K\"13\"\n"
    "C;Y3;X1;K\"CustomPawnCue\"\nC;X2;K\"CustomPawn.wav\"\nC;X3;K\"Abilities\\Spells\\Items\\ResourceItems\\\"\nC;X4;K127\nC;X5;K10\nC;X6;K\"13\"\nE\n";

static char const ssf_config[] =
    "[Apit]\nEffectsound=ReceiveGold\n"
    "[A001]\nEffectsound=CustomPawnCue\n"
    "[AIgo]\nEffectsound=ReceiveGold\n"
    "[Anei]\nArt=BTNSelectUnit.blp\nButtonpos=3,2\n"
    "[cnob]\nArt=BTNCirclet.blp\nButtonpos=0,0\n"
    "[sreg]\nArt=BTNScroll.blp\nButtonpos=0,0\n"
    "[gold]\nArt=BTNGold.blp\nButtonpos=1,0\n"
    "[phea]\nArt=BTNPotion.blp\nButtonpos=2,0\n"
    "[nftb]\nArt=BTNForestTroll.blp\nButtonpos=0,0\n"
    "[Nalc]\nArt=BTNHeroAlchemist.blp\nButtonpos=0,0\n"
    "[Hamg]\nArt=BTNHeroArchMage.blp\nAwakentip=Revive Archmage\n"
    "[Errors]\nNogold=Not enough gold.\nInventoryfull=Inventory is full.\nOutofstock=Out of stock.\n";

static char const ssf_misc[] =
    "[Misc]\nPawnItemRate=0.5\nPawnItemRange=300\nGiveItemRange=150\n"
    "HeroMaxAwakenCostGold=1400\nHeroMaxAwakenCostLumber=350\n"
    "HeroAwakenManaStart=0\nHeroAwakenManaFactor=0.0\nHeroAwakenLifeFactor=0.5\n"
    "AwakenBaseFactor=.80\nAwakenLevelFactor=.20\nAwakenBaseLumberFactor=.80\nAwakenLumberLevelFactor=.20\n"
    "AwakenMaxFactor=8.0\n";

static cstring_t const ssf_tables[8] = {
    "AbilityData", "UnitBalance", "UnitData", "UnitUI",
    "ItemData", "UnitAckSounds", "UISounds", "AbilitySounds",
};

typedef struct {
    slkTestData_t *rows[8], *old[8];
    gameTestMedia_t media;
    void (*old_write)(pfWriteType_t, void const *);
    void (*old_unicast)(edict_t *);
    bool old_connected;
    edict_t *player;
    gameClient_t *client;
    stbIniCache_t old_misc;
} ssfFix_t;

static void ssf_noop_write(pfWriteType_t type, void const *data) { (void)type; (void)data; }
static void ssf_noop_unicast(edict_t *recipient) { (void)recipient; }

static void ssf_begin(ssfFix_t *f) {
    char const *const text[8] = {
        ssf_abilities, ssf_unit_balance, ssf_unit_data, ssf_unit_ui,
        ssf_items, ssf_unit_ack_sounds, ssf_ui_sounds, ssf_ability_sounds,
    };
    memset(f, 0, sizeof(*f));
    reset_entities();
    setup_test_world();
    G_ResetClientViews();
    G_ResetSoundPresentationState();
    G_CommandErrorReset();
    ((mapInfo_t *)level.mapinfo)->fileFormat = 24;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    FOR_LOOP(i, 8) f->rows[i] = parse_slk_string(text[i]), f->old[i] = G_SetSLKRows(ssf_tables[i], f->rows[i]);
    T_ASSERT(G_TestPushAbilityConfig(ssf_config));
    f->old_misc = game.config.misc;
    game.config.misc = (stbIniCache_t){ 0 };
    T_ASSERT(Stb_IniCacheLoadBuffer(&game.config.misc, ssf_misc));
    f->media = game_test_media;
    memset(&ssf_cap, 0, sizeof(ssf_cap));
    ssf_cap.next_index = 1;
    game_test_media.SoundIndex = ssf_sound_index;
    game_test_media.SoundIndexAlias = ssf_sound_index_alias;
    game_test_media.SoundPolicy = ssf_emit_sound;
    f->player = G_GetPlayerEntityByNumber(0);
    f->client = f->player->client;
    f->client->ps.number = 0;
    f->client->ps.race = kPlayerRaceHuman;
    f->old_connected = f->client->connected;
    f->client->connected = true;
    f->client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 5000;
    f->client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 5000;
    f->client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = 50;
    f->old_write = gi.Write;
    f->old_unicast = gi.unicast;
    gi.Write = ssf_noop_write;
    gi.unicast = ssf_noop_unicast;
    level.time = 10000;
}

static void ssf_end(ssfFix_t *f) {
    gi.Write = f->old_write;
    gi.unicast = f->old_unicast;
    f->client->connected = f->old_connected;
    game_test_media = f->media;
    Stb_IniCacheFree(&game.config.misc);
    game.config.misc = f->old_misc;
    G_ResetClientViews();
    G_ResetSoundPresentationState();
    reset_entities();
    G_TestPopAbilityConfig();
    for (int i = 7; i >= 0; i--) {
        free_slk_rows(G_SetSLKRows(ssf_tables[i], f->old[i]));
        free_slk_rows(f->old[i]);
    }
}

static edict_t *ssf_unit(uint32_t id, uint32_t player, float x, float y,
                         UnitProfile_t const *profile, UnitAbilities_t const *abils) {
    static UnitProfile_t const empty_profile = { 0 };
    static UnitAbilities_t const empty_abils = { 0 };
    edict_t *u = alloc_test_unit(id, x, y);
    u->s.player = player;
    u->s.model = 1;
    u->svflags |= SVF_MONSTER;
    u->targtype = TARG_GROUND;
    u->collision = 32.0f;
    u->health.value = u->health.max_value = 500.0f;
    u->data.UnitProfile = profile ? profile : &empty_profile;
    u->data.UnitAbilities = abils ? abils : &empty_abils;
    u->data.UnitBalance = G_UnitBalance(id);
    u->data.UnitData = G_UnitData(id);
    u->data.UnitUI = G_UnitUI(id);
    if (u->data.UnitData && u->data.UnitData->targetType && !strcmp(u->data.UnitData->targetType, "structure")) {
        u->s.flags |= EF_BUILDING;
        u->targtype = TARG_STRUCTURE;
    }
    u->spawn_time = 1000; /* past SHOP_OPEN_DELAY (2000ms) at level.time=10000 */
    u->stand = unit_stand;
    G_RegisterUnitSounds(u);
    gi.LinkEntity(u);
    return u;
}

static void ssf_select_cmd(edict_t *player, edict_t *target) {
    char num[16];
    snprintf(num, sizeof(num), "%u", target->s.number);
    G_ClientCommand(player, 2, (cstring_t[]){ "select", num });
}

static void ssf_button_cmd(edict_t *player, cstring_t cmd) {
    G_ClientCommand(player, 2, (cstring_t[]){ "button", cmd });
}

static void ssf_flush_entity_sounds(void) { G_RunEntities(); }

TEST(wc3_shop_sound_feedback, neutral_shop_selection_speaks_what_with_patron_and_click_without) {
    static UnitProfile_t const ngme_prof = { .sellItems = "cnob" };
    static UnitAbilities_t const ngme_abil = { .abilList = "Aneu,Apit" };
    static UnitProfile_t const nmer_prof = { .sellUnits = "nftb" };
    static UnitAbilities_t const nmer_abil = { .abilList = "Ane2" };
    static UnitProfile_t const ntav_prof = { .sellUnits = "Nalc" };
    static UnitAbilities_t const ntav_abil = { .abilList = "Ane2,Aawa" };
    static UnitAbilities_t const nmrk_abil = { .abilList = "Aneu,Apit" };
    static UnitProfile_t const hvlt_prof = { .makeItems = "sreg" };
    static UnitAbilities_t const hvlt_abil = { .abilList = "Aall,Apit" };
    static UnitAbilities_t const hero_abil = { .abilList = "AInv" };
    ssfFix_t f;
    ssf_begin(&f);

    edict_t *ngme = ssf_unit(FS_SLKKey("ngme"), PLAYER_NEUTRAL_PASSIVE, 0.0f, 0.0f, &ngme_prof, &ngme_abil);
    edict_t *nmer = ssf_unit(FS_SLKKey("nmer"), PLAYER_NEUTRAL_PASSIVE, 1200.0f, 0.0f, &nmer_prof, &nmer_abil);
    edict_t *ntav = ssf_unit(FS_SLKKey("ntav"), PLAYER_NEUTRAL_PASSIVE, 2400.0f, 0.0f, &ntav_prof, &ntav_abil);
    edict_t *nmrk = ssf_unit(FS_SLKKey("nmrk"), PLAYER_NEUTRAL_PASSIVE, 3600.0f, 0.0f, NULL, &nmrk_abil);
    edict_t *ngol = ssf_unit(FS_SLKKey("ngol"), PLAYER_NEUTRAL_PASSIVE, 4800.0f, 0.0f, NULL, NULL);
    edict_t *hvlt = ssf_unit(FS_SLKKey("hvlt"), 0, 6000.0f, 0.0f, &hvlt_prof, &hvlt_abil);
    edict_t *enemy_ngme = ssf_unit(FS_SLKKey("ngme"), 1, 7200.0f, 0.0f, &ngme_prof, &ngme_abil);
    edict_t *hero = ssf_unit(FS_SLKKey("Hpal"), 0, -2000.0f, 0.0f, NULL, &hero_abil);

    /* Without any nearby patron: Neutral Passive shops play InterfaceClick, not What. */
    ssf_clear_events();
    ssf_select_cmd(f.player, ngme);
    T_EQ(ssf_count_prefix("InterfaceClick"), 1u);
    T_EQ(ssf_count_prefix("MerchantWhat"), 0u);

    ssf_clear_events();
    ssf_select_cmd(f.player, nmer);
    T_EQ(ssf_count_prefix("InterfaceClick"), 1u);
    T_EQ(ssf_count_prefix("MercenaryWhat"), 0u);

    ssf_clear_events();
    ssf_select_cmd(f.player, ntav);
    T_EQ(ssf_count_prefix("InterfaceClick"), 1u);
    T_EQ(ssf_count_prefix("CantinaWhat"), 0u);

    ssf_clear_events();
    ssf_select_cmd(f.player, nmrk);
    T_EQ(ssf_count_prefix("InterfaceClick"), 1u);
    T_EQ(ssf_count_prefix("MarketplaceWhat"), 0u);

    ssfSoundEvent_t const *ev;
    /* Negative control: non-customer Neutral Passive Gold Mine speaks GoldMineWhat even alone. */
    ssf_clear_events();
    ssf_select_cmd(f.player, ngol);
    T_EQ(ssf_count_prefix("GoldMineWhat"), 1u);
    T_EQ(ssf_count_prefix("InterfaceClick"), 0u);
    ev = ssf_find_prefix("GoldMineWhat");
    T_NOT_NULL(ev);
    if (ev) T_EQ(ev->ent, f.player);

    /* With a patron in range: Neutral Passive shops speak their What sound to the selecting player. */
    hero->s.origin2 = (vec2_t){ 100.0f, 0.0f };
    ssf_clear_events();
    ssf_select_cmd(f.player, ngme);
    T_EQ(ssf_count_prefix("MerchantWhat"), 1u);
    T_EQ(ssf_count_prefix("InterfaceClick"), 0u);
    ev = ssf_find_prefix("MerchantWhat");
    T_NOT_NULL(ev);
    if (ev) T_EQ(ev->ent, f.player);

    hero->s.origin2 = (vec2_t){ 1300.0f, 0.0f };
    ssf_clear_events();
    ssf_select_cmd(f.player, nmer);
    T_EQ(ssf_count_prefix("MercenaryWhat"), 1u);
    ev = ssf_find_prefix("MercenaryWhat");
    T_NOT_NULL(ev);
    if (ev) T_EQ(ev->ent, f.player);

    hero->s.origin2 = (vec2_t){ 2500.0f, 0.0f };
    ssf_clear_events();
    ssf_select_cmd(f.player, ntav);
    T_EQ(ssf_count_prefix("CantinaWhat"), 1u);
    ev = ssf_find_prefix("CantinaWhat");
    T_NOT_NULL(ev);
    if (ev) T_EQ(ev->ent, f.player);

    hero->s.origin2 = (vec2_t){ 3700.0f, 0.0f };
    ssf_clear_events();
    ssf_select_cmd(f.player, nmrk);
    T_EQ(ssf_count_prefix("MarketplaceWhat"), 1u);
    ev = ssf_find_prefix("MarketplaceWhat");
    T_NOT_NULL(ev);
    if (ev) T_EQ(ev->ent, f.player);

    /* Owned race shop speaks its What line via normal controllable selection; enemy shop plays InterfaceClick. */
    ssf_clear_events();
    ssf_select_cmd(f.player, hvlt);
    ssf_flush_entity_sounds();
    T_EQ(ssf_count_prefix("ArcaneVaultWhat"), 1u);

    ssf_clear_events();
    ssf_select_cmd(f.player, enemy_ngme);
    T_EQ(ssf_count_prefix("InterfaceClick"), 1u);
    T_EQ(ssf_count_prefix("MerchantWhat"), 0u);

    /* Non-building Neutral Passive mobile shop still follows the patron-gated greeting rule. */
    edict_t *mobile_shop = ssf_unit(FS_SLKKey("ngme"), PLAYER_NEUTRAL_PASSIVE, 8400.0f, 0.0f, &ngme_prof, &ngme_abil);
    mobile_shop->s.flags &= ~EF_BUILDING;
    ssf_clear_events();
    ssf_select_cmd(f.player, mobile_shop);
    T_EQ(ssf_count_prefix("InterfaceClick"), 1u);
    T_EQ(ssf_count_prefix("MerchantWhat"), 0u);
    hero->s.origin2 = (vec2_t){ 8500.0f, 0.0f };
    ssf_clear_events();
    ssf_select_cmd(f.player, mobile_shop);
    T_EQ(ssf_count_prefix("MerchantWhat"), 1u);

    ssf_end(&f);
}

TEST(wc3_shop_sound_feedback, item_purchase_plays_click_without_itemget_while_powerup_and_world_pickup_work) {
    static UnitProfile_t const ngme_prof = { .sellItems = "cnob,sreg,gold,phea" };
    static UnitAbilities_t const ngme_abil = { .abilList = "Aneu,Apit" };
    static UnitAbilities_t const hero_abil = { .abilList = "AInv" };
    ssfFix_t f;
    ssf_begin(&f);

    edict_t *ngme = ssf_unit(FS_SLKKey("ngme"), PLAYER_NEUTRAL_PASSIVE, 200.0f, 0.0f, &ngme_prof, &ngme_abil);
    edict_t *hero = ssf_unit(FS_SLKKey("Hpal"), 0, 50.0f, 0.0f, NULL, &hero_abil);
    G_SelectEntity(f.client, ngme);
    G_FocusSelectedUnit(f.client, ngme);

    /* UI click buying ordinary item: 1 InterfaceClick, 0 ItemGet, 0 ReceiveGold. */
    ssf_clear_events();
    ssf_button_cmd(f.player, "cnob");
    ssf_flush_entity_sounds();
    T_NOT_NULL(G_InventoryItem(hero, 0));
    T_EQ(ssf_count_prefix("InterfaceClick"), 1u);
    T_EQ(ssf_count_prefix("ItemGet"), 0u);
    T_EQ(ssf_count_prefix("ReceiveGold"), 0u);

    /* Scripted purchase: no InterfaceClick and no ItemGet. */
    ssf_clear_events();
    T_ASSERT(G_ShopSell(f.player, ngme, FS_SLKKey("sreg")));
    ssf_flush_entity_sounds();
    T_NOT_NULL(G_InventoryItem(hero, 1));
    T_EQ(ssf_count_prefix("InterfaceClick"), 0u);
    T_EQ(ssf_count_prefix("ItemGet"), 0u);

    /* UI click buying powerup (gold / AIgo): 1 InterfaceClick + 3D ReceiveGold at patron, 0 ItemGet. */
    ssf_clear_events();
    ssf_button_cmd(f.player, "gold");
    ssf_flush_entity_sounds();
    T_EQ(ssf_count_prefix("InterfaceClick"), 1u);
    T_EQ(ssf_count_prefix("ReceiveGold"), 1u);
    T_EQ(ssf_count_prefix("ItemGet"), 0u);
    ssfSoundEvent_t const *ev = ssf_find_prefix("ReceiveGold");
    T_NOT_NULL(ev);
    if (ev) {
        T_ASSERT(ev->positioned);
        T_FEQ(ev->origin.x, 50.0f, 0.01f);
    }

    /* Positive control: picking up a ground item still queues ItemGet. */
    ssf_clear_events();
    edict_t *ground = SP_SpawnAtLocation(FS_SLKKey("cnob"), 0, &MAKE(vec2_t, 60.0f, 0.0f));
    T_NOT_NULL(ground);
    T_ASSERT(G_PickupItem(hero, ground));
    ssf_flush_entity_sounds();
    T_EQ(ssf_count_prefix("ItemGet"), 1u);

    /* Full-inventory ordinary item click: 1 InterfaceClick + 1 error cue; full-inventory powerup still succeeds with 3D ReceiveGold. */
    FOR_LOOP(i, 6) {
        if (G_InventoryItem(hero, i)) continue;
        edict_t *filler = SP_SpawnAtLocation(FS_SLKKey("cnob"), 0, &hero->s.origin2);
        T_ASSERT(G_AddItemToSlot(hero, filler, i));
    }
    ssf_clear_events();
    ssf_button_cmd(f.player, "cnob");
    T_EQ(ssf_count_prefix("InterfaceClick"), 1u);
    T_EQ(ssf_count_prefix("InterfaceError") + ssf_count_prefix("InventoryFullHuman"), 1u);

    ssf_clear_events();
    ssf_button_cmd(f.player, "gold");
    ssf_flush_entity_sounds();
    T_EQ(ssf_count_prefix("InterfaceClick"), 1u);
    T_EQ(ssf_count_prefix("ReceiveGold"), 1u);
    T_EQ(ssf_count_prefix("ItemGet"), 0u);

    /* Select User (Anei) command click plays InterfaceClick while a patron is present. */
    ssf_clear_events();
    ssf_button_cmd(f.player, SHOP_SELECT_USER_COMMAND);
    T_EQ(ssf_count_prefix("InterfaceClick"), 1u);

    /* Out-of-stock button click: 1 InterfaceClick + 1 InterfaceError. */
    G_CancelTargetMode(f.player);
    ssf_clear_events();
    ssf_button_cmd(f.player, "phea");
    T_EQ(ssf_count_prefix("InterfaceClick"), 1u);
    T_EQ(ssf_count_prefix("InterfaceError"), 1u);

    ssf_end(&f);
}

TEST(wc3_shop_sound_feedback, hire_mercenary_tavern_hero_and_awaken_play_ready_and_click) {
    static UnitProfile_t const nmer_prof = { .sellUnits = "nftb" };
    static UnitAbilities_t const nmer_abil = { .abilList = "Ane2" };
    static UnitProfile_t const ntav_prof = { .sellUnits = "Nalc" };
    static UnitAbilities_t const ntav_abil = { .abilList = "Ane2,Aawa" };
    static UnitAbilities_t const hero_abil = { .abilList = "AInv" };
    ssfFix_t f;
    ssf_begin(&f);

    edict_t *nmer = ssf_unit(FS_SLKKey("nmer"), PLAYER_NEUTRAL_PASSIVE, 200.0f, 0.0f, &nmer_prof, &nmer_abil);
    edict_t *ntav = ssf_unit(FS_SLKKey("ntav"), PLAYER_NEUTRAL_PASSIVE, 200.0f, 300.0f, &ntav_prof, &ntav_abil);
    ssf_unit(FS_SLKKey("Hpal"), 0, 50.0f, 150.0f, NULL, &hero_abil);
    edict_t *dead_hamg = ssf_unit(FS_SLKKey("Hamg"), 0, -500.0f, 0.0f, NULL, &hero_abil);
    dead_hamg->svflags |= SVF_DEADMONSTER;
    dead_hamg->health.value = 0.0f;
    G_AddRevival(dead_hamg)->awaiting = true;

    ssfSoundEvent_t const *ev;
    /* Mercenary Camp UI click: 1 InterfaceClick + owner-only ForestTrollReady. */
    G_SelectEntity(f.client, nmer);
    G_FocusSelectedUnit(f.client, nmer);
    ssf_clear_events();
    ssf_button_cmd(f.player, "nftb");
    ssf_flush_entity_sounds();
    T_EQ(ssf_count_prefix("InterfaceClick"), 1u);
    T_EQ(ssf_count_prefix("ForestTrollReady"), 1u);
    ev = ssf_find_prefix("ForestTrollReady");
    T_NOT_NULL(ev);
    if (ev) T_ASSERT((ev->channel & CHAN_OWNER) != 0);

    /* Tavern Hero UI click: 1 InterfaceClick + owner-only HeroGoblinAlchemistReady. */
    G_DeselectEntity(f.client, nmer);
    G_SelectEntity(f.client, ntav);
    G_FocusSelectedUnit(f.client, ntav);
    ssf_clear_events();
    ssf_button_cmd(f.player, "Nalc");
    ssf_flush_entity_sounds();
    T_EQ(ssf_count_prefix("InterfaceClick"), 1u);
    T_EQ(ssf_count_prefix("HeroGoblinAlchemistReady"), 1u);
    ev = ssf_find_prefix("HeroGoblinAlchemistReady");
    T_NOT_NULL(ev);
    if (ev) T_ASSERT((ev->channel & CHAN_OWNER) != 0);

    /* Tavern Awaken UI click: 1 InterfaceClick + owner-only HeroArchMageReady. */
    ssf_clear_events();
    char awaken_cmd[32];
    snprintf(awaken_cmd, sizeof(awaken_cmd), "awaken:%u", dead_hamg->s.number);
    ssf_button_cmd(f.player, awaken_cmd);
    ssf_flush_entity_sounds();
    T_ASSERT(!M_IsDead(dead_hamg));
    T_EQ(ssf_count_prefix("InterfaceClick"), 1u);
    T_EQ(ssf_count_prefix("HeroArchMageReady"), 1u);
    ev = ssf_find_prefix("HeroArchMageReady");
    T_NOT_NULL(ev);
    if (ev) T_ASSERT((ev->channel & CHAN_OWNER) != 0);

    /* Scripted G_AwakenHero queues Ready without InterfaceClick. */
    dead_hamg->svflags |= SVF_DEADMONSTER;
    dead_hamg->health.value = 0.0f;
    G_AddRevival(dead_hamg)->awaiting = true;
    ssf_clear_events();
    T_ASSERT(G_AwakenHero(f.player, ntav, dead_hamg));
    ssf_flush_entity_sounds();
    T_EQ(ssf_count_prefix("InterfaceClick"), 0u);
    T_EQ(ssf_count_prefix("HeroArchMageReady"), 1u);

    ssf_end(&f);
}

TEST(wc3_shop_sound_feedback, pawn_plays_apit_effect_sound_3d_at_carrier_including_zero_cost_and_custom_apit) {
    static UnitProfile_t const ngme_prof = { .sellItems = "cnob" };
    static UnitAbilities_t const ngme_abil = { .abilList = "Aneu,Apit" };
    static UnitAbilities_t const custom_apit_abil = { .abilList = "Aneu,A001" };
    static UnitAbilities_t const hero_abil = { .abilList = "AInv" };
    ssfFix_t f;
    ssf_begin(&f);

    edict_t *ngme = ssf_unit(FS_SLKKey("ngme"), PLAYER_NEUTRAL_PASSIVE, 250.0f, 0.0f, &ngme_prof, &ngme_abil);
    edict_t *custom_shop = ssf_unit(FS_SLKKey("ngme"), PLAYER_NEUTRAL_PASSIVE, 250.0f, 300.0f, &ngme_prof, &custom_apit_abil);
    edict_t *hero = ssf_unit(FS_SLKKey("Hpal"), 0, 120.0f, 0.0f, NULL, &hero_abil);

    /* Ordinary pawn: 3D world ReceiveGold at carrier's origin (not shop's), no ItemDrop. */
    edict_t *cnob = SP_SpawnAtLocation(FS_SLKKey("cnob"), 0, &hero->s.origin2);
    T_ASSERT(G_AddItemToSlot(hero, cnob, 0));
    ssf_clear_events();
    T_ASSERT(G_ShopPawnItem(&(shopPawnItemParams_t){ .clent = f.player, .shop = ngme, .carrier = hero, .item = cnob }));
    ssf_flush_entity_sounds();
    T_EQ(ssf_count_prefix("ReceiveGold"), 1u);
    T_EQ(ssf_count_prefix("ItemDrop"), 0u);
    ssfSoundEvent_t const *ev = ssf_find_prefix("ReceiveGold");
    T_NOT_NULL(ev);
    if (ev) {
        T_ASSERT(ev->positioned);
        T_ASSERT((ev->channel & CHAN_OWNER) == 0);
        T_FEQ(ev->origin.x, 120.0f, 0.01f);
        T_FEQ(ev->origin.y, 0.0f, 0.01f);
    }

    /* 0-gold pawn still plays Apit's Effectsound (ReceiveGold) at carrier. */
    edict_t *free_item = SP_SpawnAtLocation(FS_SLKKey("ratc"), 0, &hero->s.origin2);
    T_ASSERT(G_AddItemToSlot(hero, free_item, 0));
    ssf_clear_events();
    T_ASSERT(G_ShopPawnItem(&(shopPawnItemParams_t){ .clent = f.player, .shop = ngme, .carrier = hero, .item = free_item }));
    T_EQ(ssf_count_prefix("ReceiveGold"), 1u);

    /* Custom Apit-based ability (A001) plays its overridden Effectsound (CustomPawnCue). */
    hero->s.origin2 = (vec2_t){ 120.0f, 300.0f };
    edict_t *cnob2 = SP_SpawnAtLocation(FS_SLKKey("cnob"), 0, &hero->s.origin2);
    T_ASSERT(G_AddItemToSlot(hero, cnob2, 0));
    ssf_clear_events();
    T_ASSERT(G_ShopPawnItem(&(shopPawnItemParams_t){ .clent = f.player, .shop = custom_shop, .carrier = hero, .item = cnob2 }));
    T_EQ(ssf_count_prefix("CustomPawnCue"), 1u);
    ev = ssf_find_prefix("CustomPawnCue");
    T_NOT_NULL(ev);
    if (ev) T_FEQ(ev->origin.y, 300.0f, 0.01f);

    ssf_end(&f);
}

TEST(wc3_shop_sound_feedback, multi_selected_shops_avoid_overlapping_click_ready_and_error_spam) {
    static UnitProfile_t const hvlt_prof = { .makeItems = "sreg" };
    static UnitAbilities_t const hvlt_abil = { .abilList = "Aall,Apit" };
    static UnitProfile_t const nmer_prof = { .sellUnits = "nftb" };
    static UnitAbilities_t const nmer_abil = { .abilList = "Ane2" };
    static UnitAbilities_t const hero_abil = { .abilList = "AInv" };
    ssfFix_t f;
    ssf_begin(&f);

    edict_t *hero = ssf_unit(FS_SLKKey("Hpal"), 0, 0.0f, 0.0f, NULL, &hero_abil);
    edict_t *vaults[3], *camps[3];
    FOR_LOOP(i, 3) {
        vaults[i] = ssf_unit(FS_SLKKey("hvlt"), 0, 200.0f, (float)i * 120.0f - 120.0f, &hvlt_prof, &hvlt_abil);
        camps[i] = ssf_unit(FS_SLKKey("nmer"), 0, -200.0f, (float)i * 120.0f - 120.0f, &nmer_prof, &nmer_abil);
    }

    /* 3 multi-selected Arcane Vaults: 1 click buys 3 items with 1 InterfaceClick and 0 ItemGet. */
    FOR_LOOP(i, 3) G_SelectEntity(f.client, vaults[i]);
    G_FocusSelectedUnit(f.client, vaults[0]);
    ssf_clear_events();
    ssf_button_cmd(f.player, "sreg");
    ssf_flush_entity_sounds();
    T_NOT_NULL(G_InventoryItem(hero, 0));
    T_NOT_NULL(G_InventoryItem(hero, 1));
    T_NOT_NULL(G_InventoryItem(hero, 2));
    T_EQ(ssf_count_prefix("InterfaceClick"), 1u);
    T_EQ(ssf_count_prefix("ItemGet"), 0u);

    /* 3 multi-selected Arcane Vaults with 0 gold: 1 InterfaceClick + 1 error cue (not 3). */
    f.client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 0;
    ssf_clear_events();
    ssf_button_cmd(f.player, "sreg");
    T_EQ(ssf_count_prefix("InterfaceClick"), 1u);
    T_EQ(ssf_count_prefix("InterfaceError") + ssf_count_prefix("NoGoldHuman"), 1u);

    /* 3 multi-selected Mercenary Camps (first camp empty, second & third stocked):
     * 1 click spawns 2 mercenaries and plays 1 InterfaceClick + exactly 1 ForestTrollReady. */
    f.client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 5000;
    G_ShopStockEntry(camps[0], FS_SLKKey("nftb"), false, NULL);
    G_GetStock(camps[0])->units[0].current = 0;
    FOR_LOOP(i, 3) G_DeselectEntity(f.client, vaults[i]);
    FOR_LOOP(i, 3) G_SelectEntity(f.client, camps[i]);
    G_FocusSelectedUnit(f.client, camps[0]);
    ssf_clear_events();
    ssf_button_cmd(f.player, "nftb");
    ssf_flush_entity_sounds();
    T_EQ(ssf_count_prefix("InterfaceClick"), 1u);
    T_EQ(ssf_count_prefix("ForestTrollReady"), 1u);

    ssf_end(&f);
}
#endif
