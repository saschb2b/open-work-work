#ifdef BZ_TESTS
/* Regression tests for how popular custom maps' scripts run (docs/games/warcraft-3/custom-map-compatibility.md,
 * docs/games/warcraft-3/jass-local-player.md): byte order marks, null handles, trigger sync, and GetLocalPlayer()'s
 * per-player values through branches, waits and saves. Each test recreates the map's construct in a small script; no
 * test names a map or reads its archive. */
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "jass/jass.h"
#include <string.h>

bool run_test_jass(cstring_t src);
void setup_test_world(void);
void reset_entities(void);

/* Legion TD Mega 3.44 pasted trigger text with a UTF-8 byte order mark into its script, in front of a `function`
 * keyword in the middle of the file. Retail reads it as space; the parser stopped at it and the map ran no script. */
TEST(wc3_custom_maps, byte_order_mark_between_functions_reads_as_space) {
    T_ASSERT(run_test_jass(
        "globals\n"
        "    integer ran = 0\n"
        "endglobals\n"
        "\xEF\xBB\xBF" "function Helper takes nothing returns nothing\n"
        "    set ran = ran + 1\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "    call Helper()\n"
        "    call BJassAssert(ran == 1, \"helper after a byte order mark ran\")\n"
        "endfunction\n"));
}

/* Vampirism Fire 5.09 keeps GetLocalPlayer() in a local and passes it to DisplayTextToPlayer from a timer, where it
 * is null here; the native dereferenced it and the game crashed two seconds in. Every native below crashed the same
 * way on a null handle (found by calling each registered native with null arguments). They must do nothing. */
TEST(wc3_custom_maps, natives_ignore_null_handles) {
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "    call EnableTrigger(null)\n"
        "    call DisableTrigger(null)\n"
        "    call BJassAssert(not IsTriggerEnabled(null), \"a null trigger is not enabled\")\n"
        "    call BJassAssert(TriggerAddCondition(null, null) == null, \"no condition on a null trigger\")\n"
        "    call TriggerRemoveCondition(null, null)\n"
        "    call TriggerClearConditions(null)\n"
        "    call TriggerRemoveAction(null, null)\n"
        "    call TriggerClearActions(null)\n"
        "    call DisplayTextToPlayer(null, 0.0, 0.0, \"text\")\n"
        "    call DisplayTimedTextToPlayer(null, 0.0, 0.0, 5.0, \"text\")\n"
        "    call DisplayTimedTextFromPlayer(null, 0.0, 0.0, 5.0, \"text\")\n"
        "    call CameraSetupSetField(null, CAMERA_FIELD_ROTATION, 90.0, 0.0)\n"
        "    call CameraSetupSetField(CreateCameraSetup(), null, 90.0, 0.0)\n"
        "    call BJassAssert(CameraSetupGetField(null, CAMERA_FIELD_ROTATION) == 0.0, \"null setup reads 0\")\n"
        "    call CameraSetupSetDestPosition(null, 1.0, 2.0, 0.0)\n"
        "    call BJassAssert(CameraSetupGetDestPositionX(null) == 0.0, \"null setup x reads 0\")\n"
        "    call BJassAssert(CameraSetupGetDestPositionY(null) == 0.0, \"null setup y reads 0\")\n"
        "    call SetCineFilterBlendMode(null)\n"
        "    call SetCineFilterTexMapFlags(null)\n"
        "    call SetSoundDuration(null, 100)\n"
        "    call BJassAssert(GetSoundDuration(null) == 0, \"null sound lasts 0\")\n"
        "endfunction\n"));
}

/* Troll and Elves syncs its game cache between TriggerSyncStart and TriggerSyncReady. One authoritative script has
 * no other player's game to wait for, so the actions after them must run. */
