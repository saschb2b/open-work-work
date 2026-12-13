// #1096: does a creep camp's minimap disc stay after its creeps go while nobody sees them? Packed onto
// (2)BootyBay.w3m (dark mask). Player 0 has no unit, so nothing is in sight. Camps of three paused wolves:
// A removed in main (DotA 6.83c's trick), B removed and C killed at 30 s, D alive throughout, E removed at
// 30 s then shown by a VISIBLE fog modifier from 60 s to 90 s, F made at 30 s and removed at 31 s.
// Pack: maptool -script "(2)BootyBay.w3m" -data War3.mpq -data War3x.mpq -j camp-memory.j -save cmem.w3m.
// 1.29.2 at T 111: discs at A, B, C, D and F; none at E (docs/games/warcraft-3/minimap-markers.md).
globals
    integer tick = 0
    group gb = CreateGroup()
    group gc = CreateGroup()
    group ge = CreateGroup()
    group gf = CreateGroup()
    fogmodifier fe
endglobals

function Camp takes real x, real y, group g returns nothing
    local integer i = 0
    local unit u
    loop
        exitwhen i > 2
        set u = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE), 'nwlt', x + 60 * i, y, 270)
        call PauseUnit(u, true)
        if g != null then
            call GroupAddUnit(g, u)
        endif
        set i = i + 1
    endloop
endfunction

function RemoveEnum takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function KillEnum takes nothing returns nothing
    call KillUnit(GetEnumUnit())
endfunction

function Tick takes nothing returns nothing
    set tick = tick + 1
    call ClearTextMessages()
    call DisplayTimedTextToPlayer(Player(0), 0, 0, 2, "T " + I2S(tick))
    if tick == 30 then
        call ForGroup(gb, function RemoveEnum)
        call ForGroup(gc, function KillEnum)
        call ForGroup(ge, function RemoveEnum)
        call Camp(-3500, -3000, gf)
    elseif tick == 31 then
        call ForGroup(gf, function RemoveEnum)
    elseif tick == 60 then
        set fe = CreateFogModifierRadius(Player(0), FOG_OF_WAR_VISIBLE, 7060, 2000, 600, true, false)
        call FogModifierStart(fe)
    elseif tick == 90 then
        call DestroyFogModifier(fe)
    endif
endfunction

function main takes nothing returns nothing
    local group ga = CreateGroup()
    call SetCameraBounds(-10240, -5376, 10240, 3840, -10240, 3840, 10240, -5376)
    call InitBlizzard()
    call SetCreepCampFilterState(true)
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12)
    call SuspendTimeOfDay(true)
    call Camp(-7000, 2000, ga)
    call ForGroup(ga, function RemoveEnum)
    call Camp(-3500, 2000, gb)
    call Camp(0, 2000, gc)
    call Camp(3500, 2000, null)
    call Camp(7000, 2000, ge)
    call SetCameraPosition(0, 0)
    call TimerStart(CreateTimer(), 1, true, function Tick)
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
