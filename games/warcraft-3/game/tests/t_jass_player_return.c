#ifdef BZ_TESTS

/* A return in one player's branch, `if GetLocalPlayer() != p then return endif` before what p alone shall see
 * (docs/games/warcraft-3/jass-local-player.md). 1.29.2 runs the script on every machine and each goes on for itself, so
 * here the players at a machine decide what becomes of the function. Such a return ended it for every player when an
 * expression had called it, and for none at a thread's own level. */
#include "t_jass_memory.h"
#include "../../jass/jstate.h"

#define JPR_FRAMES 6u // frames; more than the one wait of any case takes
#define JPR_TWO 0x3u  // players 0 and 1 at a machine each
#define JPR_ZERO 0x1u // only player 0, as in a game against computers
#define JPR_ONE 0x2u  // only player 1

/* What the machine of player `number` has in the script's `log`. */
static cstring_t jpr_log(uint32_t number) {
    FOR_EACH_LIST(jassdict_t const, item, level.vm->globals)
        if (!strcmp(item->key, "log")) return item->value.lanes ? item->value.lanes[number].value : item->value.value;
    return "";
}

static void jpr_start(uint32_t machines, cstring_t functions, cstring_t body) {
    static char source[4096];
    snprintf(source, sizeof(source),
        "globals\n"
        "  string log = \"\"\n"
        "endglobals\n"
        "function Note takes string s returns nothing\n"
        "  set log = log + s + \" \"\n"
        "endfunction\n"
        "%sfunction main takes nothing returns nothing\n  local integer x = 0\n%s\n  call Note(\"after\")\nendfunction\n",
        functions, body);
    reset_entities();
    level.time = 1000;
    FOR_LOOP(k, MAX_PLAYERS) {
        mapPlayer_t *player = (mapPlayer_t *)level.mapinfo->players + k;
        player->used = machines >> k & 1u;
        player->playerType = player->used ? kPlayerTypeHuman : kPlayerTypeNone;
    }
    T_ASSERT(run_test_jass(source));
}

/* What both players' machines noted in the end, straight through and with a save and a load before every frame. */
static void jpr_play(uint32_t machines, cstring_t functions, cstring_t body, cstring_t zero, cstring_t one) {
    FOR_LOOP(reload, 2) {
        jpr_start(machines, functions, body);
        FOR_LOOP(i, JPR_FRAMES) {
            if (reload) T_ASSERT(jass_memory_reload());
            level.time += FRAMETIME;
            jass_runevents(level.vm);
        }
        T_ASSERT(!jass_rterror_pending(level.vm));
        T_STREQ(jpr_log(0), zero);
        T_STREQ(jpr_log(1), one);
        T_NULL(currentplayer);
    }
}

static char const jpr_ping[] =
    "function Ping takes player p returns nothing\n"
    "  if GetLocalPlayer() != p then\n"
    "    return\n"
    "  endif\n"
    "  call Note(\"ping\")\n"
    "endfunction\n";

TEST(wc3_jass_player_return, the_others_run_the_rest_for_themselves) {
    jpr_play(JPR_TWO, jpr_ping, "call Ping(Player(1))", "after ", "ping after ");
}

/* With one machine there is one run. The computers' answers, which 1.29.2 never asks, do not part it. */
TEST(wc3_jass_player_return, one_machine_decides_for_everybody) {
    jpr_play(JPR_ONE, jpr_ping, "call Ping(Player(1))", "ping after ", "ping after ");
    jpr_play(JPR_ZERO, jpr_ping, "call Ping(Player(1))", "after ", "after ");
}

/* A machine whose player has left runs nothing any more. */
TEST(wc3_jass_player_return, a_player_who_left_decides_nothing) {
    game.clients[0].jass.left = true;
    jpr_play(JPR_TWO, jpr_ping, "call Ping(Player(1))", "ping after ", "ping after ");
    game.clients[0].jass.left = false;
}

TEST(wc3_jass_player_return, an_expression_gets_a_value_from_each) {
    static char const mine[] =
        "function Mine takes player p returns boolean\n"
        "  if GetLocalPlayer() != p then\n"
        "    return false\n"
        "  endif\n"
        "  call Note(\"mine\")\n"
        "  return true\n"
        "endfunction\n";
    cstring_t const body = "if Mine(Player(1)) then\ncall Note(\"yes\")\nendif";
    jpr_play(JPR_TWO, mine, body, "after ", "mine yes after ");
    jpr_play(JPR_ONE, mine, body, "mine yes after ", "mine yes after ");
    jpr_play(JPR_ZERO, mine, body, "after ", "after ");
}

