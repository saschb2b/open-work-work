// Three barrels start on the centre row. Only the final axis of each move should survive.
function Rows takes nothing returns nothing
    local string model = "Buildings\\Other\\BarrelsUnit\\BarrelsUnit.mdl"
    local effect a = AddSpecialEffect(model, -360., 0.)
    local effect b = AddSpecialEffect(model, 0., 0.)
    local effect c = AddSpecialEffect(model, 360., 0.)
    call SetCameraPosition(0., 0.)
    call BlzSetSpecialEffectPosition(a, 100., 280., 128.)
    call BlzSetSpecialEffectX(a, -320.)
    call BlzSetSpecialEffectX(b, -480.)
    call BlzSetSpecialEffectY(b, 0.)
    call BlzSetSpecialEffectY(c, -280.)
    call BlzSetSpecialEffectZ(c, BlzGetLocalSpecialEffectZ(b))
endfunction

function main takes nothing returns nothing
    call InitBlizzard()
    call FogEnable(false)
    call FogMaskEnable(false)
    call SetTimeOfDay(12.)
    call SuspendTimeOfDay(true)
    call TimerStart(CreateTimer(), 2., false, function Rows)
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
