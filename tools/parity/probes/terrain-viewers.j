// #1143. Pack onto (4)LostTemple.w3m. Each group samples the source's cell, then the destination.
globals
    unit scout
    integer step = 0
    string array rows
endglobals

function State takes real x, player p returns string
    if IsVisibleToPlayer(x,-6400,p) then
        return "V"
    elseif IsFoggedToPlayer(x,-6400,p) then
        return "F"
    endif
    return "M"
endfunction

function Sample takes nothing returns string
    local integer i = 0
    local string row = ""
    loop
        exitwhen i > 27
        set row = row+State(1600,Player(i))+State(-1800,Player(i))+" "
        if i == 2 then
            set i = 5
        elseif i == 5 then
            set i = 24
        else
            set i = i+1
        endif
    endloop
    return row
endfunction

function Step takes nothing returns nothing
    local integer i = 0
    set rows[step] = Sample()
    if step == 0 then
        set scout = CreateUnit(Player(0),'hpea',1600,-6400,270)
    elseif step == 1 then
        call SetUnitPosition(scout,-1800,-6400)
    elseif step == 2 then
        call SetUnitOwner(scout,Player(1),true)
    elseif step == 3 then
        call RemoveUnit(scout)
    elseif step == 4 then
        set i = 24
        loop
            exitwhen i > 27
            call CreateUnit(Player(i),'hpea',1600,-6400,270)
            set i = i+1
        endloop
    elseif step == 5 then
        set scout = CreateUnit(Player(5),'hpea',-1800,-6400,270)
        call SetPlayerAlliance(Player(5),Player(0),ALLIANCE_SHARED_VISION,true)
    elseif step == 6 then
        call PreloadGenClear()
        call PreloadGenStart()
        loop
            exitwhen i > step
            call Preload("GRID "+I2S(i)+" "+rows[i])
            set i = i+1
        endloop
        call PreloadGenEnd("viewers.txt")
        call DestroyTimer(GetExpiredTimer())
    endif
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