TEST(wc3_custom_maps, trigger_sync_calls_return_at_once) {
    T_ASSERT(run_test_jass(
        "globals\n"
        "    integer after = 0\n"
        "endglobals\n"
        "function main takes nothing returns nothing\n"
        "    call TriggerSyncStart()\n"
        "    call TriggerSyncReady()\n"
        "    set after = 1\n"
        "    call BJassAssert(after == 1, \"actions after the sync run\")\n"
        "endfunction\n"));
}

/* DotA Allstars 6.61c keeps a pool of 120 groups made in a row at init and releases one by its index, `H2I(g) - H2I
 * (first)`, where H2I is the return bug: `function H2I takes handle h returns integer` / `return h` / `return 0`.
 * The VM returned the handle itself, arithmetic read it as 0, no group was ever released, and once the pool ran dry
 * its taker looped past the op limit on every call (146 threads ended in 1200 frames). The returned integer is the
 * handle's id, the one GetHandleId gives; the sync call path (a trigger condition) must agree with a thread. */
TEST(wc3_custom_maps, return_bug_turns_a_handle_into_its_id) {
    T_ASSERT(run_test_jass(
        "globals\n"
        "    group array pool\n"
        "    boolean array taken\n"
        "    integer first = 0\n"
        "    integer next = 0\n"
        "    integer released = 0\n"
        "    boolean ok = false\n"
        "endglobals\n"
        "function H2I takes handle h returns integer\n"
        "    return h\n"
        "    return 0\n"
        "endfunction\n"
        "function Take takes nothing returns group\n"
        "    local integer i = next\n"
        "    loop\n"
        "        exitwhen i == next - 1\n"
        "        if not taken[i] then\n"
        "            set next = i + 1\n"
        "            if next == 8 then\n"
        "                set next = 0\n"
        "            endif\n"
        "            set taken[i] = true\n"
        "            return pool[i]\n"
        "        endif\n"
        "        set i = i + 1\n"
        "        if i == 8 then\n"
        "            set i = 0\n"
        "        endif\n"
        "    endloop\n"
        "    return null\n"
        "endfunction\n"
        "function Release takes group g returns nothing\n"
        "    local integer i = H2I(g) - first\n"
        "    if i >= 0 and i < 8 then\n"
        "        set taken[i] = false\n"
        "        set next = i\n"
        "        set released = released + 1\n"
        "    endif\n"
        "endfunction\n"
        "function SameIdInCondition takes nothing returns boolean\n"
        "    set ok = H2I(pool[3]) == GetHandleId(pool[3])\n"
        "    return ok\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "    local integer i = 0\n"
        "    local trigger t = CreateTrigger()\n"
        "    loop\n"
        "        exitwhen i == 8\n"
        "        set pool[i] = CreateGroup()\n"
        "        set i = i + 1\n"
        "    endloop\n"
        "    set first = H2I(pool[0])\n"
        "    call BJassAssert(first == GetHandleId(pool[0]), \"the return bug gives the handle id\")\n"
        "    call BJassAssert(H2I(pool[7]) - first == 7, \"groups made in a row have ids in a row\")\n"
        "    call BJassAssert(H2I(null) == 0, \"a null handle is 0\")\n"
        "    set i = 0\n"
        "    loop\n"
        "        exitwhen i == 50\n"
        "        call Release(Take())\n"
        "        set i = i + 1\n"
        "    endloop\n"
        "    call BJassAssert(released == 50, \"every group taken from the pool is released\")\n"
        "    call TriggerAddCondition(t, Condition(function SameIdInCondition))\n"
        "    call BJassAssert(TriggerEvaluate(t) and ok, \"a condition gets the same id\")\n"
        "endfunction\n"));
}

/* Legend of the Dragon sets heroes to level 2900 at init, Dark Deeds makes 4400 units in one frame and JDay stacks
 * circles of power: each publishes thousands of events in one burst. Retail runs their triggers inside the call;
 * they wait in the event queue here, and a queue of 4096 dropped the rest. The queue grows, so every level-up of
 * 240 heroes raised to the fixture's MaxHeroLevel 10 (4320 events) reaches both triggers in the frame that drains.
 * The heroes are made first: CreateUnit runs the queued events before it returns (#1256). */
