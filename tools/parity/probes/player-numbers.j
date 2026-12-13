//===========================================================================
// PROBE (issue #899): which Player(n), 0-27, a classic map (w3i version 25, 12 player slots) has in 1.29.2, and
// whether CreateUnit makes a Footman for it. Per number one line
// "PR n=<n> null=<0|1> id=<GetPlayerId> unit=<0|1> owner=<owner's id> ctl=<controller> slot=<slot state>
// color=<color> ally0=<IsPlayerAlly(Player(0), p)> same=<number of the lowest n whose Player(n) is this one>", then
// the neutral constants. Result player-numbers.txt; pack onto a classic one-player map with maptool -script and run
// with tools/oww.py retail MAP --result player-numbers.txt. The result is in docs/games/warcraft-3/reforged-maps.md.
//===========================================================================
globals
    player array pl
endglobals

function B2S takes boolean b returns string
    if b then
        return "1"
    endif
    return "0"
endfunction

function Row takes integer n returns nothing
    local player p = Player(n)
    local unit u = null
    local integer same = n
    local integer k = 0
    local string s = "PR n=" + I2S(n)
    set pl[n] = p
    if p == null then
        call Preload(s + " null=1")
        return
    endif
    loop
        exitwhen k >= n
        if pl[k] == p and same == n then
            set same = k
        endif
        set k = k + 1
    endloop
    set u = CreateUnit(p, 'hfoo', -1400.0 + 100.0 * ModuloInteger(n, 7), -600.0 + 200.0 * (n / 7), 270.0)
    set s = s + " null=0 id=" + I2S(GetPlayerId(p)) + " unit=" + B2S(u != null)
    if u != null then
        set s = s + " owner=" + I2S(GetPlayerId(GetOwningPlayer(u)))
    endif
    set s = s + " ctl=" + I2S(GetHandleId(GetPlayerController(p))) + " slot=" + I2S(GetHandleId(GetPlayerSlotState(p)))
    set s = s + " color=" + I2S(GetHandleId(GetPlayerColor(p))) + " ally0=" + B2S(IsPlayerAlly(Player(0), p))
    call Preload(s + " same=" + I2S(same))
endfunction

function Report takes nothing returns nothing
    local integer n = 0
    loop
        exitwhen n > 27
        call Row(n)
        set n = n + 1
    endloop
    call Preload("PR NA=" + I2S(PLAYER_NEUTRAL_AGGRESSIVE) + " NP=" + I2S(PLAYER_NEUTRAL_PASSIVE) + " bjmax=" + I2S(bj_MAX_PLAYERS) + " bjslots=" + I2S(bj_MAX_PLAYER_SLOTS) + " victim=" + I2S(bj_PLAYER_NEUTRAL_VICTIM) + " extra=" + I2S(bj_PLAYER_NEUTRAL_EXTRA))
    call PreloadGenEnd("player-numbers.txt")
endfunction

function main takes nothing returns nothing
    call InitBlizzard()
    call PreloadGenClear()
    call PreloadGenStart()
    call FogEnable(false)
    call FogMaskEnable(false)
    call TimerStart(CreateTimer(), 1.0, false, function Report)
endfunction

function config takes nothing returns nothing
    call SetPlayers(1)
    call SetTeams(1)
    call SetGamePlacement(MAP_PLACEMENT_TEAMS_TOGETHER)
    call DefineStartLocation(0, -2048.0, 2048.0)
    call SetPlayerStartLocation(Player(0), 0)
    call SetPlayerColor(Player(0), ConvertPlayerColor(0))
    call SetPlayerRacePreference(Player(0), RACE_PREF_HUMAN)
    call SetPlayerRaceSelectable(Player(0), true)
    call SetPlayerController(Player(0), MAP_CONTROL_USER)
    call SetPlayerTeam(Player(0), 0)
    call SetPlayerSlotAvailable(Player(0), MAP_CONTROL_USER)
    call InitGenericPlayerSlots()
endfunction
