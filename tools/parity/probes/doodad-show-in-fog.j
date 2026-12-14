// PROBE (issue #1316): which doodads 1.29.2 draws by fog state. Pack it with maptool -script onto a maptool -newmap
// map whose war3map.doo (version 8, subversion 11, z 0) holds rows of showInFog=0 doodads (YOlb y=384, YOtf y=192,
// YObb y=0) and showInFog=1 ones (LOh1 y=-192, LObr y=-384) at x = 128, 320, 384 .. 768 (64 apart); the run command
// and the result are in docs/games/warcraft-3/fog-and-cinematics.md#doodads-hidden-in-fog. Phase A (1 s): a started VISIBLE modifier, radius 512 at (0,0). Phase B (12 s): radius 256.
// Phase C (24 s): no modifier, a Footman of Player 0 at (-1100,0) (day sight 1400). Phase D (36 s): FogMaskEnable
// false. Each phase logs "PR <phase> t=<s> local=<id> mask=<b> <V|F|M per column at y=0>" one second in.
globals
    fogmodifier fm = null
    integer step = 0
    string ph = "A"
endglobals

function Yes takes boolean b returns string
    if b then
        return "1"
    endif
    return "0"
endfunction

function Cell takes real x returns string
    if IsVisibleToPlayer(x, 0, Player(0)) then
        return "V"
    elseif IsFoggedToPlayer(x, 0, Player(0)) then
        return "F"
    endif
    return "M"
endfunction

function Log takes nothing returns nothing
    local string s = ""
    local integer i = 0
    local real array xs
    set xs[0] = 128
    set xs[1] = 320
    set xs[2] = 384
    set xs[3] = 448
    set xs[4] = 512
    set xs[5] = 576
    set xs[6] = 640
    set xs[7] = 704
    set xs[8] = 768
    loop
        exitwhen i > 8
        set s = s + Cell(xs[i])
        set i = i + 1
    endloop
    call Preload("PR " + ph + " t=" + I2S(step) + " local=" + I2S(GetPlayerId(GetLocalPlayer())) + " mask=" + Yes(IsFogMaskEnabled()) + " " + s)
endfunction

function Swap takes real r returns nothing
    if fm != null then
        call FogModifierStop(fm)
        call DestroyFogModifier(fm)
        set fm = null
    endif
    if r > 0 then
        set fm = CreateFogModifierRadius(Player(0), FOG_OF_WAR_VISIBLE, 0, 0, r, true, false)
        call FogModifierStart(fm)
    endif
endfunction

function Tick takes nothing returns nothing
    set step = step + 1
    if step == 1 then
        call SetTimeOfDay(12.0)
        call SuspendTimeOfDay(true)
        call SetCameraPosition(400, 0)
        call Swap(512)
    elseif step == 12 then
        set ph = "B"
        call Swap(256)
    elseif step == 24 then
        set ph = "C"
        call Swap(0)
        call CreateUnit(Player(0), 'hfoo', -1100, 0, 0)
    elseif step == 36 then
        set ph = "D"
        call FogMaskEnable(false)
    elseif step == 48 then
        call PreloadGenEnd("doodad-fog.txt")
    endif
    if step == 2 or step == 13 or step == 25 or step == 37 then
        call Log()
    endif
endfunction

function main takes nothing returns nothing
    call InitBlizzard()
    call TimerStart(CreateTimer(), 1.0, true, function Tick)
endfunction

function config takes nothing returns nothing
    call SetPlayers(2)
    call SetTeams(2)
    call SetGamePlacement(MAP_PLACEMENT_TEAMS_TOGETHER)
    call DefineStartLocation(0, -2000, -2000)
    call DefineStartLocation(1, 2000, 2000)
    call SetPlayerStartLocation(Player(0), 0)
    call SetPlayerStartLocation(Player(1), 1)
    call SetPlayerColor(Player(0), ConvertPlayerColor(0))
    call SetPlayerColor(Player(1), ConvertPlayerColor(1))
    call SetPlayerRacePreference(Player(0), RACE_PREF_HUMAN)
    call SetPlayerRacePreference(Player(1), RACE_PREF_HUMAN)
    call SetPlayerController(Player(0), MAP_CONTROL_USER)
    call SetPlayerController(Player(1), MAP_CONTROL_COMPUTER)
    call SetPlayerTeam(Player(0), 0)
    call SetPlayerTeam(Player(1), 1)
    call SetPlayerSlotAvailable(Player(0), MAP_CONTROL_USER)
    call SetPlayerSlotAvailable(Player(1), MAP_CONTROL_COMPUTER)
endfunction
