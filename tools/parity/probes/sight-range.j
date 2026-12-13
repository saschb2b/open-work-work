// #1152 on a flat map. The first hidden offsets east, west, north, south and northeast.
globals
    integer step = 0
    unit scout
    constant real X = 0
    constant real Y = 0
    string array rows
endglobals

function Range takes real dx, real dy returns string
    local integer i = 0
    loop
        exitwhen i > 1600 or not IsVisibleToPlayer(X+dx*i,Y+dy*i,Player(0))
        set i = i+16
    endloop
    return I2S(i)
endfunction

function Step takes nothing returns nothing
    local integer i = 0
    if step > 0 then
        set rows[step] = R2S(GetUnitX(scout))+" "+R2S(GetUnitY(scout))+" "+R2S(GetFloatGameState(GAME_STATE_TIME_OF_DAY))
        set rows[step] = rows[step]+" "+Range(1,0)+" "+Range(-1,0)+" "+Range(0,1)+" "+Range(0,-1)+" "+Range(1,1)
        call RemoveUnit(scout)
    endif
    if step == 8 then
        call PreloadGenClear()
        call PreloadGenStart()
        loop
            set i = i+1
            call Preload("RANGE "+I2S(i)+" "+rows[i])
            exitwhen i == step
        endloop
        call PreloadGenEnd("sight-range.txt")
        call DestroyTimer(GetExpiredTimer())
    else
        if step == 4 then
            call SetFloatGameState(GAME_STATE_TIME_OF_DAY,12)
        endif
        set scout = CreateUnit(Player(0),'hpea',X+ModuloInteger(step,4)*48,Y,270)
        call PauseUnit(scout,true)
    endif
    set step = step+1
endfunction

function main takes nothing returns nothing
    call InitBlizzard()
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY,0)
    call SuspendTimeOfDay(true)
    call TimerStart(CreateTimer(),1,true,function Step)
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
