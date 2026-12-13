// #1142. (4)LostTemple.w3m. Leave only the first tree, then remove it as well.
// First hidden ground east of (1600,-6400) one second after creation, at midnight and noon.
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

function Edge takes nothing returns integer
    local integer i = 0
    loop
        exitwhen i > 1408 or not IsVisibleToPlayer(1600+i,-6400,Player(0))
        set i = i+16
    endloop
    return i
endfunction

function Step takes nothing returns nothing
    local integer i = 0
    if step > 0 then
        set rows[step] = I2S(Edge())
        call RemoveUnit(scout)
    endif
    if step == 2 then
        call EnumDestructablesInRect(Rect(1280,-7040,2816,-5120),null,function Thin)
    elseif step == 4 then
        call RemoveDestructable(first)
    endif
    if step == 6 then
        call PreloadGenClear()
        call PreloadGenStart()
        loop
            set i = i+1
            call Preload("EDGE "+I2S(i)+" "+rows[i])
            exitwhen i == step
        endloop
        call PreloadGenEnd("forest.txt")
        call DestroyTimer(GetExpiredTimer())
    else
        call SetFloatGameState(GAME_STATE_TIME_OF_DAY,ModuloInteger(step,2)*12)
        set scout = CreateUnit(Player(0),'hpea',1600,-6400,270)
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
