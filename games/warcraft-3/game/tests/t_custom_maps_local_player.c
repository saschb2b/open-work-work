#ifdef BZ_TESTS
/* Regression tests for GetLocalPlayer() and per-player values as custom maps use them (Vampirism Fire, DotA, Legion TD,
 * Island Defense): docs/games/warcraft-3/jass-local-player.md. No test names a map or reads its archive. */
#include "test.h"
#include "../g_local.h"
#include "jass/jass.h"
#include <string.h>

bool run_test_jass(cstring_t src);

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
        "    call BJassAssert(localId >= 0 and localId < 16, \"every player has its own id\")\n"
        "    call ExecuteFunc(\"Later\")\n"
        "endfunction\n"));
    T_STREQ(player_messages(0), "human|all 0");
    T_STREQ(player_messages(1), "human|all 1|colour 7");
    T_STREQ(player_messages(2), "third|all 2");
    T_STREQ(player_messages(3), "all 3");
    T_NULL(currentplayer);
}

/* GetLocalPlayer() has a lane only for the map's own players. A classic map's engine players 12-23 have no machine, so
 * no per-player code runs for them: its script never sees ids 16-23, nor a second 12-15 beside its neutrals (engine
 * 24-27, whose ids it reads as 12-15). On a 1.29 map all 28 lanes run. */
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

/* Snapshot version 13 stores 28 lanes per per-player value. A version 12 snapshot (16 lanes) or 11 (no per-player
 * values) must be rejected. */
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
    T_EQ(version, 13);
    T_ASSERT(jass_readsnapshot(level.vm, &(jassSnapshot_t){ &m, memory_snapshot_read }));
    for (version = 11; version <= 12; version++) {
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

#endif
