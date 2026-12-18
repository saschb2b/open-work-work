#ifdef BZ_TESTS
/* Where 1.29.2's handle numbers start and what takes one, measured with tools/parity/probes/handle-numbers.j
 * (#2897). Random Farm TD fades to black for good unless its first location is 0x100000 + 1970. */
#include "t_utils.h"
#include "../g_save.h"
#include "../world/g_destructable.h"
#include "script/handle_ids.h"

void reset_entities(void);
void setup_test_world(void);

/* Runs `body` in main of a fresh numbering; Took(n, text) checks that the calls since the last one took n numbers. */
static void hid_took(cstring_t globals_text, cstring_t body) {
    static char script[8192];
    reset_entities();
    setup_test_world();
    level.last_jass_object_id = 0;
    memset(level.player_script_ids, 0, sizeof(level.player_script_ids));
    snprintf(script, sizeof(script),
             "globals\n  integer at = 0\n%sendglobals\n"
             "function Took takes integer n, string what returns nothing\n"
             "  local integer now = GetHandleId(Location(0.0, 0.0))\n"
             "  call BJassAssert(now - at - 1 == n, what + \" took \" + I2S(now - at - 1))\n"
             "  set at = GetHandleId(Location(0.0, 0.0))\n"
             "endfunction\n"
             "function main takes nothing returns nothing\n%sendfunction\n", globals_text, body);
    T_ASSERT(run_test_jass(script));
    T_STREQ(jass_rterror_pending(level.vm) ? jass_rterror_message(level.vm) : "", "");
}

TEST(wc3_handle_id_start, the_sequence_starts_at_one_and_numbers_players_on_first_use) {
    hid_took("",
        "  set at = GetHandleId(Location(0.0, 0.0))\n"
        "  call BJassAssert(at == 0x100001, \"the first handle is 0x100001\")\n"
        "  call BJassAssert(GetHandleId(Player(3)) == at + 1, \"the first player used takes the next number\")\n"
        "  call BJassAssert(GetHandleId(Player(0)) == at + 2, \"the second player used the one after\")\n"
        "  call BJassAssert(GetHandleId(Player(3)) == at + 1, \"a player keeps its number\")\n"
        "  set at = at + 2\n"
        "  call Took(0, \"used players\")\n");
}

TEST(wc3_handle_id_start, every_constructor_takes_its_number) {
    hid_took("  trigger t = null\n  unit u = null\n  trackable tk = null\n",
        "  set t = CreateTrigger()\n"
        "  set u = CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 0.0)\n"
        "  set at = GetHandleId(Location(0.0, 0.0))\n"
        "  call TriggerRegisterGameEvent(t, ConvertGameEvent(257))\n"
        "  call Took(1, \"tournament event\")\n"
        "  call TriggerRegisterGameEvent(t, ConvertGameEvent(0))\n"
        "  call Took(1, \"victory event\")\n"
        "  call TriggerRegisterPlayerAllianceChange(t, Player(0), ConvertAllianceType(0))\n"
        "  call Took(1, \"alliance event\")\n"
        "  call TriggerRegisterFilterUnitEvent(t, u, ConvertUnitEvent(58), null)\n"
        "  call Took(1, \"filtered unit event\")\n"
        "  set tk = CreateTrackable(\"Doodads\\\\x.mdl\", 0.0, 0.0, 0.0)\n"
        "  call Took(1, \"trackable\")\n"
        "  call TriggerRegisterTrackableHitEvent(t, tk)\n"
        "  call TriggerRegisterTrackableTrackEvent(t, tk)\n"
        "  call Took(2, \"trackable events\")\n"
        "  call CreateDefeatCondition()\n"
        "  call Took(1, \"defeat condition\")\n"
        "  call CreateUnitPool()\n"
        "  call Took(1, \"unit pool\")\n"
        "  call BJassAssert(GetUnitRallyPoint(u) == null, \"a unit without a rally point has none\")\n"
        "  call Took(0, \"missing rally point\")\n");
}

/* 1.29.2 numbers the trees war3map.doo places in their order after config and before main, and leaves out those
 * outside the playable area (flags 3): 3177 of Lost Temple's 4459, 1408 of Booty Bay's 1411. The placements are spawned
 * from the file's last to its first. */
TEST(wc3_handle_id_start, placed_destructables_are_numbered_after_config_without_the_boundary) {
    doodad_t placed[3] = { { .flags = 2 }, { .flags = 3 }, { .flags = 2 } };
    edict_t *trees[3];
    reset_entities();
    setup_test_world();
    level.last_jass_object_id = 0;
    FOR_LOOP(i, 3) {
        trees[i] = G_Spawn();
        trees[i]->class_id = MAKEFOURCC('L','T','l','t');
        trees[i]->script_id = JASS_OBJECT_ID_PLACED;
        G_AddDestructable(trees[i]);
        T_ASSERT(G_IsDestructable(trees[i]));
        G_InitializeDestructablePlacement(trees[i], &placed[i]);
    }
    T_EQ(level.last_jass_object_id, 0u);
    uint32_t const config = G_AllocJassObjectId(NULL);
    G_NumberPlacedObjects();
    T_EQ(trees[2]->script_id, config + 1);
    T_EQ(trees[1]->script_id, 0u);
    T_EQ(trees[0]->script_id, config + 2);
    T_EQ(level.last_jass_object_id, config + 2);
}

TEST(wc3_handle_id_start, player_numbers_survive_a_save) {
    cstring_t const path = Test_TempPath("wc3-player-handle-ids.sav");
    hid_took("  player p = null\n  integer first = 0\n",
        "  set p = Player(5)\n"
        "  set first = GetHandleId(p)\n"
        "  set at = first\n"
        "endfunction\n"
        "function Verify takes nothing returns nothing\n"
        "  call BJassAssert(p == Player(5) and GetHandleId(p) == first, \"the player keeps its number\")\n"
        "  call BJassAssert(GetHandleId(Player(6)) == first + 1, \"the next player takes the next one\")\n");
    T_ASSERT(WriteGame(path));
    T_ASSERT(ReadGame(path));
    jass_callbyname(level.vm, "Verify", false);
    T_STREQ(jass_rterror_pending(level.vm) ? jass_rterror_message(level.vm) : "", "");
    remove(path);
}
#endif
