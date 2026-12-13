// #1136. (4)LostTemple.w3m. Capture spawn-sight.txt. Groups are owner, enemy, shared viewer.
globals
    unit scout
    integer step = 0
    string array rows
endglobals

function State takes real x, real y, player p returns string
    if IsVisibleToPlayer(x,y,p) then
        return "V"
    elseif IsFoggedToPlayer(x,y,p) then
        return "F"
    endif
    return "M"
endfunction

function Sample takes nothing returns string
    local integer i = 0
    local integer j
    local string row = ""
    loop
        exitwhen i > 2
        set j = 0
        loop
            exitwhen j > 12
            set row = row + State(1600+128*j,-6400,Player(i))
            set j = j+1
        endloop
        set row = row + State(-1800,-6400,Player(i))+" "
        set i = i+1
    endloop
    return row
endfunction

function Step takes nothing returns nothing
    local integer i = 0
    set rows[step*2] = Sample()
    if step == 0 then
        set scout = CreateUnit(Player(0),'hpea',1600,-6400,270)
    elseif step == 1 then
        call SetUnitPosition(scout,-1800,-6400)
    elseif step == 2 then
        call SetUnitOwner(scout,Player(1),true)
    elseif step == 3 then
        call RemoveUnit(scout)
    elseif step == 4 then
        call SetFloatGameState(GAME_STATE_TIME_OF_DAY,12)
        set scout = CreateUnitAtLoc(Player(0),'hpea',Location(1600,-6400),270)
    elseif step == 5 then
        call ShowUnit(scout,false)
    elseif step == 6 then
        call ShowUnit(scout,true)
    elseif step == 7 then
        call PreloadGenClear()
        call PreloadGenStart()
        loop
            exitwhen i > step*2
            call Preload("S "+I2S(i)+" "+rows[i])
            set i = i+1
        endloop
        call PreloadGenEnd("spawn-sight.txt")
        call DestroyTimer(GetExpiredTimer())
    endif
    set rows[step*2+1] = Sample()
    set step = step+1
endfunction

function main takes nothing returns nothing
    call SetCameraBounds(-7424,-7936,7424,7424,-7424,7424,7424,-7936)
    call InitBlizzard()
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY,0)
    call SuspendTimeOfDay(true)
    call SetPlayerAlliance(Player(0),Player(2),ALLIANCE_SHARED_VISION,true)
    call TimerStart(CreateTimer(),1,true,function Step)
endfunction

function config takes nothing returns nothing
    call SetPlayers(2)
    call SetTeams(2)
    call SetGamePlacement(MAP_PLACEMENT_TEAMS_TOGETHER)
    call DefineStartLocation(0,1800,1800)
    call DefineStartLocation(1,-1800,1800)
    call SetPlayerStartLocation(Player(0),0)
    call SetPlayerStartLocation(Player(1),1)
    call SetPlayerColor(Player(0),ConvertPlayerColor(0))
    call SetPlayerColor(Player(1),ConvertPlayerColor(1))
    call SetPlayerRacePreference(Player(0),RACE_PREF_HUMAN)
    call SetPlayerRacePreference(Player(1),RACE_PREF_HUMAN)
    call SetPlayerController(Player(0),MAP_CONTROL_USER)
    call SetPlayerController(Player(1),MAP_CONTROL_COMPUTER)
    call SetPlayerTeam(Player(0),0)
    call SetPlayerTeam(Player(1),1)
    call SetPlayerSlotAvailable(Player(0),MAP_CONTROL_USER)
    call SetPlayerSlotAvailable(Player(1),MAP_CONTROL_COMPUTER)
endfunction
