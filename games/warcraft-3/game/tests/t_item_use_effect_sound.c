#ifdef BZ_TESTS
#include "test.h"
#include "../g_local.h"
#include "../game/skills/s_skills.h"

/* Issue #756: an item ability used without a cast (A_ITEM_USE: a powerup on pickup, an instant item from the
 * inventory) never played its Effectsound, so Gold Coins' ReceiveGold, Bundle of Lumber's ReceiveLumber and the
 * glyphs' and runes' PowerupSound were silent. Measured in 1.29.2 (tools/oww.py retail --audio, probe pw1,
 * docs/games/warcraft-3/ability-effect-sounds.md#where-they-play): each pickup plays its ability's sound at once, with
 * the UI volume group muted too (a spell sound, 3D). */
#define IUS_SOUND 75 // sound index the capture gives the stock label ReceiveGold

edict_t *alloc_test_unit(uint32_t code, float x, float y);
void reset_entities(void);
void setup_test_world(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

/* Gold Coins grant 237 gold; Bundle of Lumber's row names no sound here. */
static char const ius_ability_slk[] =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\nC;Y1;X4;K\"DataA1\"\n"
    "C;Y2;X1;K\"AIgo\"\nC;Y2;X2;K\"AIgo\"\nC;Y2;X3;K\"1\"\nC;Y2;X4;K\"237\"\n"
    "C;Y3;X1;K\"AIlu\"\nC;Y3;X2;K\"AIlu\"\nC;Y3;X3;K\"1\"\nC;Y3;X4;K\"50\"\nE\n";
static char const ius_buff_slk[] =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"Effectsound\"\n"
    "C;Y2;X1;K\"AIgo\"\nC;Y2;X2;K\"ReceiveGold\"\nE\n";
static char const ius_sound_slk[] =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"SoundLabel\"\nC;Y1;X2;K\"FileNames\"\nC;Y1;X3;K\"DirectoryBase\"\nC;Y1;X4;K\"Volume\"\n"
    "C;Y2;X1;K\"ReceiveGold\"\nC;Y2;X2;K\"gold.wav\"\nC;Y2;X3;K\"TestUI\\Sounds\\\"\nC;Y2;X4;K\"127\"\nE\n";

static uint32_t ius_plays;
static vec3_t ius_at;

static int ius_sound_index(cstring_t path, cstring_t alias) {
    (void)path;
    return alias && !strncmp(alias, "ReceiveGold", 11) ? IUS_SOUND : 0;
}
static void ius_emit(vec3_t const *origin, edict_t *ent, int channel, int sound, float volume, float attenuation, float timeofs, soundPolicy_t const *policy) {
    (void)ent; (void)channel; (void)volume; (void)attenuation; (void)timeofs; (void)policy;
    if (sound == IUS_SOUND) ius_plays++, ius_at = origin ? *origin : (vec3_t){ 0 };
}

typedef struct {
    slkTestData_t *rows[3], *old[3];
    gameTestMedia_t media;
    edict_t *hero;
} iusFix_t;

static cstring_t const ius_tables[3] = { "AbilityData", "AbilityBuffData", "AbilitySounds" };

/* Player 0's Paladin with an inventory at (200, 0); every sound played is caught. */
static void ius_setup(iusFix_t *fix) {
    static UnitAbilities_t abilities = { .abilList = "AInv", .heroAbilList = "" };
    char const *const text[3] = { ius_ability_slk, ius_buff_slk, ius_sound_slk };
    reset_entities(); setup_test_world(); level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->fileFormat = 24;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    g_edicts[0].client->ps.number = 0;
    FOR_LOOP(i, 3) fix->rows[i] = parse_slk_string(text[i]), fix->old[i] = G_SetSLKRows(ius_tables[i], fix->rows[i]);
    fix->media = game_test_media;
    game_test_media.SoundIndexAlias = ius_sound_index; game_test_media.SoundPolicy = ius_emit;
    ius_plays = 0;
    fix->hero = alloc_test_unit(MAKEFOURCC('H','p','a','l'), 200, 0);
    fix->hero->data.UnitAbilities = &abilities;
    fix->hero->s.model = 1, fix->hero->s.player = 0, fix->hero->spawn_time = level.time;
    fix->hero->movetype = MOVETYPE_STEP, fix->hero->svflags |= SVF_MONSTER, fix->hero->targtype = TARG_GROUND;
    fix->hero->health.value = fix->hero->health.max_value = 100;
    fix->hero->stand = unit_stand; unit_stand(fix->hero);
    G_InitUnitOrders(fix->hero);
    gi.LinkEntity(fix->hero);
    G_SelectEntity(g_edicts[0].client, fix->hero);
}

static void ius_done(iusFix_t *fix) {
    game_test_media = fix->media;
    FOR_LOOP(i, 3) G_SetSLKRows(ius_tables[i], fix->old[i]), free_slk_rows(fix->rows[i]);
}

static edict_t *ius_item(uint32_t class_id, ItemData_t *data) {
    edict_t *item = alloc_test_unit(class_id, 232, 0);
    item->s.model = 1, item->movetype = MOVETYPE_NONE, item->targtype = TARG_ITEM;
    item->data.ItemData = data;
    G_AddItem(item);
    G_GetItem(item)->carrier = NULL, G_GetItem(item)->inventory_slot = -1, G_GetItem(item)->in_world = true;
    gi.LinkEntity(item);
    return item;
}

TEST(wc3_item_use_effect_sound, a_powerup_plays_its_effect_sound_where_it_is_picked_up) {
    static ItemData_t gold = { .abilList = "AIgo", .powerup = true, .usable = true, .perishable = true };
    static ItemData_t lumber = { .abilList = "AIlu", .powerup = true, .usable = true, .perishable = true };
    gameClient_t *owner;
    iusFix_t fix;
    ius_setup(&fix);
    owner = G_GetPlayerClientByNumber(0);
    T_NOT_NULL(owner);
    if (owner) owner->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 100;
    T_ASSERT(G_PickupItem(fix.hero, ius_item(MAKEFOURCC('g','o','l','d'), &gold)));
    if (owner) T_EQ(owner->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 337);
    T_EQ(ius_plays, 1u);
    T_FEQ(ius_at.x, 200.0f, 0.01f); /* at the unit that picked it up */
    T_FEQ(ius_at.y, 0.0f, 0.01f);
    /* A powerup whose rows name no sound plays none. */
    T_ASSERT(G_PickupItem(fix.hero, ius_item(MAKEFOURCC('l','m','b','r'), &lumber)));
    T_EQ(ius_plays, 1u);
    ius_done(&fix);
}

TEST(wc3_item_use_effect_sound, an_item_used_from_the_inventory_plays_its_effect_sound) {
    static ItemData_t purse = { .abilList = "AIgo", .usable = true, .perishable = true };
    edict_t *item;
    iusFix_t fix;
    ius_setup(&fix);
    item = ius_item(MAKEFOURCC('p','g','o','l'), &purse);
    T_ASSERT(G_AddItemToSlot(fix.hero, item, 0));
    G_GetItem(item)->charges = 1;
    G_UseItem(fix.hero, 0);
    T_ASSERT(G_GetItem(item)->pending_use_removal);
    T_EQ(ius_plays, 1u);
    T_FEQ(ius_at.x, 200.0f, 0.01f);
    ius_done(&fix);
}
#endif