TEST(wc3_custom_maps, event_burst_past_the_queue_size_reaches_every_trigger) {
    reset_entities();
    setup_test_world();
    G_FreeEventQueue();
    T_ASSERT(run_test_jass(
        "globals\n"
        "    integer player_levels = 0\n"
        "    integer unit_levels = 0\n"
        "    unit array heroes\n"
        "endglobals\n"
        "function OnPlayerLevel takes nothing returns nothing\n"
        "    set player_levels = player_levels + 1\n"
        "endfunction\n"
        "function OnUnitLevel takes nothing returns nothing\n"
        "    set unit_levels = unit_levels + 1\n"
        "endfunction\n"
        "function Check takes nothing returns nothing\n"
        "    call BJassAssert(player_levels == 240 * 9, \"every level reached the player-unit trigger\")\n"
        "    call BJassAssert(unit_levels == 240 * 9, \"every level reached the unit trigger\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "    local trigger p = CreateTrigger()\n"
        "    local trigger u = CreateTrigger()\n"
        "    local integer i = 0\n"
        "    call TriggerRegisterPlayerUnitEvent(p, Player(0), EVENT_PLAYER_HERO_LEVEL, null)\n"
        "    call TriggerAddAction(p, function OnPlayerLevel)\n"
        "    call TriggerAddAction(u, function OnUnitLevel)\n"
        "    loop\n"
        "        exitwhen i == 240\n"
        "        set heroes[i] = CreateUnit(Player(0), 'Hpal', 0.0, 0.0, 0.0)\n"
        "        call TriggerRegisterUnitEvent(u, heroes[i], EVENT_UNIT_HERO_LEVEL)\n"
        "        set i = i + 1\n"
        "    endloop\n"
        "    set i = 0\n"
        "    loop\n"
        "        exitwhen i == 240\n"
        "        call SetHeroLevel(heroes[i], 10, false)\n"
        "        set i = i + 1\n"
        "    endloop\n"
        "endfunction\n"));
    T_ASSERT(level.events.write - level.events.read > EVENT_QUEUE_MIN);
    level.started = level.scriptsStarted = true;
    level.time += FRAMETIME;
    globals.RunFrame();
    T_EQ(level.events.read, level.events.write);
    jass_callbyname(level.vm, "Check", true);
    jass_runevents(level.vm);
    T_STREQ(jass_rterror_pending(level.vm) ? jass_rterror_message(level.vm) : "", "");
}

/* Legend of the Dragon keeps thousands of trigger threads asleep while its events queue thousands of actions; the
 * VM appended each action by walking every sleeping thread. It keeps the list's tail now: a finished thread that was
 * the tail leaves it, and the threads queued after it still run, behind the sleeper. */
TEST(wc3_custom_maps, threads_queued_behind_a_sleeping_thread_all_run) {
    T_ASSERT(run_test_jass(
        "globals\n"
        "    integer bumps = 0\n"
        "endglobals\n"
        "function Sleeper takes nothing returns nothing\n"
        "    call TriggerSleepAction(1000.0)\n"
        "    set bumps = -1000\n"
        "endfunction\n"
        "function Bump takes nothing returns nothing\n"
        "    set bumps = bumps + 1\n"
        "    call SetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD, bumps)\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "    local trigger t = CreateTrigger()\n"
        "    call TriggerAddAction(t, function Sleeper)\n"
        "    call TriggerExecute(t)\n"
        "endfunction\n"));
    FOR_LOOP(i, 3) {
        jass_callbyname(level.vm, "Bump", true);
        jass_runevents(level.vm);
    }
    T_ASSERT(!jass_rterror_pending(level.vm));
    T_EQ(game.clients[0].ps.stats[PLAYERSTATE_RESOURCE_GOLD], 3);
}

