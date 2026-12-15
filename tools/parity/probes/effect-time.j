// #1999. Frozen Holy Bolt and Farm models, sampled in seconds.
globals
    effect array art
endglobals

function Pose takes integer i, real t returns nothing
    call BlzSetSpecialEffectTime(art[i], t)
    call BlzSetSpecialEffectTime(art[i+5], t * 10.)
endfunction

function Seek takes nothing returns nothing
    call Pose(0, 0.0)
    call Pose(1, 0.4)
    call Pose(2, 0.8)
    call Pose(3, 1.2)
    call Pose(4, 2.0)
endfunction

function Ready takes nothing returns nothing
    call PreloadGenEnd("effect-ready.txt")
endfunction

function Setup takes nothing returns nothing
    local integer i = 0
    local real x
    call SetCameraPosition(0., 0.)
    call SetCameraField(CAMERA_FIELD_TARGET_DISTANCE, 1650., 0.)
    call SetCameraField(CAMERA_FIELD_ANGLE_OF_ATTACK, 330., 0.)
    loop
        exitwhen i == 5
        set x = I2R(i - 2) * 300.
        set art[i] = AddSpecialEffect("Abilities\\Spells\\Human\\HolyBolt\\HolyBoltSpecialArt.mdl", x, -200.)
        call BlzSetSpecialEffectScale(art[i], 2.)
        call BlzSetSpecialEffectTimeScale(art[i], 0.)
        set art[i+5] = AddSpecialEffect("Buildings\\Human\\Farm\\Farm.mdl", x, 200.)
        call BlzSetSpecialEffectTimeScale(art[i+5], 0.)
        set i = i + 1
    endloop
    call TimerStart(CreateTimer(), 0.2, false, function Seek)
endfunction

function main takes nothing returns nothing
    call InitBlizzard()
    call PreloadGenClear()
    call PreloadGenStart()
    call FogEnable(false)
    call FogMaskEnable(false)
    call SetTimeOfDay(12.)
    call SuspendTimeOfDay(true)
    call TimerStart(CreateTimer(), 2., false, function Setup)
    call TimerStart(CreateTimer(), 4., false, function Ready)
endfunction

function config takes nothing returns nothing
    call SetPlayers(1)
    call SetTeams(1)
    call SetGamePlacement(MAP_PLACEMENT_TEAMS_TOGETHER)
    call DefineStartLocation(0, 0., 0.)
    call SetPlayerStartLocation(Player(0), 0)
    call SetPlayerColor(Player(0), ConvertPlayerColor(0))
    call SetPlayerRacePreference(Player(0), RACE_PREF_HUMAN)
    call SetPlayerRaceSelectable(Player(0), true)
    call SetPlayerController(Player(0), MAP_CONTROL_USER)
    call SetPlayerTeam(Player(0), 0)
    call SetPlayerSlotAvailable(Player(0), MAP_CONTROL_USER)
    call InitGenericPlayerSlots()
endfunction
