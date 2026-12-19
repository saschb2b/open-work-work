//===========================================================================
// PROBE (issue #2916): which owner's Hero has its Herodeath line printed for Player 0. Every Hero is a Paladin, and
// its level names the case in the printed line. Phase A: the four neutral owners as the map leaves them. Phase B: the
// same four allied with Player 0 both ways (bj_ALLIANCE_ALLIED_VISION). Phase C: Players 1 - 8, each with one alliance
// setting of its own both ways, 8 with all but ALLIANCE_PASSIVE. Phase D: Player 9 with ALLIANCE_PASSIVE and no other.
// docs/games/warcraft-3/hero-death-message.md has the commands.
//===========================================================================
globals
    integer step = 0
endglobals

function Dies takes integer p, integer level, string what returns nothing
    local unit u = CreateUnit(Player(p), 'Hpal', -700.0 + 100.0 * level, -200.0, 270.0)
    if level > 1 then
        call SetHeroLevel(u, level, false)
    endif
    call Preload("PR level " + I2S(level) + " owner " + I2S(p) + " " + what)
    call SetUnitInvulnerable(u, false)
    call KillUnit(u)
endfunction

function Phase takes string name returns nothing
    call ClearTextMessages()
    call DisplayTimedTextToPlayer(Player(0), 0.0, 0.0, 30.0, name)
    call Preload("PR " + name)
endfunction

function Flag takes integer i returns alliancetype
    if i == 1 then
        return ALLIANCE_PASSIVE
    elseif i == 2 then
        return ALLIANCE_HELP_REQUEST
    elseif i == 3 then
        return ALLIANCE_HELP_RESPONSE
    elseif i == 4 then
        return ALLIANCE_SHARED_XP
    elseif i == 5 then
        return ALLIANCE_SHARED_SPELLS
    elseif i == 6 then
        return ALLIANCE_SHARED_VISION
    endif
    return ALLIANCE_SHARED_CONTROL
endfunction

// Player p and Player 0 with the settings from..to on, the others off, both ways.
function Ally takes integer p, integer from, integer to returns nothing
    local integer i = 1
    loop
        exitwhen i > 7
        call SetPlayerAlliance(Player(p), Player(0), Flag(i), i >= from and i <= to)
        call SetPlayerAlliance(Player(0), Player(p), Flag(i), i >= from and i <= to)
        set i = i + 1
    endloop
endfunction

function Neutrals takes string what returns nothing
    call Dies(PLAYER_NEUTRAL_AGGRESSIVE, 1, what)
    call Dies(bj_PLAYER_NEUTRAL_VICTIM, 2, what)
    call Dies(bj_PLAYER_NEUTRAL_EXTRA, 3, what)
    call Dies(PLAYER_NEUTRAL_PASSIVE, 4, what)
    call Dies(0, 9, "the reader's own")
endfunction

function Step takes nothing returns nothing
    local integer i = 1
    set step = step + 1
    if step == 1 then
        call Phase("A neutral owners, levels 1 hostile, 2 victim, 3 extra, 4 passive, 9 own")
        call Neutrals("default")
    elseif step == 2 then
        call Phase("B the same, allied with Player 0 both ways")
        set i = 0
        loop
            exitwhen i > 3
            call Ally(PLAYER_NEUTRAL_AGGRESSIVE + i, 1, 6)
            set i = i + 1
        endloop
        call Neutrals("allied")
    elseif step == 3 then
        call Phase("C Players 1 - 7, one setting each; 8 all but passive")
        loop
            exitwhen i > 7
            call Ally(i, i, i)
            call Dies(i, i, "one setting")
            set i = i + 1
        endloop
        call Ally(8, 2, 7)
        call Dies(8, 8, "all but passive")
    elseif step == 4 then
        call Phase("D Player 9, passive alone")
        call Ally(9, 1, 1)
        call Dies(9, 1, "passive alone")
    elseif step == 5 then
        call Phase("E done")
        call PreloadGenEnd("hero-death-message-neutral.txt")
    endif
endfunction

function Log takes nothing returns nothing
    local integer p = PLAYER_NEUTRAL_AGGRESSIVE
    local integer i
    local string s
    loop
        exitwhen p > PLAYER_NEUTRAL_AGGRESSIVE + 3
        set s = "PR settings " + I2S(p)
        set i = 1
        loop
            exitwhen i > 7
            if GetPlayerAlliance(Player(p), Player(0), Flag(i)) then
                set s = s + " to0:" + I2S(i)
            endif
            if GetPlayerAlliance(Player(0), Player(p), Flag(i)) then
                set s = s + " from0:" + I2S(i)
            endif
            set i = i + 1
        endloop
        call Preload(s)
        set p = p + 1
    endloop
endfunction

function main takes nothing returns nothing
    call InitBlizzard()
    call PreloadGenClear()
    call PreloadGenStart()
    call FogEnable(false)
    call FogMaskEnable(false)
    call SetTimeOfDay(12.0)
    call SuspendTimeOfDay(true)
    call SetCameraPosition(-300.0, -300.0)
    call Log()
    call TimerStart(CreateTimer(), 6.0, true, function Step)
endfunction

function config takes nothing returns nothing
    call SetPlayers(1)
    call SetTeams(1)
    call SetGamePlacement(MAP_PLACEMENT_TEAMS_TOGETHER)
    call DefineStartLocation(0, 0.0, 0.0)
    call SetPlayerStartLocation(Player(0), 0)
    call SetPlayerColor(Player(0), ConvertPlayerColor(0))
    call SetPlayerRacePreference(Player(0), RACE_PREF_HUMAN)
    call SetPlayerRaceSelectable(Player(0), true)
    call SetPlayerController(Player(0), MAP_CONTROL_USER)
    call SetPlayerTeam(Player(0), 0)
    call SetPlayerSlotAvailable(Player(0), MAP_CONTROL_USER)
    call InitGenericPlayerSlots()
endfunction