/* The messages one player's machine shows, oldest first, joined with '|' for one comparison. */
static cstring_t player_messages(uint32_t number) {
    static char text[1024];
    messageLog_t const *log = &game.clients[number].message_log;
    text[0] = '\0';
    FOR_LOOP(i, log->count) {
        if (i) strncat(text, "|", sizeof(text) - strlen(text) - 1);
        strncat(text, log->entries[(log->first + i) % WC3_MESSAGE_LOG_MAX_ENTRIES], sizeof(text) - strlen(text) - 1);
    }
    return text;
}

/* Vampirism Fire 5.09 keeps GetLocalPlayer() and GetPlayerId(GetLocalPlayer()) in locals and reads its per-player
 * tables through them (tips, kick votes, timed messages); DotA keeps GetPlayerId(GetLocalPlayer()) in a global and
 * colours from per-player arrays. Retail runs the script on every machine with its own local player, so each machine
 * reads its own row. Here the stored value was null and every one of those messages went to nobody. */
TEST(wc3_custom_maps, stored_local_player_values_differ_per_player) {
    T_ASSERT(run_test_jass(
        "globals\n"
        "    integer array side\n"
        "    integer array colour\n"
        "    integer localId = -1\n"
        "    player localPlayer = null\n"
        "endglobals\n"
        "function Tip takes nothing returns nothing\n"
        "    local player p = GetLocalPlayer()\n"
        "    local integer pL = GetPlayerId(GetLocalPlayer())\n"
        "    if side[pL] == 1 then\n"
        "        call DisplayTextToPlayer(p, 0, 0, \"human\")\n"
        "    endif\n"
        "    if p == Player(2) then\n"
        "        call DisplayTextToPlayer(p, 0, 0, \"third\")\n"
        "    endif\n"
        "    call DisplayTextToPlayer(p, 0, 0, \"all \" + I2S(pL))\n"
        "endfunction\n"
        "function Remember takes nothing returns nothing\n"
        "    set localId = GetPlayerId(GetLocalPlayer())\n"
        "    set localPlayer = GetLocalPlayer()\n"
        "endfunction\n"
        "function Later takes nothing returns nothing\n"
        "    local integer c = colour[localId]\n"
        "    if GetLocalPlayer() == localPlayer and c > 0 then\n"
        "        call DisplayTextToPlayer(localPlayer, 0, 0, \"colour \" + I2S(c))\n"
        "    endif\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "    set side[0] = 1\n"
        "    set side[1] = 1\n"
        "    set colour[1] = 7\n"
        "    call Tip()\n"
        "    call Remember()\n"
        "    call BJassAssert(localId >= 0 and localId < 28, \"every player has its own id\")\n"
        "    call ExecuteFunc(\"Later\")\n"
        "endfunction\n"));
    T_STREQ(player_messages(0), "human|all 0");
    T_STREQ(player_messages(1), "human|all 1|colour 7");
    T_STREQ(player_messages(2), "third|all 2");
    T_STREQ(player_messages(3), "all 3");
    T_NULL(currentplayer);
}

/* GetLocalPlayer() has a lane only for the map's own players. A classic map's engine players 12-23 have no machine, so
 * no per-player code runs for them; its neutrals (engine 24-27) read their ids as 12-15, as 1.29.2 numbers them on a
 * map saved before 1.29's editor (t_classic_map_neutral_numbers.c). On a 1.29 map all 28 lanes run. */
