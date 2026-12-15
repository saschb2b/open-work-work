// Friendly aura expiry in 1.29.2 (#1971, #2328) on (4)LostTemple.
// The default run walks 1000, 2000 and 3000 units and removes stationary Devotion sources at 1.0, 3.1 and 5.3 s.
// Set al_turn_back to true for the 2000-unit recipient to turn back at 5.3 s, and for removals just before and
// after the 2.1 s and 4.1 s checks. All values are multiplied by ten, times are tenth-second ticks.
// globals
//     unit array al_source
//     unit array al_recipient
//     real array al_x
//     real array al_y
//     real array al_start_y
//     string array al_name
//     integer array al_value
//     integer array al_buff
//     integer array al_distance
//     integer array al_order
//     integer al_tick = 0
//     integer al_count = 0
//     boolean al_turn_back = false
// endglobals

function AL_Add takes string name, real x, real y, boolean endurance returns nothing
    local integer i = al_count
    set al_count = i + 1
    set al_name[i] = name
    set al_source[i] = CreateUnit(Player(0), 'Hpal', x, y, 270.0)
    set al_x[i] = GetUnitX(al_source[i])
    set al_y[i] = GetUnitY(al_source[i])
    set al_recipient[i] = CreateUnit(Player(0), 'hfoo', x + 200.0, y, 270.0)
    set al_start_y[i] = GetUnitY(al_recipient[i])
    if endurance then
        call UnitAddItemById(al_source[i], 'ajen')
    else
        call SelectHeroSkill(al_source[i], 'AHad')
    endif
    set al_value[i] = -1
    set al_distance[i] = -1
endfunction

function AL_Walk takes integer i, real length returns nothing
    call IssuePointOrder(al_recipient[i], "move", GetUnitX(al_recipient[i]), al_start_y[i] + length)
endfunction

function AL_Name takes string first, string alternate returns string
    if al_turn_back then
        return alternate
    endif
    return first
endfunction

function AL_Tick takes nothing returns nothing
    local integer i = 0
    local integer value
    local integer buff
    local integer d
    local integer outside
    local integer order
    local real dx
    local real dy
    set al_tick = al_tick + 1
    if al_tick == 10 then
        call AL_Walk(0, 1000.0)
        call AL_Walk(1, 2000.0)
        call AL_Walk(2, 3000.0)
    endif
    if al_turn_back then
        if al_tick == 20 then
            call RemoveUnit(al_source[6])
        elseif al_tick == 22 then
            call RemoveUnit(al_source[5])
        elseif al_tick == 40 then
            call RemoveUnit(al_source[7])
        elseif al_tick == 42 then
            call RemoveUnit(al_source[11])
        elseif al_tick == 53 then
            call AL_Walk(1, 0.0)
        elseif al_tick == 75 then
            call RemoveUnit(al_source[9])
        endif
    elseif al_tick == 10 then
        call RemoveUnit(al_source[5])
    elseif al_tick == 31 then
        call RemoveUnit(al_source[6])
    elseif al_tick == 53 then
        call RemoveUnit(al_source[7])
    endif
    if al_tick == 31 then
        call KillUnit(al_source[8])
        call ShowUnit(al_source[9], false)
        call UnitRemoveAbility(al_source[10], 'AHad')
    endif
    loop
        exitwhen i == al_count
        if i < 5 then
            set value = R2I(GetUnitMoveSpeed(al_recipient[i]) * 10.0 + 0.5)
            set buff = IntegerTertiaryOp(UnitHasBuffBJ(al_recipient[i], 'BOae'), 1, 0)
        else
            set value = R2I(BlzGetUnitArmor(al_recipient[i]) * 10.0 + 0.5)
            set buff = IntegerTertiaryOp(UnitHasBuffBJ(al_recipient[i], 'BHad'), 1, 0)
        endif
        set dx = GetUnitX(al_recipient[i]) - al_x[i]
        set dy = GetUnitY(al_recipient[i]) - al_y[i]
        set d = R2I(SquareRoot(dx * dx + dy * dy))
        set outside = IntegerTertiaryOp(d > 900, 1, 0)
        set order = GetUnitCurrentOrder(al_recipient[i])
        if value != al_value[i] or buff != al_buff[i] or outside != al_distance[i] or order != al_order[i] or (i < 4 and ModuloInteger(al_tick, 10) == 0) then
            call Preload("PROBE " + al_name[i] + " tick=" + I2S(al_tick) + " d=" + I2S(d) + " order=" + I2S(order) + " value10=" + I2S(value) + " buff=" + I2S(buff))
            set al_value[i] = value
            set al_buff[i] = buff
            set al_distance[i] = outside
            set al_order[i] = order
        endif
        set i = i + 1
    endloop
    if al_tick == 145 then
        call Preload("PROBE done S end")
        call PreloadGenEnd("aura-loss.txt")
        call DestroyTimer(GetExpiredTimer())
    endif
endfunction

function Probe_Start takes nothing returns nothing
    local group g = CreateGroup()
    local unit u
    call GroupEnumUnitsInRect(g, GetWorldBounds(), null)
    loop
        set u = FirstOfGroup(g)
        exitwhen u == null
        call GroupRemoveUnit(g, u)
        call RemoveUnit(u)
    endloop
    call DestroyGroup(g)
    call PreloadGenClear()
    call PreloadGenStart()
    call AL_Add("walk1000", -5200.0, -6200.0, true)
    call AL_Add(AL_Name("walk2000", "turn-back"), -2750.0, -6200.0, true)
    call AL_Add("walk3000", -250.0, -6200.0, true)
    call AL_Add("keep-endurance", 2250.0, -6200.0, true)
    call AL_Add("keep-endurance-east", 4700.0, -6200.0, true)
    call AL_Add(AL_Name("remove-10", "remove-22"), -5200.0, -1500.0, false)
    call AL_Add(AL_Name("remove-31", "remove-20"), -2750.0, -1500.0, false)
    call AL_Add(AL_Name("remove-53", "remove-40"), -250.0, -1500.0, false)
    call AL_Add("kill-31", 2250.0, -1500.0, false)
    call AL_Add("hide-31", 4700.0, -1500.0, false)
    call AL_Add("unlearn-31", -5200.0, 1000.0, false)
    call AL_Add(AL_Name("keep-devotion", "remove-42"), -2750.0, 1000.0, false)
    call TimerStart(CreateTimer(), 0.1, true, function AL_Tick)
endfunction
