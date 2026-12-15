// #2198. Displace a slept Footman from its creation point before damage.
// The caster is south. Cases 0-2 guard their start, 3-4 have their guard removed.
// globals
//     unit array sr_u
//     unit array sr_h
//     real array sr_x
//     real array sr_y
//     integer sr_tick = 0
// endglobals
//===========================================================================
function SR_Remove takes nothing returns nothing
    call RemoveUnit(GetEnumUnit())
endfunction

function SR_Order takes nothing returns nothing
    local integer i = 0
    loop
        exitwhen i == 5
        if GetTriggerUnit() == sr_u[i] then
            call Preload("PROBE order " + I2S(i) + " t=" + I2S(sr_tick) + " id=" + I2S(GetIssuedOrderId()) + " fromStart=" + I2S(R2I(GetOrderPointX()-sr_x[i])) + "," + I2S(R2I(GetOrderPointY()-sr_y[i])))
        endif
        set i = i+1
    endloop
endfunction

function SR_Tick takes nothing returns nothing
    local integer i = 0
    set sr_tick = sr_tick+1
    loop
        exitwhen i == 5
        if sr_tick == 5 then
            call IssueTargetOrder(sr_h[i], "sleep", sr_u[i])
        elseif sr_tick == 39 then
            call SetUnitX(sr_u[i], sr_x[i]+81.0+I2R(i))
            call SetUnitY(sr_u[i], sr_y[i])
        elseif sr_tick == 40 then
            call Preload("PROBE hit " + I2S(i) + " sleep=" + I2S(GetUnitAbilityLevel(sr_u[i], 'BUsl')) + " dx=" + I2S(R2I(GetUnitX(sr_u[i])-sr_x[i])))
            call UnitDamageTarget(sr_h[i], sr_u[i], 10.0, true, false, ATTACK_TYPE_NORMAL, DAMAGE_TYPE_NORMAL, WEAPON_TYPE_WHOKNOWS)
        elseif sr_tick == 41 or sr_tick == 42 then
            call Preload("PROBE awake " + I2S(i) + " tick=" + I2S(sr_tick) + " order=" + I2S(GetUnitCurrentOrder(sr_u[i])))
        endif
        set i = i+1
    endloop
    if sr_tick == 50 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("sleep-return.txt")
        call PauseTimer(GetExpiredTimer())
    endif
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local trigger t = CreateTrigger()
    local integer i = 0
    local real x
    call GroupEnumUnitsInRect(g, GetWorldBounds(), null)
    call ForGroup(g, function SR_Remove)
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    loop
        exitwhen i == 5
        set x = -3500.0 + I2R(i)*1000.0
        set sr_h[i] = CreateUnit(Player(0), 'Udre', x, -3200.0, 90.0)
        set sr_u[i] = CreateUnit(Player(1), 'hfoo', x, -2900.0, 270.0)
        if i >= 3 then
            call RemoveGuardPosition(sr_u[i])
        endif
        set sr_x[i] = GetUnitX(sr_u[i])
        set sr_y[i] = GetUnitY(sr_u[i])
        call SelectHeroSkill(sr_h[i], 'AUsl')
        call SetUnitState(sr_h[i], UNIT_STATE_MANA, 1000.0)
        call TriggerRegisterUnitEvent(t, sr_u[i], EVENT_UNIT_ISSUED_POINT_ORDER)
        set i = i+1
    endloop
    call TriggerAddAction(t, function SR_Order)
    call TimerStart(CreateTimer(), 0.1, true, function SR_Tick)
endfunction