TEST(wc3_custom_maps, local_player_lanes_are_the_maps_players) {
    static mapInfo_t wide = { .fileFormat = 33 };
    cstring_t const script =
        "function main takes nothing returns nothing\n"
        "    call DisplayTextToPlayer(GetLocalPlayer(), 0, 0, \"id \" + I2S(GetPlayerId(GetLocalPlayer())))\n"
        "endfunction\n";
    T_ASSERT(run_test_jass(script));
    T_STREQ(player_messages(11), "id 11");
    T_STREQ(player_messages(12), "");
    T_STREQ(player_messages(23), "");
    T_STREQ(player_messages(PLAYER_NEUTRAL_AGGRESSIVE), "id 12");
    T_STREQ(player_messages(PLAYER_NEUTRAL_PASSIVE), "id 15");
    T_NULL(currentplayer);

    FOR_LOOP(i, MAX_PLAYERS) game.clients[i].message_log.count = 0;
    level.mapinfo = &wide;
    T_ASSERT(run_test_jass(script));
    T_STREQ(player_messages(12), "id 12");
    T_STREQ(player_messages(23), "id 23");
    T_STREQ(player_messages(PLAYER_NEUTRAL_AGGRESSIVE), "id 24");
}

/* DotA 6.61c picks a colour with `elseif GetLocalPlayer()==NF0 or GetLocalPlayer()==NG0`, Legion TD and Island Defense
 * end their local-player ifs with an else. The players a condition rejects must take the next branch, in the
 * coroutine's statements and in a function called from an expression alike. */
TEST(wc3_custom_maps, local_player_if_takes_its_elseif_and_else) {
    T_ASSERT(run_test_jass(
        "function Branch takes string where returns boolean\n"
        "    if GetLocalPlayer() == Player(0) then\n"
        "        call DisplayTextToPlayer(GetLocalPlayer(), 0, 0, where + \" zero\")\n"
        "    elseif GetLocalPlayer() == Player(1) then\n"
        "        call DisplayTextToPlayer(GetLocalPlayer(), 0, 0, where + \" one\")\n"
        "    else\n"
        "        call DisplayTextToPlayer(GetLocalPlayer(), 0, 0, where + \" other\")\n"
        "    endif\n"
        "    return true\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "    local boolean b\n"
        "    if GetLocalPlayer() == Player(0) then\n"
        "        call DisplayTextToPlayer(GetLocalPlayer(), 0, 0, \"main zero\")\n"
        "    elseif GetLocalPlayer() == Player(1) then\n"
        "        call DisplayTextToPlayer(GetLocalPlayer(), 0, 0, \"main one\")\n"
        "    else\n"
        "        call DisplayTextToPlayer(GetLocalPlayer(), 0, 0, \"main other\")\n"
        "    endif\n"
        "    set b = Branch(\"expr\")\n"
        "endfunction\n"));
    T_STREQ(player_messages(0), "main zero|expr zero");
    T_STREQ(player_messages(1), "main one|expr one");
    T_STREQ(player_messages(5), "main other|expr other");
}

/* A local-player if inside another one (Blizzard.j's SmartCameraPanBJ calls helpers that test the local player
 * again) is already in that player's context and must stay there. The inner test used to rerun every player and
 * leave the shared context behind, so the rest of the outer branch reached nobody. */
TEST(wc3_custom_maps, nested_local_player_if_keeps_the_players_context) {
    T_ASSERT(run_test_jass(
        "function Inner takes nothing returns nothing\n"
        "    if GetLocalPlayer() == Player(2) then\n"
        "        call DisplayTextToPlayer(GetLocalPlayer(), 0, 0, \"inner\")\n"
        "    endif\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "    local integer d = 0\n"
        "    if GetLocalPlayer() == Player(2) then\n"
        "        call Inner()\n"
        "        if GetLocalPlayer() == Player(2) then\n"
        "            set d = 5\n"
        "        endif\n"
        "        call DisplayTextToPlayer(GetLocalPlayer(), 0, 0, \"after \" + I2S(d))\n"
        "    endif\n"
        "    call DisplayTextToPlayer(GetLocalPlayer(), 0, 0, \"shared \" + I2S(d))\n"
        "endfunction\n"));
    T_STREQ(player_messages(2), "inner|after 5|shared 5");
    T_STREQ(player_messages(0), "shared 0");
}

