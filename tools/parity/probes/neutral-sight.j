// #1117 on (4)LostTemple. No melee initialization. One Forest Troll Berserker at the original camp.
globals
    unit troll
    unit near
    unit far
    integer step = 0
    string array rows
endglobals

function Bit takes boolean b returns string
    if b then
        return "1"
    endif
    return "0"
endfunction

function Sample takes nothing returns string
    local integer i = 0
    local string result = Bit(UnitIsSleeping(troll))+" "
    loop
        exitwhen i > 27
        set result = result+Bit(IsUnitVisible(near,Player(i)))+Bit(IsUnitVisible(far,Player(i)))
        set result = result+Bit(IsVisibleToPlayer(GetUnitX(near),GetUnitY(near),Player(i)))
        set result = result+Bit(IsVisibleToPlayer(GetUnitX(far),GetUnitY(far),Player(i)))+" "
        if i==2 then
            set i=24
        else
            set i=i+1
        endif
    endloop
    return result
endfunction

function Step takes nothing returns nothing
    local integer i = 0
    if step == 0 then
        set near = CreateUnit(Player(0),'hpea',1600,-6400,270)
        set far = CreateUnit(Player(0),'hpea',-1800,-6400,270)
        call PauseUnit(near,true)
        call PauseUnit(far,true)
    endif
    set rows[step] = Sample()
    if step == 1 then
        call UnitWakeUp(troll)
        call PauseUnit(troll,true)
    elseif step == 2 then
        call SetUnitOwner(troll,Player(25),true)
    elseif step == 3 then
        call RemoveUnit(troll)
    elseif step == 4 then
        call ShowUnit(far,false)
    elseif step == 5 then
        call PreloadGenClear()
        call PreloadGenStart()
        loop
            exitwhen i > step
            call Preload("PR "+I2S(i)+" "+rows[i])
            set i = i+1
        endloop
        call PreloadGenEnd("neutral-grid.txt")
        call DestroyTimer(GetExpiredTimer())
    endif
    set step = step+1
endfunction

function main takes nothing returns nothing
    call SetCameraBounds(-7424,-7936,7424,7424,-7424,7424,7424,-7936)
    call InitBlizzard()
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY,0)
    call SuspendTimeOfDay(true)
    set troll = CreateUnit(Player(PLAYER_NEUTRAL_AGGRESSIVE),'nftb',1755.7,-7052.6,132.941)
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
