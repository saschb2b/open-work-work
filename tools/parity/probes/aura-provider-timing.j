// Sample the named buff and its numeric bonus in the same 0.05 s callback.
// ap_case 0 measures early expiry and starts at different times.
// ap_case 1 measures activation on an existing holder and delayed refresh.
// ap_case 2 measures contact and re-entry between periodic checks.
// globals
//     timer ap_clock = null
//     unit array ap_provider
//     unit array ap_recipient
//     string array ap_name
//     integer array ap_value
//     integer array ap_buff
//     boolean array ap_janggo
//     integer ap_tick = 0
//     integer ap_case = 0
// endglobals

function AP_Time takes nothing returns string
    return R2SW(TimerGetElapsed(ap_clock), 1, 3)
endfunction

function AP_Grant takes integer i returns nothing
    if ap_janggo[i] then
        call UnitAddItemById(ap_provider[i], 'ajen')
    else
        call SelectHeroSkill(ap_provider[i], 'AHad')
    endif
    call Preload("PROBE grant " + ap_name[i] + " tick=" + I2S(ap_tick) + " t=" + AP_Time())
endfunction

function AP_Add takes integer i, string name, boolean janggo, boolean grant, boolean near returns nothing
    local real x = -4000.0 + 2000.0 * I2R(ModuloInteger(i, 5))
    local real y = -3200.0 + 4000.0 * I2R(i / 5)
    set ap_name[i] = name
    set ap_janggo[i] = janggo
    set ap_value[i] = -1
    set ap_provider[i] = CreateUnit(Player(0), 'Hpal', x, y, 270.0)
    if not near then
        set y = y + 1200.0
    endif
    set ap_recipient[i] = CreateUnit(Player(0), 'hfoo', x + 200.0, y, 270.0)
    call Preload("PROBE create " + name + " tick=" + I2S(ap_tick) + " t=" + AP_Time())
    if grant then
        call AP_Grant(i)
    endif
endfunction

function AP_Remove takes integer i returns nothing
    call RemoveUnit(ap_provider[i])
    call Preload("PROBE remove " + ap_name[i] + " tick=" + I2S(ap_tick) + " t=" + AP_Time())
endfunction

function AP_Range takes integer i, boolean near returns nothing
    local real y = GetUnitY(ap_provider[i])
    if not near then
        set y = y + 1200.0
    endif
    call SetUnitY(ap_recipient[i], y)
    call Preload("PROBE range " + ap_name[i] + " tick=" + I2S(ap_tick) + " t=" + AP_Time() + " y=" + R2S(GetUnitY(ap_recipient[i])))
endfunction

function AP_FreshActions takes nothing returns nothing
    if ap_tick == 6 then
        call AP_Remove(0)
    elseif ap_tick == 18 then
        call AP_Remove(1)
    elseif ap_tick == 20 then
        call AP_Add(8, "devotion_start100", false, true, true)
        call AP_Add(9, "janggo_enter150", true, true, false)
    elseif ap_tick == 30 then
        call AP_Range(9, true)
    elseif ap_tick == 38 then
        call AP_Remove(2)
    elseif ap_tick == 44 then
        call AP_Remove(3)
        call AP_Remove(8)
    elseif ap_tick == 76 then
        call AP_Range(5, false)
    elseif ap_tick == 84 then
        call AP_Range(6, false)
        call AP_Range(7, false)
    elseif ap_tick == 118 then
        call AP_Range(7, true)
    endif
endfunction

function AP_ActivationActions takes nothing returns nothing
    if ap_tick == 20 then
        call AP_Grant(0)
        call AP_Grant(1)
        call AP_Grant(2)
        call AP_Grant(6)
        call AP_Grant(7)
        call AP_Add(4, "late_devotion_remove280", false, true, true)
        call AP_Add(5, "late_devotion_remove330", false, true, true)
        call AP_Add(8, "late_janggo_leave280", true, true, true)
        call AP_Add(9, "late_janggo_leave330", true, true, true)
    elseif ap_tick == 26 then
        call AP_Grant(3)
        call AP_Remove(0)
        call AP_Range(6, false)
    elseif ap_tick == 36 then
        call AP_Remove(1)
        call AP_Range(7, false)
    elseif ap_tick == 46 then
        call AP_Remove(2)
    elseif ap_tick == 56 then
        call AP_Remove(4)
        call AP_Range(8, false)
    elseif ap_tick == 63 then
        call AP_Remove(3)
    elseif ap_tick == 66 then
        call AP_Remove(5)
        call AP_Range(9, false)
    endif
endfunction