/* A wait inside a local-player branch would desync retail. The VM keeps its behaviour from before per-player values:
 * the wait ends the branch, players after the one that waited skip it, and the thread resumes after the if in the
 * shared context. */
TEST(wc3_custom_maps, wait_inside_local_player_branch_ends_the_branch) {
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "    if GetLocalPlayer() == Player(1) or GetLocalPlayer() == Player(3) then\n"
        "        call DisplayTextToPlayer(GetLocalPlayer(), 0, 0, \"before\")\n"
        "        call TriggerSleepAction(0.0)\n"
        "        call DisplayTextToPlayer(GetLocalPlayer(), 0, 0, \"skipped\")\n"
        "    endif\n"
        "    call DisplayTextToPlayer(GetLocalPlayer(), 0, 0, \"after\")\n"
        "endfunction\n"));
    jass_runevents(level.vm);
    T_STREQ(player_messages(1), "before|after");
    T_STREQ(player_messages(3), "after");
    T_STREQ(player_messages(0), "after");
    T_NULL(currentplayer);
}

/* Tower defenses end with CustomDefeatBJ, which in multiplayer calls DisplayTimedTextFromPlayer(whichPlayer, 0, 0, 60,
 * GetLocalizedString("PLAYER_DEFEATED")); GameOverDialogBJ announces "PLAYER_LEFT_GAME" the same way. Retail shows the
 * text to every player and puts GetPlayerName(whichPlayer), uncoloured, in place of the first %s. The native showed
 * "%s wurde besiegt." to the defeated player alone. In a GetLocalPlayer branch only that machine shows it; a later %s
 * (garbage on retail) and a text without %s stay as written. */
TEST(wc3_custom_maps, text_from_player_shows_everyone_the_players_name) {
    mapTrigStr_t german[] = { { .id = 7, .text = "%s wurde besiegt. Gr\xC3\xBC\xC3\x9F" "e an %s, 100%" } };
    mapInfo_t *info = (mapInfo_t *)level.mapinfo;
    mapTrigStr_t *strings = info->strings;
    info->strings = german;
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "    call SetPlayerName(Player(1), \"Arthas\")\n"
        "    call SetPlayerName(Player(2), \"J\xC3\xA4ina\")\n"
        "    call DisplayTimedTextFromPlayer(Player(1), 0, 0, 60, GetLocalizedString(\"PLAYER_DEFEATED\"))\n"
        "    call DisplayTimedTextFromPlayer(Player(2), 0, 0, 60, \"TRIGSTR_7\")\n"
        "    if GetLocalPlayer() == Player(3) then\n"
        "        call DisplayTimedTextFromPlayer(Player(1), 0, 0, 60, \"no name here\")\n"
        "    endif\n"
        "endfunction\n"));
    info->strings = strings;
    T_STREQ(player_messages(0), "Arthas has been defeated.|J\xC3\xA4ina wurde besiegt. Gr\xC3\xBC\xC3\x9F" "e an %s, 100%");
    T_STREQ(player_messages(1), "Arthas has been defeated.|J\xC3\xA4ina wurde besiegt. Gr\xC3\xBC\xC3\x9F" "e an %s, 100%");
    T_STREQ(player_messages(2), "Arthas has been defeated.|J\xC3\xA4ina wurde besiegt. Gr\xC3\xBC\xC3\x9F" "e an %s, 100%");
    T_STREQ(player_messages(3), "Arthas has been defeated.|J\xC3\xA4ina wurde besiegt. Gr\xC3\xBC\xC3\x9F" "e an %s, 100%|"
        "no name here");
    T_NULL(currentplayer);
}

/* Per-player locals and globals alive across a wait survive a save: Vampirism Fire's timers hold
 * GetPlayerId(GetLocalPlayer()) in locals while they sleep. */
