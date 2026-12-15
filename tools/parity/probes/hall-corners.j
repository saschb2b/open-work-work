// #1940. First swing relative to a Town Hall, SW, SE, NE, NW for each collision class.
// globals
// integer hc_i = 0
// integer hc_ticks = 0
// integer array hc_type
// unit hc_unit = null
// unit hc_hall = null
// boolean hc_done = false
// endglobals
function HC_Swing takes nothing returns nothing
    if GetAttacker() == hc_unit and not hc_done then
        call Preload("PROBE hit " + I2S(hc_i) + " " + R2S(GetUnitX(hc_unit)-GetUnitX(hc_hall)) + " " + R2S(GetUnitY(hc_unit)-GetUnitY(hc_hall)))
        set hc_done = true
    endif
endfunction
function HC_Tick takes nothing returns nothing
    local integer side
    local real x = -430.
    local real y = -430.
    set hc_ticks = hc_ticks + 1
    if hc_unit != null then
        if not hc_done and hc_ticks < 80 then
            return
        endif
        if not hc_done then
            call Preload("PROBE miss " + I2S(hc_i))
        endif
        call RemoveUnit(hc_unit)
        set hc_i = hc_i + 1
    endif
    if hc_i == 16 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("hall-corners.txt")
        call PauseTimer(GetExpiredTimer())
        return
    endif
    set side = ModuloInteger(hc_i,4)
    if side == 1 or side == 2 then
        set x = -x
    endif
    if side >= 2 then
        set y = -y
    endif
    set hc_done = false
    set hc_ticks = 0
    set hc_unit = CreateUnit(Player(0),hc_type[hc_i/4],GetUnitX(hc_hall)+x,GetUnitY(hc_hall)+y,45.+90.*side)
    call IssueTargetOrder(hc_unit,"attack",hc_hall)
endfunction
function Probe_Start takes nothing returns nothing
    local trigger t = CreateTrigger()
    set hc_type[0] = 'hpea'
    set hc_type[1] = 'hfoo'
    set hc_type[2] = 'ogru'
    set hc_type[3] = 'otau'
    set hc_hall = CreateUnit(Player(1),'htow',-2496.,-2880.,270.)
    call TriggerRegisterUnitEvent(t,hc_hall,EVENT_UNIT_ATTACKED)
    call TriggerAddAction(t,function HC_Swing)
    call PreloadGenClear()
    call PreloadGenStart()
    call TimerStart(CreateTimer(),0.1,true,function HC_Tick)
endfunction