function AP_ContactActions takes nothing returns nothing
    if ap_tick == 14 then
        call AP_Range(0, true)
        call AP_Range(1, true)
        call AP_Range(2, true)
        call AP_Range(3, true)
    elseif ap_tick == 16 then
        call AP_Range(0, false)
        call AP_Range(1, false)
    elseif ap_tick == 24 then
        call AP_Range(4, true)
        call AP_Range(5, true)
    elseif ap_tick == 26 then
        call SetHeroLevel(ap_provider[8], 3, false)
        call SelectHeroSkill(ap_provider[8], 'AHad')
        call Preload("PROBE rank " + ap_name[8] + " tick=" + I2S(ap_tick) + " t=" + AP_Time() + " rank=" + I2S(GetUnitAbilityLevel(ap_provider[8], 'AHad')))
    elseif ap_tick == 32 then
        call AP_Range(2, false)
        call AP_Range(3, false)
        call AP_Range(4, false)
        call AP_Range(5, false)
    elseif ap_tick == 46 then
        call AP_Range(6, false)
        call AP_Range(7, false)
    elseif ap_tick == 54 then
        call AP_Range(6, true)
        call AP_Range(7, true)
    elseif ap_tick == 66 then
        call AP_Range(6, false)
        call AP_Range(7, false)
    endif
endfunction

function AP_Tick takes nothing returns nothing
    local integer i = 0
    local integer value
    local integer buff
    set ap_tick = ap_tick + 1
    if ap_case == 0 then
        call AP_FreshActions()
    elseif ap_case == 1 then
        call AP_ActivationActions()
    else
        call AP_ContactActions()
    endif
    loop
        exitwhen i == 10
        if ap_recipient[i] != null then
            if ap_janggo[i] then
                set value = R2I(GetUnitMoveSpeed(ap_recipient[i]) * 10.0 + 0.5)
                set buff = GetUnitAbilityLevel(ap_recipient[i], 'BOae')
            else
                set value = R2I(BlzGetUnitArmor(ap_recipient[i]) * 10.0 + 0.5)
                set buff = GetUnitAbilityLevel(ap_recipient[i], 'BHad')
            endif
            if value != ap_value[i] or buff != ap_buff[i] then
                call Preload("PROBE sample " + ap_name[i] + " tick=" + I2S(ap_tick) + " t=" + AP_Time() + " value10=" + I2S(value) + " buff=" + I2S(buff))
                set ap_value[i] = value
                set ap_buff[i] = buff
            endif
        endif
        set i = i + 1
    endloop
    if ap_tick == 200 then
        call PauseTimer(GetExpiredTimer())
        call Preload("PROBE done S end")
        call PreloadGenEnd("aura-provider-timing.txt")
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
    set ap_clock = CreateTimer()
    call TimerStart(ap_clock, 1000.0, false, null)
    if ap_case == 0 then
        call AP_Add(0, "devotion_remove030", false, true, true)
        call AP_Add(1, "devotion_remove090", false, true, true)
        call AP_Add(2, "devotion_remove190", false, true, true)
        call AP_Add(3, "devotion_remove220", false, true, true)
        call AP_Add(4, "devotion_keep", false, true, true)
        call AP_Add(5, "janggo_leave380", true, true, true)
        call AP_Add(6, "janggo_leave420", true, true, true)
        call AP_Add(7, "janggo_return590", true, true, true)
    elseif ap_case == 1 then
        call AP_Add(0, "learn_devotion_remove130", false, false, true)
        call AP_Add(1, "learn_devotion_remove180", false, false, true)
        call AP_Add(2, "learn_devotion_remove230", false, false, true)
        call AP_Add(3, "learn130_devotion_remove315", false, false, true)
        call AP_Add(6, "gain_janggo_leave130", true, false, true)
        call AP_Add(7, "gain_janggo_leave180", true, false, true)
    else
        call AP_Add(0, "devotion_contact070_080", false, true, false)
        call AP_Add(1, "janggo_contact070_080", true, true, false)
        call AP_Add(2, "devotion_contact070_160", false, true, false)
        call AP_Add(3, "janggo_contact070_160", true, true, false)
        call AP_Add(4, "devotion_contact120_160", false, true, false)
        call AP_Add(5, "janggo_contact120_160", true, true, false)
        call AP_Add(6, "devotion_return270", false, true, true)
        call AP_Add(7, "janggo_return270", true, true, true)
        call AP_Add(8, "devotion_rank130", false, true, true)
    endif
    call TimerStart(CreateTimer(), 0.05, true, function AP_Tick)
endfunction
