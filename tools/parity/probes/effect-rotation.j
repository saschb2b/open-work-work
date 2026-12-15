// #1999. Back row shows identity and single quarter turns. Front row tests composition.
function Art takes real x, real y returns effect
    local effect e = AddSpecialEffect("Units\\Human\\Knight\\Knight.mdl", x, y)
    call BlzSetSpecialEffectHeight(e, 280.)
    call BlzSetSpecialEffectTimeScale(e, 0.)
    return e
endfunction

function Setup takes nothing returns nothing
    local real q = 1.5707963
    local effect e
    call SetCameraPosition(0., 0.)
    call SetCameraField(CAMERA_FIELD_TARGET_DISTANCE, 1950., 0.)
    call SetCameraField(CAMERA_FIELD_ANGLE_OF_ATTACK, 315., 0.)
    set e = Art(-510., 110.)
    call BlzSetSpecialEffectYaw(Art(-170., 110.), q)
    call BlzSetSpecialEffectPitch(Art(170., 110.), q)
    call BlzSetSpecialEffectRoll(Art(510., 110.), q)
    call BlzSetSpecialEffectOrientation(Art(-510., -210.), q, 0., 0.)
    call BlzSetSpecialEffectOrientation(Art(-170., -210.), 0., q, 0.)
    call BlzSetSpecialEffectOrientation(Art(170., -210.), 0., 0., q)
    set e = Art(510., -210.)
    call BlzSetSpecialEffectYaw(e, q)
    call BlzSetSpecialEffectYaw(e, q)
    call BlzSetSpecialEffectOrientation(Art(-510., -540.), 0.6, 0.9, 1.3)
    set e = Art(-170., -540.)
    call BlzSetSpecialEffectYaw(e, 0.6)
    call BlzSetSpecialEffectPitch(e, 0.9)
    call BlzSetSpecialEffectRoll(e, 1.3)
    set e = Art(170., -540.)
    call BlzSetSpecialEffectRoll(e, 1.3)
    call BlzSetSpecialEffectPitch(e, 0.9)
    call BlzSetSpecialEffectYaw(e, 0.6)
    set e = Art(510., -540.)
    call BlzSetSpecialEffectOrientation(e, 0.6, 0.9, 1.3)
    call BlzSetSpecialEffectPitch(e, 0.)
endfunction

function main takes nothing returns nothing
    call InitBlizzard()
    call FogEnable(false)
    call FogMaskEnable(false)
    call SetTimeOfDay(12.)
    call SuspendTimeOfDay(true)
    call TimerStart(CreateTimer(), 2., false, function Setup)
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