TEST(wc3_custom_maps, per_player_values_survive_a_save_across_a_wait) {
    cstring_t filename = Test_TempPath("wc3-per-player-save-test.bin");
    T_ASSERT(run_test_jass(
        "globals\n"
        "    integer tens = 0\n"
        "    player who = null\n"
        "endglobals\n"
        "function main takes nothing returns nothing\n"
        "    local integer pL = GetPlayerId(GetLocalPlayer())\n"
        "    set tens = pL * 10\n"
        "    set who = GetLocalPlayer()\n"
        "    call TriggerSleepAction(0.0)\n"
        "    call DisplayTextToPlayer(who, 0, 0, I2S(pL + tens))\n"
        "endfunction\n"
        "function mutate takes nothing returns nothing\n"
        "    set tens = 0\n"
        "    set who = null\n"
        "endfunction\n"));
    T_ASSERT(WriteGame(filename));
    jass_callbyname(level.vm, "mutate", false);
    T_ASSERT(ReadGame(filename));
    jass_runevents(level.vm);
    T_ASSERT(!jass_rterror_pending(level.vm));
    T_STREQ(player_messages(0), "0");
    T_STREQ(player_messages(2), "22");
    T_STREQ(player_messages(7), "77");
    remove(filename);
}

typedef struct {
    uint8_t data[1 << 16];
    uint32_t size, offset;
} memorySnapshot_t;

static bool memory_snapshot_write(void *context, void *data, uint32_t size) {
    memorySnapshot_t *m = context;
    if (m->size + size > sizeof(m->data)) return false;
    memcpy(m->data + m->size, data, size);
    m->size += size;
    return true;
}

static bool memory_snapshot_read(void *context, void *data, uint32_t size) {
    memorySnapshot_t *m = context;
    if (m->offset + size > m->size) return false;
    memcpy(data, m->data + m->offset, size);
    m->offset += size;
    return true;
}

/* Versions 12–15 added per-player values, the return-bug table, 28 lanes and fractional event damage.
 * Versions 16–18 distinguish unassigned locals and keep unified public handle ids. Version 20 keeps who holds each
 * handle number and version 21 the hashtables' contents. Only the current format loads. */
TEST(wc3_custom_maps, jass_snapshot_before_per_player_values_is_rejected) {
    static memorySnapshot_t m;
    uint32_t version;
    T_ASSERT(run_test_jass(
        "globals\n"
        "    integer localId = 0\n"
        "endglobals\n"
        "function main takes nothing returns nothing\n"
        "    set localId = GetPlayerId(GetLocalPlayer())\n"
        "endfunction\n"));
    m.size = m.offset = 0;
    T_ASSERT(jass_writesnapshot(level.vm, &(jassSnapshot_t){ &m, memory_snapshot_write }));
    memcpy(&version, m.data + sizeof(uint32_t), sizeof(version));
    T_EQ(version, 21);
    T_ASSERT(jass_readsnapshot(level.vm, &(jassSnapshot_t){ &m, memory_snapshot_read }));
    for (version = 11; version < 21; version++) {
        memcpy(m.data + sizeof(uint32_t), &version, sizeof(version));
        m.offset = 0;
        T_ASSERT(!jass_readsnapshot(level.vm, &(jassSnapshot_t){ &m, memory_snapshot_read }));
    }
}

/* An accepted limit: a native that changes one shared object, given a per-player argument, runs once per player and
 * the object keeps the last player's value (retail keeps one title per machine). DotA titles its multiboard so. */
TEST(wc3_custom_maps, shared_object_given_per_player_value_keeps_the_last_players) {
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "    local multiboard mb = CreateMultiboard()\n"
        "    call MultiboardSetTitleText(mb, \"player \" + I2S(GetPlayerId(GetLocalPlayer())))\n"
        "    call BJassAssert(MultiboardGetTitleText(mb) == \"player 15\", \"the last player's title stays\")\n"
        "endfunction\n"));
}

