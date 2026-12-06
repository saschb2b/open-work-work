#ifdef BZ_TESTS
/*
 * A map's custom item shows its base item's profile fields where the map leaves them unset, as World Editor copies
 * the base item. BattleShips Allstars 2.90F sells I01W (from the Goblin Night Scope, tels) and I03U (from the Ankh,
 * ankh) with a name, a tooltip and abilities but no icon: carried, they showed a white inventory button.
 */
#include "test.h"
#include "../g_local.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void setup_test_world(void);
void reset_entities(void);

static edict_t *cif_carrier(void) {
    static UnitAbilities_t abilities = { .abilList = "AInv", .heroAbilList = "" };
    edict_t *unit = alloc_test_unit(MAKEFOURCC('H','p','a','l'), 0, 0);
    unit->data.UnitAbilities = &abilities;
    unit->s.model = 1, unit->s.player = 0, unit->health.value = unit->health.max_value = 100.0f;
    gi.LinkEntity(unit);
    return unit;
}

static edict_t *cif_carry(edict_t *unit, uint32_t class_id, uint8_t slot) {
    edict_t *item = alloc_test_unit(class_id, 64, 0);
    item->s.model = 1, item->movetype = MOVETYPE_NONE, item->targtype = TARG_ITEM;
    G_AddItem(item);
    G_GetItem(item)->carrier = NULL, G_GetItem(item)->inventory_slot = -1, G_GetItem(item)->in_world = true;
    gi.LinkEntity(item);
    T_ASSERT(G_AddItemToSlot(unit, item, slot));
    return item;
}

TEST(wc3_custom_item_fields, inventory_button_uses_the_base_item_art_the_map_leaves_unset) {
    static char const name[] = "Spyglass", tip[] = "Reveals ships", own_art[] = "TestUI\\Own.blp";
    unitModification_t spyglass[] = {
        { .modID = MAKEFOURCC('u','n','a','m'), .type = mod_string, .data = (handle_t)name },
        { .modID = MAKEFOURCC('u','t','u','b'), .type = mod_string, .data = (handle_t)tip },
    };
    unitModification_t painted[] = {
        { .modID = MAKEFOURCC('i','i','c','o'), .type = mod_string, .data = (handle_t)own_art },
    };
    unitData_t items[] = {
        { .originalUnitID = MAKEFOURCC('t','e','l','s'), .newUnitID = MAKEFOURCC('I','0','1','W'),
          .numbeOfModifications = 2, .modifications = spyglass },
        /* a custom item copied from another custom item */
        { .originalUnitID = MAKEFOURCC('I','0','1','W'), .newUnitID = MAKEFOURCC('I','0','1','X') },
        { .originalUnitID = MAKEFOURCC('t','e','l','s'), .newUnitID = MAKEFOURCC('I','0','1','Y'),
          .numbeOfModifications = 1, .modifications = painted },
    };
    mapInfo_t *info;
    gameInventoryItem_t out;
    edict_t *unit;

    reset_entities(); setup_test_world();
    info = (mapInfo_t *)level.mapinfo;
    T_ASSERT(G_TestPushAbilityConfig("[tels]\nArt=TestUI\\Base.blp\nUbertip=Base tip\n"));
    info->userCreatedItems = items, info->num_userCreatedItems = 3;
    unit = cif_carrier();
    edict_t *a = cif_carry(unit, MAKEFOURCC('I','0','1','W'), 0), *b = cif_carry(unit, MAKEFOURCC('I','0','1','X'), 1);
    edict_t *c = cif_carry(unit, MAKEFOURCC('I','0','1','Y'), 2);
    T_ASSERT(G_BuildInventoryItem(unit, a, 0, &out));
    T_STREQ(out.art, "TestUI\\Base.blp");
    T_STREQ(out.ubertip, tip); /* the map's own field still wins after the base was read */
    T_ASSERT(G_BuildInventoryItem(unit, b, 1, &out));
    T_STREQ(out.art, "TestUI\\Base.blp");
    T_STREQ(out.ubertip, tip);
    T_ASSERT(G_BuildInventoryItem(unit, c, 2, &out));
    T_STREQ(out.art, own_art);
    T_STREQ(out.ubertip, "Base tip");
    info->userCreatedItems = NULL, info->num_userCreatedItems = 0;
    G_TestPopAbilityConfig();
}
#endif
