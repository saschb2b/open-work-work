// #1351. Sheep Tag v 8.0's terrain with its own SetDayNightModels (DNCLordaeron) and no time-of-day call. Records the
// time of day at 0 s and 1 s, then looks at the dirt circle by the shops (-256,-1100) with fog off: one shot at the
// starting time, then one each at 12, 0, 3, 5, 5.5, 6, 18 and 19 o'clock (time suspended), then at midnight with the
// lightning bolt doodads hidden and with the torches hidden too. Pack: maptool -script "Sheep Tag v 8.0.w3m"
// -data War3.mpq -data War3x.mpq -j sheep-terrain-light.j -save sheep-light.w3m; run with STEP_SHOTS=DIR
// STEP_READY=sheep-ready.txt STEP_SECONDS=2 STEP_COUNT=11 STEP_CONTINUE=400,535 tools/oww.py retail sheep-light.w3m --result sheep-light.txt
// --fullscreen --size 800x600 --driver "python3 tools/parity/probes/step-shots-driver.py". The falloff of
// docs/architecture/environment-lighting.md#omni-lights came from the map repacked with only the centre bolt in
// war3map.doo (and one without bolts), compared at midnight.
globals
    real tod0 = -1
    real array hours
    integer step = 0
endglobals

function Mark takes string file, string line returns nothing
    call PreloadGenClear()
    call PreloadGenStart()
    call Preload(line)
    call PreloadGenEnd(file)
endfunction

function Ready takes nothing returns nothing
    call Mark("sheep-ready.txt", "TOD0 "+R2S(tod0)+" TOD1 "+R2S(GetFloatGameState(GAME_STATE_TIME_OF_DAY)))
endfunction

// Each 2 s from 3 s: the next hour, held, so shot k (at 2+2k s) shows hours[k-1].
function Step takes nothing returns nothing
    if step == 8 then
        call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 0)
        call SetDoodadAnimation(-256, -1000, 2000, 'YOlb', false, "hide", false)
    elseif step == 9 then
        call SetDoodadAnimation(-256, -1000, 2000, 'LOth', false, "hide", false)
    endif
    if step >= 8 and step < 10 then
        set step = step+1
        return
    endif
    if step == 10 then
        call Mark("sheep-light.txt", "SHEEP TOD0 "+R2S(tod0))
        call DestroyTimer(GetExpiredTimer())
        return
    endif
    call SuspendTimeOfDay(true)
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, hours[step])
    set step = step+1
endfunction

function Begin takes nothing returns nothing
    call Step()
    call TimerStart(CreateTimer(), 2, true, function Step)
endfunction

function Start takes nothing returns nothing
    set tod0 = GetFloatGameState(GAME_STATE_TIME_OF_DAY)
    set hours[0] = 12
    set hours[1] = 0
    set hours[2] = 3
    set hours[3] = 5
    set hours[4] = 5.5
    set hours[5] = 6
    set hours[6] = 18
    set hours[7] = 19
    call FogEnable(false)
    call FogMaskEnable(false)
    call SetCameraPosition(-256, -1100)
    call TimerStart(CreateTimer(), 1, false, function Ready)
    call TimerStart(CreateTimer(), 3, false, function Begin)
endfunction

function main takes nothing returns nothing
    call SetCameraBounds(-5120.0 + GetCameraMargin(CAMERA_MARGIN_LEFT), -5760.0 + GetCameraMargin(CAMERA_MARGIN_BOTTOM), 5504.0 - GetCameraMargin(CAMERA_MARGIN_RIGHT), 4352.0 - GetCameraMargin(CAMERA_MARGIN_TOP), -5120.0 + GetCameraMargin(CAMERA_MARGIN_LEFT), 4352.0 - GetCameraMargin(CAMERA_MARGIN_TOP), 5504.0 - GetCameraMargin(CAMERA_MARGIN_RIGHT), -5760.0 + GetCameraMargin(CAMERA_MARGIN_BOTTOM))
    call SetDayNightModels("Environment\\DNC\\DNCLordaeron\\DNCLordaeronTerrain\\DNCLordaeronTerrain.mdl", "Environment\\DNC\\DNCLordaeron\\DNCLordaeronUnit\\DNCLordaeronUnit.mdl")
    call InitBlizzard()
    call TimerStart(CreateTimer(), 0, false, function Start)
endfunction

function config takes nothing returns nothing
    call SetPlayers(1)
    call SetTeams(1)
    call SetGamePlacement(MAP_PLACEMENT_TEAMS_TOGETHER)
    call DefineStartLocation(0, -256.0, -1728.0)
    call SetPlayerStartLocation(Player(0), 0)
    call SetPlayerColor(Player(0), ConvertPlayerColor(0))
    call SetPlayerRacePreference(Player(0), RACE_PREF_HUMAN)
    call SetPlayerRaceSelectable(Player(0), true)
    call SetPlayerController(Player(0), MAP_CONTROL_USER)
    call SetPlayerTeam(Player(0), 0)
    call SetPlayerSlotAvailable(Player(0), MAP_CONTROL_USER)
    call InitGenericPlayerSlots()
endfunction