/* The unit of a type nearest to x on the line y = 0: the tests below place their units 64 apart. */
static edict_t *unit_at(uint32_t class_id, float x) {
    FOR_LOOP(i, globals.num_edicts) {
        edict_t *ent = g_edicts + i;
        if (ent->inuse && ent->class_id == class_id && fabsf(ent->s.origin2.x - x) < 1.0f) return ent;
    }
    return NULL;
}

/* X Hero Siege 3.45's -nofood command calls SetUnitUseFood; the unit leaves its owner's food used and comes back. */
TEST(wc3_custom_maps, set_unit_use_food_takes_a_unit_out_of_its_owners_food) {
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "    local integer base = GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_FOOD_USED)\n"
        "    local unit u = CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 0.0)\n"
        "    local integer used = GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_FOOD_USED) - base\n"
        "    call BJassAssert(used > 0, \"a footman uses food\")\n"
        "    call SetUnitUseFood(u, false)\n"
        "    call BJassAssert(GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_FOOD_USED) == base, \"off\")\n"
        "    call SetUnitUseFood(u, true)\n"
        "    call BJassAssert(GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_FOOD_USED) == base + used, \"on\")\n"
        "endfunction\n"));
}

/* X Hero Siege F-Day staggers its golems' Thunder Clap with BlzSetUnitAbilityCooldown (1-based level, #1462); the fixture's
 * Holy Light stands in. The value belongs to that unit's ability: the next cast's cooldown and the getter, not
 * another unit's copy or the type's data; removing the ability forgets it. */
TEST(wc3_custom_maps, unit_ability_cooldown_is_set_per_unit_and_level) {
    edict_t *first, *second;
    uint32_t const light = MAKEFOURCC('A','H','h','b');
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "    local unit a = CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 0.0)\n"
        "    local unit b = CreateUnit(Player(0), 'hfoo', 64.0, 0.0, 0.0)\n"
        "    local real stock = BlzGetAbilityCooldown('AHhb', 1)\n"
        "    call UnitAddAbility(a, 'AHhb')\n"
        "    call UnitAddAbility(b, 'AHhb')\n"
        "    call BlzSetUnitAbilityCooldown(a, 'AHhb', 1, 11.5)\n"
        "    call BJassAssert(BlzGetUnitAbilityCooldown(a, 'AHhb', 1) == 11.5, \"set\")\n"
        "    call BJassAssert(BlzGetUnitAbilityCooldown(a, 'AHhb', 2) == BlzGetAbilityCooldown('AHhb', 2), \"lvl 2\")\n"
        "    call BJassAssert(BlzGetUnitAbilityCooldown(b, 'AHhb', 1) == stock, \"other unit\")\n"
        "    call BJassAssert(BlzGetAbilityCooldown('AHhb', 1) == stock, \"type data\")\n"
        "endfunction\n"));
    first = unit_at(MAKEFOURCC('h','f','o','o'), 0.0f);
    second = unit_at(MAKEFOURCC('h','f','o','o'), 64.0f);
    T_NOT_NULL(first);
    T_NOT_NULL(second);
    if (!first || !second) return;
    S_SpellStartCooldown(first, light, 1); /* the cast commit's call */
    T_FEQ(S_SpellCooldownRemaining(first, light), 11.5f, 0.01f);
    S_SpellStartCooldown(second, light, 1);
    T_FEQ(S_SpellCooldownRemaining(second, light), G_AbilityLevel(light, 1)->cool, 0.01f);
    T_ASSERT(G_ActorRemoveSkill(first, light));
    T_ASSERT(G_ActorAddSkill(first, light));
    S_SpellEndCooldown(first, light);
    S_SpellStartCooldown(first, light, 1);
    T_FEQ(S_SpellCooldownRemaining(first, light), G_AbilityLevel(light, 1)->cool, 0.01f);
}
#endif