/* Nobody at a machine is left to run the rest, whatever the other players would have done. */
TEST(wc3_jass_player_return, nothing_follows_when_all_have_returned) {
    static char const side[] =
        "function Side takes nothing returns integer\n"
        "  if GetLocalPlayer() == Player(0) then\n"
        "    return 10\n"
        "  elseif GetLocalPlayer() == Player(1) then\n"
        "    return 20\n"
        "  endif\n"
        "  call Note(\"rest\")\n"
        "  return 30\n"
        "endfunction\n";
    cstring_t const body = "set x = Side()\ncall Note(I2S(x))";
    jpr_play(JPR_TWO, side, body, "10 after ", "20 after ");
    jpr_play(JPR_ONE, side, body, "10 after ", "20 after ");
    jpr_play(0x4u, side, body, "rest 30 after ", "rest 30 after "); /* player 2's machine alone */
}

/* The rest can be in the middle of a loop and of a branch, and goes around for itself. */
TEST(wc3_jass_player_return, a_loop_goes_on_for_the_others) {
    static char const count[] =
        "function Count takes nothing returns nothing\n"
        "  local integer i = 0\n"
        "  loop\n"
        "    exitwhen i == 3\n"
        "    set i = i + 1\n"
        "    if i == 2 then\n"
        "      if GetLocalPlayer() == Player(0) then\n"
        "        return\n"
        "      endif\n"
        "      call Note(\"two\")\n"
        "    endif\n"
        "    call Note(I2S(i))\n"
        "  endloop\n"
        "  call Note(\"end\")\n"
        "endfunction\n";
    jpr_play(JPR_TWO, count, "call Count()", "1 after ", "1 two 2 3 end after ");
    jpr_play(JPR_ONE, count, "call Count()", "1 two 2 3 end after ", "1 two 2 3 end after ");
}

/* A test of the local player inside another one is in that player's context already, where a return is a plain one. */
TEST(wc3_jass_player_return, a_return_two_branches_deep_ends_the_function) {
    jpr_play(JPR_TWO,
        "function Nested takes nothing returns nothing\n"
        "  if GetLocalPlayer() == Player(1) then\n"
        "    if GetLocalPlayer() == Player(1) then\n"
        "      return\n"
        "    endif\n"
        "    call Note(\"never\")\n"
        "  endif\n"
        "  call Note(\"rest\")\n"
        "endfunction\n",
        "call Nested()\nif GetLocalPlayer() == Player(1) then\ncall Note(\"one\")\nelse\ncall Note(\"other\")\nendif",
        "rest other after ", "one after ");
}

static char const jpr_slow[] =
    "function Slow takes nothing returns integer\n"
    "  if GetLocalPlayer() == Player(0) then\n"
    "    return 7\n"
    "  endif\n"
    "  call Note(\"waits\")\n"
    "  call TriggerSleepAction(0.1)\n"
    "  call Note(\"woke\")\n"
    "  return 8\n"
    "endfunction\n";

/* Two machines would lose each other over a wait that only one of them has. Here the thread sleeps for both, the rest of
 * the one player's run is dropped, and the function gives what the other returned. */
TEST(wc3_jass_player_return, a_wait_ends_the_rest) {
    cstring_t const body = "set x = 100 + Slow()\ncall Note(I2S(x))";
    jpr_play(JPR_TWO, jpr_slow, body, "107 after ", "waits 107 after ");
    jpr_play(JPR_ONE, jpr_slow, body, "waits woke 108 after ", "waits woke 108 after ");
    jpr_play(JPR_ZERO, jpr_slow, body, "107 after ", "107 after ");
}

TEST(wc3_jass_player_return, what_called_the_function_waits_too) {
    jpr_start(JPR_TWO, jpr_slow, "set x = 100 + Slow()\ncall Note(I2S(x))");
    T_STREQ(jpr_log(0), "");
    T_STREQ(jpr_log(1), "waits ");
    level.time += FRAMETIME;
    jass_runevents(level.vm);
    T_STREQ(jpr_log(0), "107 after ");
}

/* The same as a statement, below a function that goes on for both afterwards. */
TEST(wc3_jass_player_return, a_caller_goes_on_after_the_wait) {
    static char const outer[] =
        "function Guarded takes nothing returns nothing\n"
        "  if GetLocalPlayer() != Player(1) then\n"
        "    return\n"
        "  endif\n"
        "  call Note(\"waits\")\n"
        "  call TriggerSleepAction(0.1)\n"
        "  call Note(\"woke\")\n"
        "endfunction\n"
        "function Outer takes nothing returns nothing\n"
        "  call Guarded()\n"
        "  call Note(\"outer\")\n"
        "endfunction\n";
    jpr_play(JPR_TWO, outer, "call Outer()", "outer after ", "waits outer after ");
    jpr_play(JPR_ONE, outer, "call Outer()", "waits woke outer after ", "waits woke outer after ");
}

#endif
