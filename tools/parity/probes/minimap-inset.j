// #1126. (4)Borderlands.w3m. Use --fullscreen --clicks inset-click.txt --result inset-result.txt.
// Set WIDTH and HEIGHT to the run's pixel dimensions. Each click and the issued point order share a row number.
globals
    constant integer WIDTH = 800
    constant integer HEIGHT = 600
    integer step = 0
    integer array xs
    integer array ys
endglobals

function Order takes nothing returns nothing
    call Preload("ORDER "+I2S(step)+" "+R2S(GetOrderPointX())+" "+R2S(GetOrderPointY()))
endfunction

function Next takes nothing returns nothing
    set step = step+1
    if step > 18 then
        call PreloadGenEnd("inset-result.txt")
        call DestroyTimer(GetExpiredTimer())
    else
        call Preload("CLICK "+I2S(step)+" 3 "+I2S(xs[step])+" "+I2S(ys[step]))
        call PreloadGenEnd("inset-click.txt")
    endif
endfunction

function main takes nothing returns nothing
    local trigger t = CreateTrigger()
    local integer i = 0
    local integer x = (WIDTH-4*HEIGHT/3)/2 + 15*HEIGHT/960
    local integer y = 728*HEIGHT/960
    local integer w = 223*HEIGHT/960
    local integer h = 221*HEIGHT/960
    call SetCameraBounds(-3968,-4224,3968,4224,-3968,4224,3968,-4224)
    call InitBlizzard()
    call SetFloatGameState(GAME_STATE_TIME_OF_DAY,12)
    call SuspendTimeOfDay(true)
    call PanCameraToTimed(0,0,0)
    call SelectUnit(CreateUnit(Player(0),'hpea',0,0,270),true)
    call TriggerRegisterPlayerUnitEvent(t,Player(0),EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER,null)
    call TriggerAddAction(t,function Order)
    set xs[1] = x+w/4
    set ys[1] = y+h/4
    set xs[2] = x+3*w/4
    set ys[2] = y+3*h/4
    loop
        exitwhen i > 3
        set xs[3+i] = x+i-1
        set ys[3+i] = y+h/2
        set xs[7+i] = x+w+i-1
        set ys[7+i] = y+h/2
        set xs[11+i] = x+w/2
        set ys[11+i] = y+i-1
        set xs[15+i] = x+w/2
        set ys[15+i] = y+h+i-1
        set i = i+1
    endloop
    call PreloadGenClear()
    call PreloadGenStart()
    call TimerStart(CreateTimer(),0.85,true,function Next)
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
