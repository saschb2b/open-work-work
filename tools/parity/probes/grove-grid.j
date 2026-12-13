// #1171. Lost Temple. Sample the full grove at midnight and noon, then one tree and no trees.
globals
    integer step = 0
    unit scout
    string array rows
    destructable first
endglobals

function Thin takes nothing returns nothing
    local destructable d = GetEnumDestructable()
    if GetDestructableX(d) == 2048 and GetDestructableY(d) == -6336 then
        set first = d
    else
        call RemoveDestructable(d)
    endif
endfunction

function Grid takes nothing returns nothing
    local integer x
    local integer y = 6
    local string row
    loop
        set row = ""
        set x = -6
        loop
            if IsVisibleToPlayer(1536+x*128,-6400+y*128,Player(0)) then
                set row = row+"X"
            else
                set row = row+"."
            endif
            set x = x+1
            exitwhen x > 7
        endloop
        set rows[13*(step-1)+6-y] = row
        set y = y-1
        exitwhen y < -6
    endloop
endfunction

function Step takes nothing returns nothing
    local integer i = 0
    if step > 0 then
        call Grid()
        call RemoveUnit(scout)
    endif
    if step == 4 then
        call EnumDestructablesInRect(Rect(1280,-7040,2816,-5120),null,function Thin)
    elseif step == 6 then
        call RemoveDestructable(first)
    endif
    if step == 8 then
        call PreloadGenClear()
        call PreloadGenStart()
        loop
            call Preload("GRID "+I2S(i)+" "+rows[i])
            set i = i+1
            exitwhen i == step*13
        endloop
        call PreloadGenEnd("grove-grid.txt")
        call DestroyTimer(GetExpiredTimer())
    else
        call SetFloatGameState(GAME_STATE_TIME_OF_DAY,ModuloInteger(step/2,2)*12)
        set scout = CreateUnit(Player(0),'hpea',1600+128*ModuloInteger(step,2),-6400,270)
        call PauseUnit(scout,true)
    endif
    set step = step+1
endfunction

function main takes nothing returns nothing
    call SetCameraBounds(-7424,-7936,7424,7424,-7424,7424,7424,-7936)
    call InitBlizzard()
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
