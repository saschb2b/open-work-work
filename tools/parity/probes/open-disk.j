// #1152 on a flat empty map. East, west on rows north, then east, west on rows south.
// Entries count visible tiles beyond the origin column, starting with the origin row.
globals
    integer step = 0
    integer array kinds
    unit scout
    string array rows
endglobals

function Sample takes integer dx, integer dy returns string
    local integer y = 0
    local integer x
    local string row = ""
    loop
        exitwhen y > 16 or not IsVisibleToPlayer(0,dy*y*128,Player(0))
        set x = 1
        loop
            exitwhen x > 18 or not IsVisibleToPlayer(dx*x*128,dy*y*128,Player(0))
            set x = x+1
        endloop
        set row = row+I2S(x-1)+","
        set y = y+1
    endloop
    return row
endfunction

function Step takes nothing returns nothing
    local integer i = 0
    if step > 0 then
        set rows[step] = Sample(1,1)+" "+Sample(-1,1)+" "+Sample(1,-1)+" "+Sample(-1,-1)
        call RemoveUnit(scout)
    endif
    if step == 16 then
        call PreloadGenClear()
        call PreloadGenStart()
        loop
            set i = i+1
            call Preload("DISK "+I2S(i)+" "+rows[i])
            exitwhen i == step
        endloop
        call PreloadGenEnd("open-disk.txt")
        call DestroyTimer(GetExpiredTimer())
    else
        if step == 8 then
            call SetFloatGameState(GAME_STATE_TIME_OF_DAY,12)
        endif
        set scout = CreateUnit(Player(0),kinds[ModuloInteger(step,8)],0,0,270)
        call PauseUnit(scout,true)
    endif
    set step = step+1
endfunction

function main takes nothing returns nothing
    call InitBlizzard()
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY,0)
    call SuspendTimeOfDay(true)
    set kinds[0] = 'hpea'
    set kinds[1] = 'hfoo'
    set kinds[2] = 'hgry'
    set kinds[3] = 'hgyr'
    set kinds[4] = 'hmtm'
    set kinds[5] = 'ewsp'
    set kinds[6] = 'nshf'
    set kinds[7] = 'hwat'
    call TimerStart(CreateTimer(),0.8,true,function Step)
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
